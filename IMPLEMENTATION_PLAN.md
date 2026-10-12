> Historical concept plan. Current OS behavior and release gates are documented in [os/README.md](os/README.md) and [os/QUALIFICATION.md](os/QUALIFICATION.md).

# FeaturePhone: Staged Implementation Plan

This plan breaks the development of the Raspberry Pi Zero W Feature Phone into **6 structured stages**, prioritizing fast feedback cycles, testability via PC simulation and QEMU, and reliable hardware integration.

---

## Stage Overview

```mermaid
flowchart LR
    S1["Stage 1<br/>PC Desktop Simulator<br/>& Pure-Black Launcher"] --> S2["Stage 2<br/>Core Phone Apps<br/>& T9 Input Engine"]
    S2 --> S3["Stage 3<br/>Telephony Daemon<br/>STK & Interrupts"]
    S3 --> S4["Stage 4<br/>Networking & Daemons<br/>(Wi-Fi AP/STA, SSH)"]
    S4 --> S5["Stage 5<br/>Buildroot Minimal OS<br/>& QEMU Testing"]
    S5 --> S6["Stage 6<br/>Physical Hardware<br/>Integration & Field Test"]
```

---

## Stage 1: PC Desktop Simulator & Pure-Black Launcher Engine

> **Goal**: A fully interactive 240×320 desktop simulator running the Pure Black UI, navigable via your PC keyboard.

### Tasks:
1. **Desktop Window & Renderer**:
   * Set up an X11 / framebuffer window wrapper targeting 240×320 portrait resolution.
   * Initialize LVGL graphics engine with custom pure-black palette (`#0A0A0A`, `#181818`, `#FFFFFF`).
2. **PC Keyboard Mapping**:
   * Map Arrow Keys $\rightarrow$ 5-way D-Pad (Up, Down, Left, Right).
   * Map Enter $\rightarrow$ Center / OK.
   * Map Numpad (0–9, *, #) $\rightarrow$ 3×4 numeric keypad.
   * Map `F1` / `F2` $\rightarrow$ Left / Right softkeys (`Select` / `Back`).
   * Map `C` / `E` $\rightarrow$ Green Call / Red End buttons.
3. **Core Shell Components**:
   * **Status Bar**: Live clock (`12:00`), battery gauge, cellular signal bars, Wi-Fi icon.
   * **3×3 App Grid**: 9 tiles with active focus highlight, smooth wrap-around, and D-pad navigation.
   * **Softkey Bar**: Bottom contextual action labels (`Select`, `Back`).

### Verification:
* Run `./bin/launcher_sim` on your PC. You can navigate the 3×3 grid with arrow keys, see the white active focus border move, and observe live clock updates.

---

## Stage 2: Core Phone Applications & T9 Text Engine

> **Goal**: Implement the primary feature phone apps within the C++ `App` interface.

### Tasks:
1. **App Navigation & Back-Stack**:
   * Implement `AppManager`: Launching a tile opens its view; pressing `Back` or Red End key smoothly exits back to the home grid.
2. **Calls App (`apps/calls`)**:
   * Dialer screen: Typing numbers on the keypad displays them in large font.
   * Active call mock view: Call duration counter, caller ID, in-call options.
   * Call log: Missed, dialed, and received history.
3. **SMS & T9 Text Input Engine (`apps/sms`)**:
   * Multi-tap T9 alphanumeric text composer (e.g. pressing `2` cycles `A` $\rightarrow$ `B` $\rightarrow$ `C` $\rightarrow$ `2`).
   * Conversation list & message reader.
4. **Contacts App (`apps/contacts`)**:
   * Phonebook storage (persisted to a lightweight JSON or SQLite database).
   * Search by name/number, add, edit, and one-touch dial.
5. **Utility Apps**:
   * `Calculator`: Basic arithmetic operations mapped to D-pad and numeric keys.
   * `Clock`: Time display, stopwatch, and alarm configuration.

### Verification:
* Launch `Calls`, dial numbers using the keypad, open `SMS`, compose a message using T9 typing, and navigate between apps seamlessly.

---

## Stage 3: Telephony Daemon (`telephonyd`), STK & Interrupts

> **Goal**: Background SIM800C AT engine, telephony interrupts, and SIM Application Toolkit (STK).

### Tasks:
1. **Serial AT Engine**:
   * Non-blocking C++ serial driver over UART (`termios`).
   * Auto-detection, baud rate handshake (115200), and SIM registration monitoring (`AT+CREG?`).
2. **Telephony Interrupts**:
   * Incoming Call: Catches `+CLIP: "+1234567890"` and triggers the full-screen call takeover dialog.
   * USSD: Handles balance inquiries (`AT+CUSD=1,"*100#",15`) and interactive menus.
   * Class 0 (Flash SMS): Immediate full-screen modal alert.
3. **SIM Application Toolkit (STK / SAT)**:
   * Initializes STK mode (`AT+STK=1`) and parses proactive indications (`+STKPCI`).
   * Handles `DISPLAY TEXT` (transaction receipt), `GET INPUT` (PIN entry dialog for M-Pesa/Mobile Money), and `SELECT ITEM` (carrier menus).
   * Sends user responses via Terminal Response (`AT+STKTR`).
4. **UNIX Socket IPC**:
   * Exposes `/var/run/telephonyd.sock` to connect the C++ UI with the daemon.

### Verification:
* Test with a PC mock script injecting simulated `RING`, USSD, and STK events into `/var/run/telephonyd.sock` to watch the UI pop up the corresponding screens.

---

## Stage 4: Networking & System Services (`wifid` & Dropbear)

> **Goal**: Wi-Fi station connection, AP hotspot toggle, and remote SSH file management.

### Tasks:
1. **Wi-Fi Manager (`services/wifid`)**:
   * **STA Mode**: Scan nearby networks, connect with WPA2 passphrase via `wpa_supplicant`.
   * **AP Mode**: Toggle hotspot broadcast using `hostapd` and `dnsmasq` for direct laptop-to-phone connection.
2. **Wi-Fi Settings App (`apps/wifi`)**:
   * UI screen to scan networks, enter password via T9 keypad, and toggle Hotspot mode.
3. **Dropbear SSH**:
   * Configure lightweight Dropbear daemon with SFTP support for over-the-air file editing and debugging.
4. **Email & Internet Apps**:
   * `apps/email`: Minimal IMAP/SMTP plain-text reader.
   * `apps/internet`: Lightweight article/text reader engine.

### Verification:
* Connect laptop to phone hotspot, verify SSH login (`ssh root@192.168.4.1`), and push files over SFTP.

---

## Stage 5: Minimal Buildroot OS & QEMU Validation

> **Goal**: Generate the bootable, read-only Linux image and test full boot in QEMU.

### Tasks:
1. **Buildroot Defconfig Setup**:
   * Target: ARMv6 (BCM2835 / Raspberry Pi Zero W).
   * C Library: `musl`. Init system: BusyBox `init`.
   * Stripped kernel configuration (BCM2835, SPI, UART, input, audio).
2. **Filesystem Structure**:
   * Read-only `squashfs` / `ext4` rootfs for power-cut safety.
   * Writable `/data` overlay partition for user contacts, SMS, and credentials.
   * Auto-boot service (`/etc/init.d/S99launcher`) starting the UI on boot.
3. **QEMU Emulation**:
   * Boot the generated `sdcard.img` inside `qemu-system-arm -M raspi0`.
   * Verify boot timing (<3 seconds to launcher), networking, and daemon startup.

### Verification:
* Complete boot from QEMU command line into the running launcher without any shell prompt.

---

## Stage 6: Physical Hardware Integration & Field Testing

> **Goal**: Bring up the physical phone with the 3D printed chassis, 240×320 SPI display, keypad, and SIM800C.

### Tasks:
1. **Display & Keypad Bring-up**:
   * Flash Buildroot image to Micro-SD card and insert into Pi Zero W.
   * Verify ST7789 / ILI9341 SPI display via device-tree overlay.
   * Wire the 3×4 diode matrix keypad and D-pad to Pi GPIOs; verify Linux input events via `evdev`.
2. **Cellular Hardware Connection**:
   * Connect SIM800C to Pi UART (GPIO 14/15) and wire analog audio (earpiece and microphone).
   * Insert physical SIM card and test live 2G network registration.
3. **Field Testing**:
   * Place and receive real cellular voice calls.
   * Send and receive real SMS.
   * Test live carrier SIM Toolkit (e.g. M-Pesa balance check and PIN prompt).
   * Measure idle battery current consumption.

---

## Summary Matrix

| Stage | Focus Area | Primary Environment | Output / Deliverable |
|---|---|---|---|
| **Stage 1** | Launcher & Visuals | Desktop PC | 240×320 Pure Black Simulator |
| **Stage 2** | Core Phone Apps | Desktop PC | Calls, SMS, Contacts, T9 Engine |
| **Stage 3** | Telephony & STK | PC / Mock UART | `telephonyd` Daemon, STK Dialogs |
| **Stage 4** | Wi-Fi & Services | PC / Linux | Hotspot/STA Toggle, SSH, Email |
| **Stage 5** | Operating System | Buildroot / QEMU | Bootable `sdcard.img` (<3s boot) |
| **Stage 6** | Hardware Assembly | Physical Pi Zero W | Complete Working Feature Phone |