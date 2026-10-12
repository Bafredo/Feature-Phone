# telephonyd

The SIM800C service owns one serialized AT channel and one bounded operation queue. The IPC server owns all socket descriptors; shutdown joins both workers. UART supports fragmented lines, raw SMS prompts and bounded full writes. An ambiguous transaction poisons the channel and requires supervised restart.

```sh
make -C os/services/telephonyd
FEATUREPHONE_RUNTIME_DIR=/tmp/phone-run FEATUREPHONE_DATA_DIR=/tmp/phone-data os/services/telephonyd/bin/telephonyd --mock
# Real board: telephonyd --device /dev/ttyAMA0 --baud 115200
```

Create the private runtime directory before manual startup. Use `make test` from the repository root for process and UART-PTY tests; the legacy test entry point delegates to the maintained suite.

Protocol actions: `get_state`, `dial`, `answer`, `hangup`, `unlock_sim`, `send_sms`, `send_ussd`, `cancel_ussd`, `get_stk_menu`, `stk_select`, `stk_response`. See [shared protocol](../../README.md). No arbitrary AT passthrough is exposed. Mock injection is available only in mock mode.

Modem state includes SIM readiness, network registration, signal, carrier, active call and STK support. CLCC confirms connection; durable call-session state retains the original monotonic start across a daemon restart within the same boot. PDU SMS uses prompt/body/Ctrl-Z submission, GSM-7/UCS-2 multipart encoding, durable received-message assembly and deduplication. `sent` is modem acceptance, not a delivery report. Pending messages become uncertain after process crash and are never automatically resent.

STK probes `AT+STKPCIS`, parses `+STKPCI` command data and uses `STKTRS` terminal responses / `STKENVS` menu envelopes. Supported operations are display text, get input/inkey, setup menu and select item. Unsupported text coding or commands receive an explicit unavailable response. Compressed EF-ADN alphabets 0x81/0x82 are not supported. Sensitive input is not logged. These choices follow the [SIMCom AT manual](https://simcom.ee/documents/SIM800C/SIM800%20Series_AT%20Command%20Manual_V1.10.pdf); SMS framing follows [ETSI TS 123 040](https://www.etsi.org/deliver/etsi_TS/123000_123099/123040/12.02.00_60/ts_123040v120200p.pdf).

Actual STK availability varies by modem firmware and SIM. Financial transactions, voice audio, DTMF, mute/speaker controls and real-network behavior require hardware qualification; fixture success is not that qualification.
