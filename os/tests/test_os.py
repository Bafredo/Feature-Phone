#!/usr/bin/env python3
"""Native OS qualification: real processes, sockets, UART PTY and durable files."""
import itertools
import io
import json
import os
from pathlib import Path
import pty
import select
import signal
import socket
import subprocess
import tempfile
import tarfile
import threading
import time
import unittest

ROOT = Path(__file__).resolve().parents[2]
IDS = itertools.count(1)


def document(path, data):
    target = path.with_suffix('.tmp')
    target.write_text(json.dumps({'schema': 1, 'data': data}))
    os.replace(target, path)


class Client:
    def __init__(self, path):
        self.socket = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        self.socket.settimeout(5)
        try:
            self.socket.connect(str(path))
        except OSError:
            self.socket.close()
            raise
        self.buffer = b''

    def close(self):
        self.socket.close()

    def next(self):
        while b'\n' not in self.buffer:
            chunk = self.socket.recv(4096)
            if not chunk:
                raise EOFError('service disconnected')
            self.buffer += chunk
        line, self.buffer = self.buffer.split(b'\n', 1)
        return json.loads(line)

    def request(self, action, fragmented=False, **fields):
        identifier = fields.pop('request_id', str(next(IDS)))
        payload = (json.dumps(dict(version=1, id=identifier, action=action, **fields)) + '\n').encode()
        if fragmented:
            for byte in payload:
                self.socket.sendall(bytes([byte]))
        else:
            self.socket.sendall(payload)
        events = []
        while True:
            event = self.next()
            events.append(event)
            if event.get('event') == 'result' and event.get('id') == identifier:
                return event, events


class Modem:
    def __init__(self):
        self.master, self.slave = pty.openpty()
        self.path = os.ttyname(self.slave)
        self.running = True
        self.state = 'idle'
        self.sim_state = 'READY'
        self.sms_ack = True
        self.lock = threading.Lock()
        self.commands = []
        self.messages = {}
        self.thread = threading.Thread(target=self.loop, daemon=True)
        self.thread.start()

    def emit(self, text):
        with self.lock:
            os.write(self.master, ('\r\n' + text + '\r\n').encode())

    def close(self):
        self.running = False
        self.thread.join(2)
        os.close(self.master)
        os.close(self.slave)

    def loop(self):
        buffer = bytearray()
        while self.running:
            if not select.select([self.master], [], [], 0.05)[0]:
                continue
            try:
                data = os.read(self.master, 4096)
            except OSError:
                return
            for byte in data:
                if byte == 26:
                    self.commands.append(buffer.decode(errors='replace'))
                    buffer.clear()
                    if self.sms_ack:
                        self.emit('+CMGS: 7\r\nOK')
                elif byte in (10, 13):
                    if not buffer:
                        continue
                    cmd = buffer.decode(errors='replace')
                    buffer.clear()
                    self.commands.append(cmd)
                    if cmd == 'AT+CPIN?':
                        self.emit('+CPIN: ' + self.sim_state + '\r\nOK')
                    elif cmd.startswith('AT+CPIN='):
                        self.sim_state = 'READY'
                        self.emit('OK')
                    elif cmd == 'AT+CREG?':
                        self.emit('+CREG: 0,1\r\nOK')
                    elif cmd == 'AT+CSQ':
                        self.emit('+CSQ: 21,0\r\nOK')
                    elif cmd == 'AT+COPS?':
                        self.emit('+COPS: 0,0,"Test Carrier"\r\nOK')
                    elif cmd == 'AT+STKPCIS=?':
                        self.emit('+STKPCIS: (0-1)\r\nOK')
                    elif cmd.startswith('ATD'):
                        self.state = 'dialing'
                        self.emit('OK')
                    elif cmd == 'ATA':
                        self.state = 'active'
                        self.emit('OK')
                    elif cmd == 'ATH':
                        self.state = 'idle'
                        self.emit('OK')
                    elif cmd == 'AT+CLCC':
                        self.emit('+CLCC: 1,0,' + ('0' if self.state == 'active' else '3') + ',0,0,"+12345",145\r\nOK' if self.state != 'idle' else 'OK')
                    elif cmd.startswith('AT+CMGS='):
                        with self.lock:
                            os.write(self.master, b'\r\n> ')
                    elif cmd.startswith('AT+CMGR='):
                        message = self.messages.get(int(cmd.split('=')[1]))
                        self.emit('+CMGR: 0,,24\r\n' + message + '\r\nOK' if message else 'ERROR')
                    elif cmd.startswith('AT+CUSD=1'):
                        self.emit('OK\r\n+CUSD: 0,"Balance: 250",15')
                    else:
                        self.emit('OK')
                else:
                    buffer.append(byte)


class OSTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix='fp-')
        self.base = Path(self.temp.name)
        self.data = self.base / 'data'
        self.data.mkdir()
        self.env = dict(os.environ, FEATUREPHONE_DATA_DIR=str(self.data), FEATUREPHONE_RUNTIME_DIR=str(self.base))
        self.processes = []
        self.modems = []

    def tearDown(self):
        for proc in self.processes:
            if proc.poll() is None:
                proc.terminate()
        for proc in self.processes:
            try:
                proc.wait(5)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait()
        for modem in self.modems:
            modem.close()
        for logfile in getattr(self, 'logs', []):
            logfile.close()
        self.temp.cleanup()

    def start(self, service, *arguments):
        log = (self.base / (service + '-' + str(len(self.processes)) + '.log')).open('w')
        self.logs = getattr(self, 'logs', []) + [log]
        proc = subprocess.Popen([str(ROOT / 'os/services' / service / 'bin' / service), *arguments], env=self.env, stdout=log, stderr=subprocess.STDOUT)
        self.processes.append(proc)
        path = self.base / (service + '.sock')
        deadline = time.monotonic() + 8
        while time.monotonic() < deadline:
            if proc.poll() is not None:
                raise AssertionError(f'{service} exited: {(self.base / log.name).read_text()}')
            if path.exists():
                try:
                    return Client(path)
                except (ConnectionRefusedError, FileNotFoundError):
                    pass  # SIGKILL can leave a stale socket until service startup.
            time.sleep(0.02)
        raise AssertionError(f'{service} did not start')

    def ready(self, client):
        deadline = time.monotonic() + 5
        while time.monotonic() < deadline:
            result, events = client.request('get_state')
            for event in events:
                if event.get('event') == 'state' and event.get('ready'):
                    return event
            time.sleep(.02)
        self.fail('modem never became ready')

    def wait_messages(self, predicate):
        path = self.data / 'messages.json'
        deadline = time.monotonic() + 4
        while time.monotonic() < deadline:
            if path.exists():
                messages = json.loads(path.read_text())['data']
                if predicate(messages):
                    return messages
            time.sleep(.03)
        self.fail('message state did not converge')

    def test_framing_limits_and_corrupt_storage(self):
        c = self.start('telephonyd', '--mock')
        self.ready(c)
        oversized = Client(self.base / 'telephonyd.sock')
        oversized.socket.sendall(b'x' * 17000)
        with self.assertRaises((EOFError, ConnectionResetError)):
            oversized.next()
        oversized.close()
        self.assertTrue(c.request('get_state')[0]['ok'])
        # Multiple frames in one write remain independently correlated.
        c.socket.sendall(b'{"version":1,"id":"one","action":"get_state"}\n'
                         b'{"version":1,"id":"two","action":"get_state"}\n')
        replies = []
        while len(replies) < 2:
            event = c.next()
            if event['event'] == 'result':
                replies.append(event['id'])
        self.assertEqual(replies, ['one', 'two'])
        (self.data / 'messages.json').write_text('{interrupted')
        self.assertFalse(c.request('send_sms', recipient='+12345', text='Keep existing data')[0]['ok'])
        self.assertEqual((self.data / 'messages.json').read_text(), '{interrupted')
        c.close()

    def test_sim_pin_readiness_and_explicit_unlock(self):
        modem = Modem()
        modem.sim_state = 'SIM PIN'
        self.modems.append(modem)
        c = self.start('telephonyd', '--device', modem.path)
        deadline = time.monotonic() + 3
        while time.monotonic() < deadline:
            _, events = c.request('get_state')
            state = next(e for e in events if e['event'] == 'state')
            if state['sim'] == 'SIM PIN':
                break
            time.sleep(.03)
        else:
            self.fail('locked SIM not reported')
        self.assertFalse(state['ready'])
        self.assertFalse(c.request('dial', number='+12345')[0]['ok'])
        self.assertFalse(c.request('unlock_sim', pin='123')[0]['ok'])
        self.assertTrue(c.request('unlock_sim', pin='1234')[0]['ok'])
        self.assertTrue(self.ready(c)['ready'])
        c.close()

    def test_multipart_receive_survives_restart_without_duplicates(self):
        modem = Modem()
        self.modems.append(modem)
        def pdu(part, text):
            header = bytes.fromhex('004005912143F5000862101121000000')
            body = bytes([6, 8, 4, 0, 7, 2, part]) + text.encode('utf-16-be')
            return (header + bytes([len(body)]) + body).hex().upper()
        c = self.start('telephonyd', '--device', modem.path)
        self.ready(c)
        modem.messages[1] = pdu(1, '你好 ')
        modem.emit('+CMTI: "SM",1')
        self.wait_messages(lambda ms: len(ms) == 1 and ms[0]['status'] == 'receiving')
        c.close()
        self.processes[-1].terminate()
        self.processes[-1].wait(5)
        c = self.start('telephonyd', '--device', modem.path)
        self.ready(c)
        modem.messages[2] = pdu(2, 'world')
        modem.emit('+CMTI: "SM",2')
        messages = self.wait_messages(lambda ms: len(ms) == 1 and ms[0]['status'] == 'received')
        self.assertEqual(messages[0]['text'], '你好 world')
        modem.emit('+CMTI: "SM",1')
        modem.emit('+CMTI: "SM",2')
        time.sleep(.3)
        self.assertEqual(len(json.loads((self.data / 'messages.json').read_text())['data']), 1)
        c.close()

    def test_backup_restore_and_unsafe_archive_rejection(self):
        document(self.data / 'contacts.json', [dict(id='one', name='Élodie', number='+12345')])
        tool = str(ROOT / 'os/tools/recovery.py')
        archive = self.base / 'backup.tar.gz'
        def run(*args):
            return subprocess.run(['python3', tool, *map(str, args)], capture_output=True, timeout=5)
        self.assertEqual(run('backup', self.data, archive).returncode, 0)
        self.assertEqual(archive.stat().st_mode & 0o777, 0o600)
        document(self.data / 'contacts.json', [])
        self.assertNotEqual(run('restore', self.data, archive).returncode, 0)
        self.assertEqual(run('restore', self.data, archive, '--offline').returncode, 0)
        self.assertEqual(json.loads((self.data / 'contacts.json').read_text())['data'][0]['name'], 'Élodie')
        with tarfile.open(archive, 'w:gz') as out:
            entry = tarfile.TarInfo('../escape')
            entry.size = 4
            out.addfile(entry, io.BytesIO(b'oops'))
        self.assertNotEqual(run('restore', self.data, archive, '--offline').returncode, 0)
        self.assertFalse((self.base / 'escape').exists())
        self.assertFalse((self.data / 'RESTORE_IN_PROGRESS').exists())

    def test_supervisor_restart_limit(self):
        binary = ROOT / 'os/services/supervisor/bin/phone-supervise'
        proc = subprocess.Popen([str(binary), '/does/not/exist'], env=self.env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        self.processes.append(proc)
        self.assertEqual(proc.wait(20), 1)
        self.assertIn('restart limit', (self.base / 'exist.health').read_text())

    def test_uncertain_sms_is_not_replayed_after_crash(self):
        modem = Modem()
        modem.sms_ack = False
        self.modems.append(modem)
        c = self.start('telephonyd', '--device', modem.path)
        self.ready(c)
        c.socket.sendall(b'{"version":1,"id":"uncertain","action":"send_sms","recipient":"+12345","text":"hello"}\n')
        deadline = time.monotonic() + 4
        while time.monotonic() < deadline and not any('E8329BFD06' in cmd for cmd in modem.commands):
            time.sleep(.03)
        self.assertTrue(any('E8329BFD06' in cmd for cmd in modem.commands))
        c.close()
        self.processes[-1].kill()
        self.processes[-1].wait(5)
        c = self.start('telephonyd', '--device', modem.path)
        self.ready(c)
        messages = self.wait_messages(lambda ms: ms[0]['status'] == 'unknown')
        self.assertEqual(messages[0]['id'], 'uncertain')
        self.assertEqual(sum(cmd.startswith('AT+CMGS=') for cmd in modem.commands), 1)
        self.assertFalse(c.request('send_sms', recipient='+12345', text='hello', request_id='uncertain')[0]['ok'])
        c.close()

    def test_launcher_reconnect_preserves_message_draft(self):
        c = self.start('telephonyd', '--mock')
        self.ready(c)
        binary = ROOT / 'os/launcher/bin/launcher_sim'
        proc = subprocess.Popen([str(binary), '--headless', '--app', 'sms', '--keys', 'q12345q223',
                                 '--frames', '100', '--output', str(self.base / 'reconnect')],
                                env=self.env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        self.processes.append(proc)
        time.sleep(2.5)
        daemon = self.processes[0]
        daemon.kill()
        daemon.wait(5)
        c.close()
        time.sleep(.3)
        c = self.start('telephonyd', '--mock')
        self.ready(c)
        self.assertEqual(proc.wait(12), 0)
        draft = json.loads((self.data / 'draft.json').read_text())['data']
        self.assertEqual((draft['number'], draft['text']), ('12345', 'Bd'))
        self.assertTrue((self.base / 'reconnect/screen.ppm').exists())
        c.close()

    def test_protocol_modem_sms_and_restarts(self):
        c = self.start('telephonyd', '--mock')
        state = self.ready(c)
        self.assertEqual(state['bars'], 4)
        self.assertTrue(state['simulation'])
        self.assertTrue(c.request('dial', fragmented=True, number='+12345')[0]['ok'])
        self.assertTrue(c.request('hangup')[0]['ok'])
        self.assertTrue(c.request('send_sms', recipient='+12345', text='A "quote" and \\ slash\n€ é 你好')[0]['ok'])
        self.assertTrue(c.request('send_sms', recipient='+12345', text='a' * 310)[0]['ok'])
        self.assertFalse(c.request('dial', number='12\rATH')[0]['ok'])
        self.assertFalse(c.request('set_nonsense')[0]['ok'])
        self.assertFalse(c.request('send_sms', recipient='+12345', text='😀')[0]['ok'])
        messages = json.loads((self.data / 'messages.json').read_text())['data']
        self.assertEqual(len(messages), 2)
        self.assertTrue(all(m['status'] == 'sent' for m in messages))
        c.socket.sendall(b'{"version":1,"version":1,"id":"bad","action":"dial"}\n')
        self.assertFalse(c.next()['ok'])
        c.close()
        self.processes[-1].terminate()
        self.assertEqual(self.processes[-1].wait(5), 0)
        c = self.start('telephonyd', '--mock')
        self.ready(c)
        self.assertEqual(len(json.loads((self.data / 'messages.json').read_text())['data']), 2)
        c.close()

    def test_real_uart_transaction_states_and_incoming_sms(self):
        modem = Modem()
        self.modems.append(modem)
        c = self.start('telephonyd', '--device', modem.path)
        self.assertFalse(self.ready(c)['simulation'])
        self.assertTrue(c.request('dial', number='+12345')[0]['ok'])
        time.sleep(.7)
        _, events = c.request('get_state')
        self.assertEqual(next(e for e in events if e['event'] == 'state')['call_state'], 'dialing')
        self.assertFalse(any(e['event'] == 'call_connected' for e in events))
        modem.state = 'active'
        deadline = time.monotonic() + 3
        connected = False
        while time.monotonic() < deadline:
            _, events = c.request('get_state')
            if any(e.get('call_state') == 'active' for e in events):
                connected = True
                break
            time.sleep(.1)
        self.assertTrue(connected)
        self.assertTrue(c.request('hangup')[0]['ok'])
        modem.messages[1] = '000005912143F500006210112100000005E8329BFD06'
        modem.emit('+CMTI: "SM",1')
        deadline = time.monotonic() + 3
        while time.monotonic() < deadline:
            file = self.data / 'messages.json'
            if file.exists() and any(m.get('text') == 'hello' for m in json.loads(file.read_text())['data']):
                break
            time.sleep(.05)
        else:
            self.fail('incoming SMS not persisted')
        modem.emit('+CMTI: "SM",1')
        time.sleep(.3)
        self.assertEqual(len(json.loads((self.data / 'messages.json').read_text())['data']), 1)
        self.assertTrue(c.request('send_sms', recipient='+12345', text='hello')[0]['ok'])
        self.assertIn('E8329BFD06', ''.join(modem.commands))
        modem.emit('+STKPCI: 0,GET INPUT,04,04456E7465722050494E,4,6')
        while True:
            prompt = c.next()
            if prompt['event'] == 'stk_prompt':
                break
        self.assertFalse(c.request('stk_response', session='expired', status='ok', text='1234')[0]['ok'])
        self.assertTrue(c.request('stk_response', session=prompt['session'], status='ok', text='1234')[0]['ok'])
        self.assertIn('AT+STKTRS="00","080031003200330034"', modem.commands)
        c.close()

    def test_wifi_protocol_and_truthful_errors(self):
        c = self.start('wifid', '--mock')
        self.assertEqual(c.request('get_status')[0]['mode'], 'off')
        self.assertTrue(c.request('set_mode', mode='sta')[0]['ok'])
        self.assertEqual(c.request('scan')[0]['networks'][1]['ssid'], 'Guest Wi-Fi')
        self.assertFalse(c.request('connect', ssid='Test Network', psk='short')[0]['ok'])
        self.assertTrue(c.request('connect', ssid='Guest Wi-Fi', psk='safe "pass"')[0]['ok'])
        self.assertEqual(c.request('get_status')[0]['ssid'], 'Guest Wi-Fi')
        self.assertFalse(c.request('set_mode', mode='bogus')[0]['ok'])
        self.assertTrue(c.request('set_mode', mode='ap')[0]['ok'])
        self.assertEqual(c.request('get_status')[0]['ip'], '192.168.4.1')
        c.close()

    def test_keypad_initiates_ussd_without_starting_a_call(self):
        modem = Modem()
        self.modems.append(modem)
        c = self.start('telephonyd', '--device', modem.path)
        self.ready(c)
        binary = ROOT / 'os/launcher/bin/launcher_sim'
        result = subprocess.run([str(binary), '--headless', '--app', 'calls', '--keys', '*100#c',
                                 '--frames', '40', '--output', str(self.base / 'ussd')],
                                env=self.env, capture_output=True, timeout=10)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('AT+CUSD=1,"*100#",15', modem.commands)
        self.assertFalse(any(cmd.startswith('ATD') for cmd in modem.commands))
        c.close()

    def test_alarms_snooze_dismiss_and_restart(self):
        clock = self.base / 'clock'
        now = int(time.time())
        local = time.localtime(now)
        due = now - local.tm_sec
        clock.write_text(str(due))
        document(self.data / 'alarms.json', [dict(id='test', label='Wake up', hour=local.tm_hour, minute=local.tm_min, enabled=True)])
        c = self.start('alarmd', '--clock-file', str(clock))
        active = c.request('get_state')[0]['active']
        self.assertEqual(len(active), 1)
        key = active[0]['key']
        self.assertTrue(c.request('snooze', key=key)[0]['ok'])
        self.assertEqual(c.request('get_state')[0]['active'], [])
        clock.write_text(str(due + 301))
        time.sleep(.3)
        self.assertEqual(len(c.request('get_state')[0]['active']), 1)
        self.assertTrue(c.request('dismiss', key=key)[0]['ok'])
        c.close()
        self.processes[-1].terminate()
        self.processes[-1].wait(5)
        c = self.start('alarmd', '--clock-file', str(clock))
        self.assertEqual(c.request('get_state')[0]['active'], [])
        clock.write_text(str(due - 1))
        time.sleep(.3)
        clock.write_text(str(due + 10))
        time.sleep(.3)
        self.assertEqual(c.request('get_state')[0]['active'], [])
        c.close()

    def test_headless_ui_and_durable_contact_draft_settings(self):
        binary = str(ROOT / 'os/launcher/bin/launcher_sim')
        def run(*args):
            return subprocess.run([binary, '--headless', '--output', str(self.base / 'screens'), *args], env=self.env, capture_output=True, text=True, timeout=15, check=True)
        run('--test')
        self.assertEqual(len(list((self.base / 'screens').glob('*.ppm'))), 14)
        for file in (self.base / 'screens').glob('*.ppm'):
            content = file.read_bytes()
            self.assertTrue(content.startswith(b'P6\n240 320\n255\n'))
            self.assertEqual(len(content.split(b'\n', 3)[3]), 240*320*3)
        run('--app', 'contacts', '--keys', '#2q12345q', '--frames', '40')
        saved = json.loads((self.data / 'contacts.json').read_text())['data']
        self.assertEqual(saved[0]['name'], 'A')
        self.assertEqual(saved[0]['number'], '12345')
        run('--app', 'sms', '--keys', 'q12345q223', '--frames', '40')
        draft = json.loads((self.data / 'draft.json').read_text())['data']
        self.assertEqual(draft['number'], '12345')
        self.assertEqual(draft['text'], 'Bd')
        run('--app', 'settings', '--keys', 'dr', '--frames', '12')
        self.assertEqual(json.loads((self.data / 'settings.json').read_text())['data']['timeout'], 2)
        bad = subprocess.run([binary, '--headless', '--output', '/dev/null/screens'], env=self.env, capture_output=True, timeout=10)
        self.assertNotEqual(bad.returncode, 0)


if __name__ == '__main__':
    unittest.main(verbosity=2)
