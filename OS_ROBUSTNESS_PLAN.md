# FeaturePhone OS robustness and polish plan

## Implementation status — 2026-10-12

The software implementation now covers all seven phases: incremental native/ARM builds and explicit modes; queued UI/service ownership and bounded IPC; confirmed call state, SIM PIN, PDU SMS and supported STK; durable shared data and background alarms; asynchronous Wi-Fi and supported settings/power integration; common layouts, text bounds and priority prompts; recovery tools, supervision, CI and native/QEMU qualification.

Validation: 13 native process/UART integration tests pass, ASan/UBSan core tests pass, ARM builds and QEMU service/storage/keypad checks pass. Both pinned Buildroot configurations resolve, all three overlays compile, and a complete Buildroot hardware image assembles with the supplied external ARMv6 toolchain. A short QEMU boot mounts its SquashFS root read-only and ext4 data partition. CI is configured but has not been run on GitHub. Boot and electrical qualification on the assembled phone remain open.

Implementation decisions: durable schema-1 JSON documents replace the proposed SQLite dependency; remote management stays disabled until provisioning is designed; system audio is opt-in because GPIO18 belongs to the backlight; unsupported Unicode is preserved but uses a replacement display glyph. No carrier delivery receipts, compressed EF-ADN STK alphabets, enterprise Wi-Fi, hardware mute/speaker/DTMF controls or date/time editor are claimed.

**The physical release gates are still open.** Real modem/SIM/STK/network/audio, GPIO/display, battery/backlight, power cuts, resource targets, a hardware watchdog and the 72-hour soak require the assembled device. The monitor and qualification procedure are supplied; a mock/QEMU pass does not qualify those gates. See [qualification evidence and procedure](os/QUALIFICATION.md) and [current OS documentation](os/README.md). The findings below describe the original baseline.

## Outcome and scope

Deliver a dependable keypad phone on Raspberry Pi Zero W: calls and messages work through the modem, user data survives reboot and interrupted writes, services recover from failure, and every screen has consistent navigation and honest operation status.

The first release covers Calls, SMS, Contacts, Calculator, Clock, Alarms, Settings, Wi-Fi, notifications, and supported SIM Toolkit operations. Hide unfinished Email, Internet, Files, and Music entries until they provide usable functionality. SIM Toolkit availability must reflect the actual modem, firmware, and SIM capabilities.

Keep C++17, the custom renderer, framebuffer output, and desktop simulation as the starting architecture. Introduce dependencies only for clear correctness or maintenance benefits. RAM, boot time, and power figures are measured targets, not assumed achievements.

## Findings that drive the order

- Calls and SMS app actions update simulated local state; Wi-Fi screens do not call wifid.
- TelephonyClient invokes callbacks on its reader thread, while the main thread renders and processes input using the same objects.
- InterruptManager stores one interrupt; a later event replaces the previous prompt.
- AT commands can overlap: the condition-variable wait releases the command mutex, allowing another caller to replace the shared response state.
- The AT reader classifies +CSQ responses as unsolicited and does not put them into the response lines inspected by updateSignal.
- Dial-command OK is treated as an established call; SMS lacks a proper prompt/body submission transaction.
- IPC uses handwritten JSON extraction and construction, unchecked partial writes, and incomplete disconnect recovery. The server detaches client threads.
- Buildroot init uses /var/run sockets, while the launcher uses /tmp. GPIO 14/15 are assigned to both call buttons and UART.
- Contacts, messages, alarms, and settings lack persistent storage. Alarms have no background scheduler.
- The QEMU screenshot command checks file creation loosely; the existing telephony test has narrow coverage and fixed startup timing. Launcher screenshots use an absolute developer-specific directory.
- Read-only storage and data-partition behavior described in documentation are not implemented in the supplied QEMU rootfs.

## Phase 1 — Reproducible baseline and hardware contract

1. Document the actual build, renderer, boot sequence, service protocol, and supported features. Correct obsolete LVGL/CMake claims.
2. Standardize configuration paths, runtime sockets under /run, and persistent data under /data across desktop, QEMU, and hardware.
3. Define explicit simulation and hardware modes; hardware failures must not silently activate fake success states.
4. Resolve GPIO conflicts and document one authoritative wiring map. Confirm display controller, UART ownership, modem firmware, battery measurement, audio path, and backlight controls on the real board.
5. Make builds incremental and header-aware for both targets. Record toolchain/kernel provenance and provide repeatable image assembly.
6. Add headless rendering with configurable artifact output and deterministic time/input fixtures.

Acceptance: native builds and ARM builds succeed from documented prerequisites; boot paths agree; screenshots can be generated without an X server or framebuffer; the wiring map has no conflicting assignments. Record baseline memory, boot, frame time, and idle power where measurable.

## Phase 2 — State ownership, IPC, and recovery

1. Make the main UI thread the sole owner of app, notification, and interrupt state. Deliver background service events through a bounded queue.
2. Give each daemon one owner of its mutable operation state. Queue commands and join worker threads during shutdown.
3. Introduce a shared, versioned protocol with proper JSON handling, bounded newline framing, request IDs, explicit results/errors, and operation deadlines.
4. Handle fragmented messages, multiple messages per read, partial writes, malformed payloads, disconnects, and slow clients without blocking unrelated work.
5. Reconnect with bounded backoff and obtain a complete state snapshot after connecting. Never automatically replay ambiguous calls, payments, or SMS submissions.
6. Replace the single interrupt slot with a bounded priority policy: incoming calls preempt lower-priority prompts, stale sessions expire, and valid suspended screens resume with their draft and selection intact.
7. Define startup, shutdown, unavailable, recovering, and ready states. Restrict socket permissions to intended service users.

Acceptance: daemon restart restores UI state without restarting the launcher; malformed and oversized requests do not crash processes; disconnect during a command produces a defined outcome; sanitizer-backed host tests exercise concurrent events and shutdown; incoming calls preserve an SMS draft.

## Phase 3 — Reliable cellular operations

1. Implement a serialized AT transaction engine that distinguishes expected responses from unsolicited events, validates writes, handles prompts and timeouts, and cancels cleanly.
2. Model modem/SIM/network readiness explicitly, including missing SIM, PIN required, registration pending, no service, and recovery.
3. Drive call states from modem status: dialing, ringing, active, ending, ended, failed. Preserve caller information and record real call history. Start duration only when connected.
4. Wire Calls and Contacts actions to telephonyd, and use the same state source for the incoming-call overlay and foreground call screen.
5. Implement SMS prompt/body submission, received-message retrieval, encoding, multipart handling, deduplication, storage, drafts, and truthful pending/sent/failed states. Represent uncertain submission separately to avoid duplicate sends.
6. Respect USSD session state, cancellation, decoding, expiration, and response limits.
7. Implement SIM Toolkit against verified device capabilities: parse actual command data, track command/session identifiers, honor input constraints, support confirmed command types, and redact sensitive input from logs. Simulation tags remain fixtures only.
8. Validate mute, speaker, DTMF, ringing, and audio routing against the actual audio hardware before exposing them as functional controls.

Acceptance: deterministic modem fixtures cover normal, delayed, interleaved, failed, and disconnected transactions. Then validate incoming/outgoing calls, SMS, USSD, and available STK flows with the actual modem and SIM. QEMU alone cannot pass the hardware gate.

## Phase 4 — Durable data and background behavior

1. Use a shared storage layer, with SQLite as the proposed default, for contacts, conversation history, drafts, call logs, alarms, and settings. Confirm footprint on ARM before adoption.
2. Add schema versions and migrations, transactions, integrity checks, and bounded retention. Store credentials separately with restrictive permissions.
3. Build the read-only system image and writable /data layout, including first-boot setup, ownership, low-space behavior, and explicit degraded operation if data cannot mount.
4. Move alarm scheduling into an independently running service that survives app closure. Define wall-clock changes, timezone changes, snooze, dismissal, missed alarms, and reboot behavior.
5. Make unread and missed-call counts derive from stored records. Implement notification dismissal and flash-SMS behavior.
6. Share contacts between apps, with add/edit/delete/search and stable identifiers.

Acceptance: reboot preserves data and drafts; interrupted writes leave consistent records; low-space and read-only data errors are visible; alarms fire while other apps are open; migrations preserve existing data. Guarantee completed transactions under the verified storage settings, and test power-cut behavior on hardware.

## Phase 5 — Real Wi-Fi, settings, and power behavior

1. Connect WifiApp to wifid for scanning, credentials, connection progress, disconnection, and hotspot control. Report verified SSID/IP/status and return actual script errors.
2. Handle SSIDs containing spaces and Unicode, incorrect passwords, missing hardware, DHCP failure, reconnects, and repeated mode switching.
3. Make mode transitions idempotent with bounded deadlines; prevent blocked clients from stalling the daemon. Prefer structured process execution and service interfaces over shell interpolation.
4. Wire settings to their actual consumers: display brightness/timeout, clock format, supported audio/vibration controls, and connectivity. Persist values and show unavailable hardware features honestly.
5. Implement backlight sleep/wake, idle rendering, activity-driven updates, and measured battery/charging state when sensing hardware exists. Replace fabricated indicators with unknown/unavailable states.
6. Configure remote management explicitly, including authentication, host keys, and SFTP packaging if SFTP is supported. Avoid shared fixed hotspot credentials.

Acceptance: real Wi-Fi scanning/connection/hotspot scenarios pass; status reflects system observations; repeated operations leave one consistent network stack; settings survive reboot and change behavior; measure idle power and wake latency on the device.

## Phase 6 — Consistent visual and interaction polish

1. Define reusable layout, spacing, typography, focus, card, list, dialog, input, and softkey components for 240x320.
2. Add text measurement, wrapping, clipping, scrolling, and an explicit supported character set. Replace unsupported symbol bytes with renderable icons; support the text repertoire required by SMS and contacts.
3. Apply one navigation policy: Back exits one level or edits text as labeled; End returns home with defined handling for active calls; focus remains visible; list positions and drafts survive interruptions.
4. Finish empty, loading, offline, error, unavailable, and confirmation states. Show success only after confirmed completion.
5. Improve multi-tap feedback, pending-character search behavior, recipient selection, message composition, PIN constraints, and long-name/number handling.
6. Remove placeholder tiles and seed data from normal operation. Keep fixtures in explicit demo/test mode.
7. Render only necessary updates where practical, while preserving smooth feedback and clock/stopwatch correctness.

Acceptance: screenshot fixtures cover every screen and important state, including long content and empty lists; all flows work with hardware keys alone; no text overlaps bars or escapes its bounds; realistic user tasks preserve focus and input. Proposed response target: visible keypad feedback within 100 ms on hardware.

## Phase 7 — Release qualification and maintenance

1. Add focused tests for state transitions, framing/parsing, AT transactions, storage, scheduling, and navigation. Add native integration tests with controllable modem and Wi-Fi fixtures.
2. Make CI build native and ARM targets, run meaningful tests, and report sanitizer findings. Make QEMU checks assert service readiness and expected UI output, failing on missing or stale artifacts.
3. Add bounded service restart/backoff and watchdog behavior that distinguishes temporary failure from repeated crashes. Preserve useful diagnostics without filling /data.
4. Exercise repeated boot/shutdown, service kills, modem removal, network failures, input bursts, low storage, and interrupted data writes.
5. Produce versioned images and a documented backup, recovery, and rollback procedure. Introduce A/B updates only when an update delivery mechanism is required; keep the first release recoverable by reflashing with data backup/restore.
6. Run a proposed 72-hour hardware soak with periodic calls/messages, network transitions, alarms, and screen sleep/wake. Record failures, resource trends, and recovery results.

Acceptance: no unexplained crash, hang, unbounded resource growth, silent data loss, or false success in the qualification suite. Track boot-to-usable time, idle/peak RAM, CPU, input latency, and power. Retain the documented <3-second boot and <35 MB RAM as provisional targets; confirm feasibility after real measurements.

## Execution and release gates

Start with Phase 1 and the UI event queue, serialized modem command queue, IPC contract, and recovery behavior in Phase 2. Complete one real call and SMS flow before expanding feature coverage. Begin the storage design alongside those flows so final data models do not require a second integration rewrite.

Hardware bring-up begins in Phase 1 and continues throughout. Visual components can be developed after state ownership is stable, but final screen qualification follows real data and service integration.

Each phase produces reviewable changes, appropriate automated checks, and a short record of hardware evidence and remaining limitations. Do not advance a feature to release status merely because its mock flow passes. Do not publish, flash a physical device, or deploy a release as part of this planning task.

The first milestone is a reproducible boot with consistent paths, explicit modes, safe UI/service state ownership, reconnect recovery, and real operation results. The second is a complete durable phone workflow. The final is hardware-qualified reliability and consistent UI behavior.
