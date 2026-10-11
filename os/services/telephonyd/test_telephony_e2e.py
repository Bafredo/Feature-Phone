#!/usr/bin/env python3
import socket
import json
import time
import subprocess
import os
import sys

SOCK_PATH = "/tmp/telephonyd_test.sock"
DAEMON_BIN = os.path.abspath(os.path.join(os.path.dirname(__file__), "bin/telephonyd"))

def run_test():
    if os.path.exists(SOCK_PATH):
        try:
            os.unlink(SOCK_PATH)
        except OSError:
            pass

    print(f"[Test] Starting telephonyd --mock on {SOCK_PATH}...")
    proc = subprocess.Popen([DAEMON_BIN, "--mock", "--socket", SOCK_PATH],
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)

    time.sleep(0.4)

    try:
        print("[Test] Connecting UNIX domain client...")
        s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        s.connect(SOCK_PATH)
        s.settimeout(2.0)

        # 1. Test Dial
        print("[Test] Sending dial action...")
        s.sendall(b'{"action": "dial", "number": "+254712345678"}\n')
        resp = s.recv(1024).decode('utf-8').strip()
        print(f"[Test] Received event: {resp}")
        event = json.loads(resp)
        assert event["event"] == "call_connected"
        assert event["number"] == "+254712345678"
        print("  ✓ Dial & Call Connected verified")

        # 2. Test Hangup
        print("[Test] Sending hangup action...")
        s.sendall(b'{"action": "hangup"}\n')
        resp = s.recv(1024).decode('utf-8').strip()
        print(f"[Test] Received event: {resp}")
        event = json.loads(resp)
        assert event["event"] == "call_ended"
        assert event["reason"] == "local_hangup"
        print("  ✓ Hangup & Call Ended verified")

        # 3. Test USSD
        print("[Test] Sending USSD request...")
        s.sendall(b'{"action": "send_ussd", "code": "*100#"}\n')
        # Wait for USSD response line
        buf = ""
        while True:
            chunk = s.recv(1024).decode('utf-8')
            buf += chunk
            if "\n" in buf:
                line, buf = buf.split("\n", 1)
                line = line.strip()
                if line:
                    ev = json.loads(line)
                    if ev.get("event") == "ussd_response":
                        print(f"[Test] Received USSD event: {line}")
                        assert "Airtime balance" in ev["message"]
                        print("  ✓ USSD Balance Query verified")
                        break

        # 4. Test STK Response
        print("[Test] Sending STK Terminal Response...")
        s.sendall(b'{"action": "stk_response", "status": "ok", "text": "1234"}\n')
        print("  ✓ STK Terminal Response dispatched without error")

        s.close()
        print("\n[Test] ALL TELEPHONY DAEMON E2E TESTS PASSED!")
        return 0

    finally:
        proc.terminate()
        try:
            proc.wait(timeout=1.0)
        except subprocess.TimeoutExpired:
            proc.kill()
        if os.path.exists(SOCK_PATH):
            os.unlink(SOCK_PATH)

if __name__ == "__main__":
    sys.exit(run_test())
