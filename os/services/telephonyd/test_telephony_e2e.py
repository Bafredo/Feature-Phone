#!/usr/bin/env python3
"""Compatibility entry point for the maintained process/UART integration suite."""
from pathlib import Path
import subprocess
import sys
root = Path(__file__).resolve().parents[3]
raise SystemExit(subprocess.call([sys.executable, str(root / 'os/tests/test_os.py'),
                                 'OSTests.test_protocol_modem_sms_and_restarts',
                                 'OSTests.test_real_uart_transaction_states_and_incoming_sms',
                                 'OSTests.test_multipart_receive_survives_restart_without_duplicates']))
