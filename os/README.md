# OS architecture and operation

FeaturePhone uses C++17 and its own bitmap renderer, not LVGL or CMake. Native builds use X11; embedded builds use Linux framebuffer and evdev. Headless builds exercise the same apps and renderer. The UI thread owns app and interrupt state; background socket readers enqueue bounded events for that thread.

| Component | Responsibility |
| --- | --- |
| `launcher` | Keypad UI, apps, notifications, SIM prompts, display sleep/wake |
| `telephonyd` | Serialized SIM800C AT transactions, modem readiness, calls, PDU SMS, USSD, supported STK |
| `wifid` | Wi-Fi scanning, station credentials, hotspot mode, observed SSID/IP |
| `alarmd` | Persistent daily alarm scheduling, firing ledger, snooze and dismissal, optional ALSA tone |
| `phone-supervise` | Child process ownership, graceful shutdown, bounded restart/backoff and runtime logs |
| `common` | JSON, protocol client, durable storage, process execution and SMS codecs |

## Development

From the repository root, `make native` builds all native components incrementally with compiler-generated header dependencies. `os/tools/run_desktop.sh` builds, starts explicit mock telephony/Wi-Fi plus the real alarm scheduler, and runs the launcher. It retains logs in a private temporary runtime directory. Desktop user data defaults to `$XDG_DATA_HOME/featurephone` or `$HOME/.local/share/featurephone`.

The launcher accepts `--headless`, `--test`, `--output DIR`, `--frames N`, `--app ID`, and `--keys SEQUENCE`. `--test` renders 14 fixtures covering home, all eight apps, incoming call, USSD, SIM PIN, STK input and alarm. It does not connect telephony. Example: `--headless --app contacts --keys '#2q12345q' --frames 40` creates a contact with name A and number 12345 in the configured test data directory.

Desktop keys: arrows navigate, Enter selects, Q/B are softkeys, C calls, E ends, digits enter numbers, * and # provide labeled app actions. Framebuffer input also accepts `u/d/l/r`, space, `q/b/c/e`, digits, * and # through the private `/run/phone_input` FIFO. The keypad utility writes this FIFO. App hints describe editing, confirmation and selection actions. Enter a service code such as `*100#` in Calls and press Call to initiate USSD; it opens the carrier response dialog.

## Configuration and boot

`/etc/featurephone.conf` explicitly selects `FEATUREPHONE_MODE=hardware` or `simulation`. Only simulation passes `--mock` to services. Hardware UART/display errors never activate mock operation. BusyBox starts the data mount, supervised telephonyd, wifid, alarmd and launcher in that order.

| Setting | Default or meaning |
| --- | --- |
| `FEATUREPHONE_RUNTIME_DIR` | `/run`; service sockets, input FIFO, supervisor health/log files |
| `FEATUREPHONE_DATA_DIR` | `/data` embedded; desktop XDG data path |
| `FEATUREPHONE_FB_DEVICE` | `/dev/fb1` board; `/dev/fb0` QEMU |
| `FEATUREPHONE_WIFI_SCRIPT_DIR` | `/usr/libexec/wifid` |
| `FEATUREPHONE_ALARM_SOUND` | Empty disables sound; qualified boards may select `/usr/share/featurephone/alarm.wav` |

Sockets/FIFO are mode 0600, data directories 0700 and records/credentials 0600. The current board services run as root for UART, framebuffer and network access; multi-user privilege separation is not implemented. SSH is disabled in the hardware defconfig until unique authentication/host-key provisioning is designed. SFTP is not packaged.

The QEMU packer creates a read-only ext4 root partition and writable ext4 data partition. Repacking preserves an existing recognized data partition and refuses a live locked image. Hardware uses a boot FAT partition, read-only SquashFS root and writable ext4 `/data`. A failed data mount is reported; startup never silently formats it. Hardware Buildroot assembly is separate from the validated QEMU image.

## Service protocol and recovery

Protocol v1 is UTF-8 JSON, one object per newline, maximum 16 KiB per frame, depth 16. Each request has `version:1`, a string `id` (maximum 96 bytes), and `action`. Responses use `event:"result"`, the same id/action, `ok`, and an error or action-specific state. Telephony also publishes unsolicited events and a full snapshot after reconnection.

```json
{"version":1,"id":"example-1","action":"get_state"}
{"version":1,"id":"example-2","action":"send_sms","recipient":"+12345","text":"Hello"}
```

UI clients reconnect with bounded backoff and request fresh state. They do not replay operations after a lost connection. A lost SMS confirmation is `unknown`, requiring inspection and explicit retry confirmation. `sent` means the modem accepted every PDU segment; carrier delivery receipts are not implemented. Call duration begins on CLCC active status, not on dial-command OK. The AT channel becomes unusable after a transaction timeout to prevent a late response from confirming another operation; supervision restarts the daemon.

Interrupts are bounded and prioritized: incoming call, active call, alarm, flash SMS, SIM PIN, STK, USSD. Lower-priority valid prompts resume after dismissal; SMS drafts remain in the foreground app/storage. STK/USSD prompts expire. SIM PIN entry is masked and never automatically retried. PUK recovery requires external SIM handling.

## Data and text

Storage uses bounded schema-1 JSON documents with a cross-process lock, file fsync, atomic rename and directory fsync. SQLite was proposed in the plan but is absent from both supplied toolchains; one shared document implementation avoids a host-only dependency. Contacts, call logs, messages, drafts, alarms and settings use this store. Malformed, unsupported or wrongly typed documents are not overwritten. A visible error requests recovery. There are no legacy-data migrations because the baseline had only in-memory fixtures; future schema versions must add an explicit migration.

Messages/call history are limited to 500 records. Retention preserves unread, pending, uncertain and incomplete incoming messages; a full protected history requires the user to read/delete records. Received SMS is removed from the SIM only after durable persistence. Multipart parts and deduplication fingerprints live in one atomic message document and survive daemon restart.

SMS supports GSM 03.38 and BMP UCS-2, with at most 16 segments and 16-bit concatenation references. Supplementary Unicode, binary SMS and unsupported coding remain explicit errors or stay on the SIM. The bitmap display supports ASCII, Latin-1, GSM Greek letters and euro; other Unicode displays one replacement glyph per codepoint while stored text stays intact. Keypad composition uses the existing Latin multi-tap input.

Daily alarms use local system time. A durable date/id ledger suppresses repeated firing after restart or backward clock movement; alarms missed by up to 30 minutes remain dismissible. Snooze is five minutes. A long forward clock jump does not replay all historical alarms. Timezone changes use the system timezone; there is no date/time/timezone editor. Audio is opt-in and needs a qualified separate ALSA output. Brightness/sleep use a discovered sysfs backlight, battery/charging use observed power-supply data; missing sensors display unknown.

## Diagnostics and recovery

On embedded images, `phone-status telephonyd`, `phone-status wifid`, and `phone-status alarmd` print service snapshots/results. Supervision writes `/run/<binary>.health`, and retains two logs of at most roughly 64 KiB each per service. Runtime tmpfs bounds their footprint; logs do not survive reboot. Five rapid failures within one minute stop automatic recovery; inspect the health/log files and explicitly restart the init service after fixing the cause.

On a maintenance computer with a mounted/copied data directory:

```sh
python3 os/tools/recovery.py backup /path/to/data /path/to/phone-backup.tar.gz
# Stop all phone services before restore; --offline acknowledges that requirement.
python3 os/tools/recovery.py restore /path/to/data /path/to/phone-backup.tar.gz --offline
```

Backups contain private user data and Wi-Fi credentials. Restore validates archive entries and schema, stages data, and sets a marker that blocks service writes until installation completes. If power is lost during restore, stop services and rerun restore from the same verified archive. For rollback, retain the previous system image and backup, reflash only under explicit device authorization, then restore compatible schema-1 data. Replacing a whole SD image overwrites its data partition; back it up first.

Run `phone-soak` on a qualified board to record bounded resource/service logs without initiating calls or messages. See [qualification](QUALIFICATION.md) for test commands, evidence and hardware limits.
