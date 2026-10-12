# Qualification record — 2026-10-12

The software stack is implemented and has passed the automated checks below. **This is not a hardware release qualification.** The assembled phone was not available; no device was flashed and no real call, message or financial transaction was performed.

## Verified in this workspace

| Check | Result and evidence |
| --- | --- |
| Native build | All five components build with GNU C++17; final native build has no warnings |
| `make test` | 13 integration tests pass; real service processes, UNIX sockets and UART PTY fixtures |
| `make sanitize` | ASan/UBSan core checks pass, including leak detection |
| ARM build | Launcher, three services, supervisor, keypad and diagnostics cross-compile with the supplied ARMv6 musl GCC 13.3 toolchain |
| `make test-qemu` | Boots final image; all service queries succeed; modem fixture ready; root is read-only and /data writable; framebuffer contains UI; keypad changes output |
| Image repack | Existing recognized data partition is preserved; generated manifest records kernel and binary hashes |
| Device-tree overlays | Matrix, navigation and ST7789V overlays compile with dtc 1.7.0 without warnings |
| Buildroot configuration | Hardware and minimal ARM toolchain defconfigs resolve against pinned Buildroot 2024.02.12 |
| Board post-build hook | Staging smoke test installs ARM binaries, diagnostics, networking scripts, tone and compiled overlays |
| Full hardware image assembly | Buildroot 2024.02.12 with supplied external ARMv6 musl GCC 13.3 toolchain builds a 120 MiB SD image: aligned FAT boot, 23 MiB SquashFS root and 64 MiB ext4 data; SHA-256 `814b54433d6d2132f51602268146e115a3b7897a1b2b436024addd2bbdfb2e82` |
| Hardware image in QEMU | Kernel 6.1.61 reaches `/sbin/init`; partition 2 mounts read-only as SquashFS and partition 3 mounts as ext4. QEMU reports an emulated MMC timeout later; peripherals are not qualified by this boot |
| Static checks | Shell syntax, Python compilation and Git whitespace checks pass |
| Developer/soak tools | Desktop startup and one-sample resource/service monitor smoke tests pass |
| Visual review | 14 headless fixtures inspected for home, apps, call/USSD/SIM/STK/alarm states |

Integration coverage includes fragmented and multiple frames, oversized requests, malformed/duplicate-key JSON, honest call connection timing, received SMS persistence/deduplication, multipart reception across daemon restart, PDU submission, unknown submission after crash without replay, SIM PIN readiness/unlock, STK session validation, mock Wi-Fi errors, alarm snooze/dismiss/restart/clock rollback, launcher reconnection retaining a draft, contacts/settings/drafts, corrupt-store refusal, unsafe-archive rejection and bounded supervisor restart failure.

Core sanitizer checks cover UTF-8/JSON limits, SMS coding and payload bounds, concurrent cross-process storage updates, incomplete restore blocking, interrupted temporary files, AT command serialization and poisoning, interrupt preemption/self-dismissal, calculator errors, text measurement/clipping/scroll bounds, escaped Unicode SSIDs, duplicate/dense Wi-Fi scan bounds and bounded subprocess execution.

Local evidence files: `/tmp/featurephone-test.log`, `/tmp/featurephone-sanitize.log`, `/tmp/featurephone-qemu-test.log`, `/tmp/qemu_verify.ppm`, `/tmp/qemu_verify.boot.log`, `/tmp/featurephone-ui-review.png`, `/tmp/featurephone-hardware-build.log`, `/tmp/featurephone-hardware-qemu.log`, and `/tmp/featurephone-hardware-build/images/sdcard.img`. Temporary paths are session artifacts, not committed fixtures. CI uploads sanitizer and QEMU evidence when run; the workflow has not yet executed on GitHub.

The native empty-data 14-screen fixture run measured **5,900 KiB maximum RSS and 0.06 seconds elapsed** using `/usr/bin/time -v`. This is a desktop renderer baseline, not full OS RAM, device frame latency, boot time or power consumption. The provisional <35 MB and <3-second targets remain unverified.

## Hardware release gates

1. Flash and boot the assembled Buildroot image on the phone. Confirm read-only root, /data mount, installed firmware/custom overlays, display identity and all keys against the authoritative GPIO map. Compare PCB wiring; GPIO2/3 are now Call/End and GPIO14/15 belong to UART. Validate display backlight separately from PWM audio.
2. Record board/modem revisions, firmware version, SIM/carrier, UART levels/baud, power supply and antenna. Test absent/locked SIM, registration/no service and recovery. Qualify incoming/outgoing/declined/busy calls, real caller ID/history, actual connection timing and duration across daemon restart. Validate the analog voice path before exposing speaker/mute/DTMF controls.
3. Test short, extended GSM, Unicode and multipart SMS in both directions, delayed prompts, full SIM/history, network refusal, duplicate delivery, modem removal and power loss during submission. Confirm uncertain submissions never replay. Test USSD continuation/cancel/expiry and each supported STK command on the actual SIM. Carrier delivery receipts and unsupported STK alphabets remain outside this implementation.
4. Qualify station scan/association, spaces/Unicode SSIDs, wrong credentials, DHCP loss, radio removal and repeated station/AP/off transitions. Confirm the observed SSID/IP and unique hotspot credential; the scripts assume exclusive ownership of wlan0.
5. Qualify alarm firing while the UI is closed/asleep, missed alarms, midnight, timezone/DST changes, clock corrections, snooze/dismiss and reboot. Configure the supplied tone only after verifying a separate ALSA output. Confirm brightness/sleep/wake and measured battery/charging data if sensing hardware exists.
6. Run controlled low-space/read-only-data and power-cut experiments with backed-up test data. Verify fsync/rename semantics on the real SD/storage stack and recovery after interrupted restore. Do not claim immunity to media/controller failure. Test backup/restore and rollback to a retained image.
7. Measure boot-to-usable, idle/peak system RAM, CPU, render/input latency and idle/active power. Test process kills, blocked peripherals, input bursts and repeated boots. The supervisor handles process exits with bounded restart and logs; a device-level watchdog for system/service hangs must be selected and qualified separately.
8. Run the 72-hour soak with scheduled manual calls/messages, Wi-Fi transitions, alarm events and sleep/wake cycles. On the phone run `phone-soak 259200 60 /data/qualification.log`; it samples service snapshots, memory/load, storage and supervisor health, rotating private logs. It never initiates billable operations. Review logs and retain measured trends and the outcome of every recovery scenario.

Release only after these gates have recorded evidence and no unexplained crash, hang, unbounded growth, silent loss or false success. Remaining software limitations and operating assumptions are documented in [OS operation](README.md), [telephony](services/telephonyd/README.md), [Wi-Fi](services/wifid/README.md) and [hardware build](buildroot/README.md).
