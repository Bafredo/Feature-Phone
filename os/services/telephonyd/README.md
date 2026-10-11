# telephonyd: SIM800C Telephony & STK Daemon

`telephonyd` is a lightweight C++ background daemon managing the SIM800C 2G cellular modem over the Raspberry Pi UART (`/dev/ttyAMA0` at 115200 baud).

---

## 1. Responsibilities

* **Serial AT Engine**: Non-blocking asynchronous event loop over UART.
* **Telephony Interrupts**:
  * Incoming Call (`RING`, `+CLIP: "+1234567890",...`): Sends immediate `EVENT_INCOMING_CALL` interrupt to UI.
  * Call Disconnected (`NO CARRIER`, `BUSY`): Dispatches `EVENT_CALL_ENDED`.
* **SMS & Flash SMS**:
  * Standard SMS (`+CMTI: "SM",<index>`): Fetches SMS text via `AT+CMGR`, raises notification and increments badge.
  * Class 0 (Flash SMS): Triggers an immediate modal overlay on the active screen.
* **USSD Interaction**:
  * Sends USSD requests (`AT+CUSD=1,"*100#",15`).
  * Emits `+CUSD: 1,"<message>",15` response to UI modal dialog for balance queries and short-code menus.
* **SIM Application Toolkit (STK / SAT)**:
  * Initialized on boot via `AT+STK=1`.
  * Catches proactive SIM command indications (`+STKPCI: <pdu>`).
  * Handles standard STK proactive commands:
    * **`DISPLAY TEXT` (0x21)**: Displays carrier alert or transaction summary (e.g. M-Pesa receipt).
    * **`GET INPUT` (0x23)**: Prompts user for PIN (masked) or alphanumeric response.
    * **`SELECT ITEM` (0x24)**: Renders carrier menu options (e.g. Mobile Money, SIM services).
    * **`SET UP MENU` (0x25)**: Registers carrier root menu into the launcher's `STK / SIM Apps` tile.
  * Sends Terminal Response back to SIM card via `AT+STKTR=<response_pdu>`.
* **Signal & Registration**:
  * Periodically polls `AT+CSQ` (signal quality 0–31) and `AT+CREG?` (roaming / home network state).

---

## 2. IPC Protocol (`/var/run/telephonyd.sock`)

Communication between `telephonyd` and the C++ UI occurs over a UNIX domain socket using simple newline-delimited JSON messages:

### Daemon to UI (Unsolicited Events):
```json
{"event": "incoming_call", "number": "+1234567890", "name": "Alice"}
{"event": "call_ended", "reason": "remote_hangup"}
{"event": "sms_received", "sender": "+1234567890", "text": "Hello!", "flash": false}
{"event": "ussd_response", "message": "Your balance is $14.50. 1: Top up, 2: Bundles", "session_active": true}
{"event": "stk_prompt", "cmd": "get_input", "title": "M-Pesa", "text": "Enter M-Pesa PIN:", "is_pin": true}
{"event": "signal_update", "bars": 3, "csq": 18, "carrier": "CarrierName"}
```

### UI to Daemon (User Actions):
```json
{"action": "dial", "number": "+1234567890"}
{"action": "answer"}
{"action": "hangup"}
{"action": "send_sms", "recipient": "+1234567890", "text": "On my way"}
{"action": "send_ussd", "code": "*100#"}
{"action": "stk_response", "status": "ok", "text": "1234"}
```
