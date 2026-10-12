#!/usr/bin/env python3
"""Boot an isolated SD snapshot; assert readiness, storage layout and keypad output."""
import argparse
import os
from pathlib import Path
import select
import socket
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[2]
QEMU = ROOT / 'os/qemu'


def ppm(path):
    content = path.read_bytes()
    fields = content.split(b'\n', 3)
    if len(fields) != 4 or fields[0] != b'P6' or fields[2] != b'255':
        raise AssertionError('Invalid framebuffer screenshot')
    width, height = map(int, fields[1].split())
    if width < 240 or height < 320 or len(fields[3]) != width * height * 3:
        raise AssertionError('Invalid framebuffer dimensions or payload')
    data = b''.join(fields[3][row*width*3:row*width*3+240*3] for row in range(320))
    bright = sum(max(data[i:i+3]) > 100 for i in range(0, len(data), 3))
    if not 300 < bright < 30000:
        raise AssertionError('Screenshot does not contain the expected phone interface')
    return data


def run(output):
    output = output.resolve()
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='fp-qemu-') as temp:
        temp = Path(temp)
        monitor_path = temp / 'monitor.sock'
        command = ['qemu-system-arm', '-M', 'raspi0', '-kernel', str(QEMU / 'kernel/kernel-5.4.51.img'),
                   '-dtb', str(QEMU / 'kernel/bcm2708-rpi-zero-5.4.51.dtb'),
                   '-drive', f'file={QEMU / "rootfs.ext4"},format=raw,if=sd', '-snapshot',
                   '-append', 'earlycon=pl011,0x20201000 console=ttyAMA0,115200 root=/dev/mmcblk0p1 rootfstype=ext4 ro rootwait initcall_blacklist=bcm2835_pm_driver_init',
                   '-serial', 'stdio', '-display', 'none', '-monitor', f'unix:{monitor_path},server,nowait']
        with (temp / 'stderr.log').open('wb') as errors:
            proc = subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=errors)
            serial = bytearray()
            def read_until(marker, timeout=25):
                deadline = time.monotonic() + timeout
                while time.monotonic() < deadline:
                    if proc.poll() is not None:
                        raise AssertionError(f'QEMU exited: {(temp / "stderr.log").read_text()}')
                    if select.select([proc.stdout], [], [], .1)[0]:
                        data = os.read(proc.stdout.fileno(), 8192)
                        serial.extend(data)
                        if marker in serial:
                            return
                raise AssertionError('Guest readiness timeout\n' + serial.decode(errors='replace')[-12000:])
            def send(command):
                proc.stdin.write(command.encode() + b'\n')
                proc.stdin.flush()
            monitor = None
            try:
                read_until(b'~ # ')
                send("cat /run/*.health; ls -l /run/*.sock; phone-status telephonyd")
                send("i=0; while [ $i -lt 100 ]; do if phone-status telephonyd | grep -q '\"ready\":true' && phone-status wifid >/dev/null && phone-status alarmd >/dev/null && [ -p /run/phone_input ]; then echo FP_READY_OK; break; fi; i=$((i+1)); sleep 0.1; done")
                read_until(b'\r\nFP_READY_OK\r\n')
                send("grep -E ' / ext4 ro[, ]' /proc/mounts >/dev/null && grep -E ' /data ext4 rw[, ]' /proc/mounts >/dev/null && echo FP_STORAGE_OK")
                read_until(b'\r\nFP_STORAGE_OK\r\n', 5)
                monitor = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
                monitor.settimeout(3)
                monitor.connect(str(monitor_path))
                monitor.recv(4096)
                first = temp / 'first.ppm'
                monitor.sendall(f'screendump {first}\n'.encode())
                deadline = time.monotonic() + 3
                while not first.exists() and time.monotonic() < deadline:
                    time.sleep(.05)
                before = ppm(first)
                send("printf r > /run/phone_input")
                time.sleep(.4)
                second = temp / 'second.ppm'
                monitor.sendall(f'screendump {second}\n'.encode())
                deadline = time.monotonic() + 3
                while not second.exists() and time.monotonic() < deadline:
                    time.sleep(.05)
                after = ppm(second)
                if sum(a != b for a, b in zip(before, after)) < 50:
                    raise AssertionError('Keypad input did not change the phone screen')
                os.replace(second, output)
                print(f'QEMU passed: services ready, read-only root, writable data, rendered UI, keypad response. Screenshot: {output}')
            finally:
                (output.parent / (output.stem + '.boot.log')).write_bytes(serial)
                if monitor:
                    monitor.close()
                if proc.poll() is None:
                    proc.terminate()
                    try:
                        proc.wait(5)
                    except subprocess.TimeoutExpired:
                        proc.kill()
                        proc.wait()
                proc.stdin.close()
                proc.stdout.close()


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--output', type=Path, required=True)
    run(parser.parse_args().output)
