# FeaturePhone: Raspberry Pi Zero W Minimal Feature Phone

A custom, low-power, minimalist feature phone built on the **Raspberry Pi Zero W** platform with a **240 × 320 SPI TFT display**, **pure-black UI**, **hardware 3×4 matrix keypad with anti-ghosting diodes**, **5-way D-Pad navigation**, and **SIM800C cellular connectivity**.

---

## 1. Project Overview & Vision

* **Hardware Platform**: Raspberry Pi Zero W (BCM2835 ARMv6 @ 1 GHz, 512 MB RAM, onboard Wi-Fi/BT).
* **Operating System**: Custom minimal Linux (built with Buildroot, `musl libc`, BusyBox `init`, read-only rootfs, zero desktop bloat).
* **Memory Target**: Entire OS + UI runs in **< 35 MB of RAM**, leaving 475+ MB free.
* **Boot Time**: Cold boot directly into the launcher in **< 3 seconds**.
* **UI & Graphics**: Pure C++ utilizing **LVGL** (Light and Versatile Graphics Library) directly on the Linux Framebuffer / DRM/KMS.
* **Design Aesthetic**: Minimalist **pure-black** monochrome theme (deep black `#0A0A0A`, charcoal cards `#181818`, crisp white `#FFFFFF` text/icons, high-contrast D-pad focus indicators).
* **Developer Friendly**: 
  * Run UI natively on desktop PC with keyboard simulation for rapid development.
  * Over-the-air development via Dropbear SSH & SFTP over Wi-Fi (AP and STA modes).
  * Go support: write standalone utilities or daemons anytime via `GOOS=linux GOARCH=arm GOARM=6 go build`.

---

## 2. Hardware Architecture & Pinout

```text
 ┌─────────────────────────────────────────────────────────────┐
 │                    Raspberry Pi Zero W                      │
 └──────┬──────────────┬──────────────┬──────────────┬─────────┘
        │ SPI0         │ GPIO Matrix  │ UART         │ I2S / Audio
        ▼              ▼              ▼              ▼
 ┌──────────────┐┌──────────────┐┌──────────────┐┌──────────────┐
 │  240x320 TFT ││ 3x4 Keypad + ││   SIM800C    ││ Audio Codec  │
 │  (ST7789 /   ││ D-Pad & Soft ││  Cellular    ││ (I2S DAC/ADC │
 │   ILI9341)   ││ with Diodes  ││ (Calls, SMS) ││  or Analog)  │
 └──────────────┘└──────────────┘└──────────────┘└──────────────┘
```

### Key Hardware Interfaces
1. **Display (240 × 320 SPI TFT)**:
   * Controller: ST7789 or ILI9341 over SPI0 (`MOSI`, `SCLK`, `CS`, `DC`, `RST`, `BL`).
   * Color depth: RGB565 (16-bit). Frame rate: ~30–40 FPS at 32–40 MHz SPI clock.
2. **Keypad & Navigation Controls**:
   * Matrix: 3 Columns × 4 Rows with anti-ghosting diodes (power flows from Columns to Rows).
   * Nav: Up, Down, Left, Right, Center/OK.
   * Softkeys: Left Softkey (Select/Options), Right Softkey (Back/End).
   * Input Driver: Handled via Linux `matrix_keypad` / `gpio-keys` device tree overlay or dedicated coprocessor.
3. **Cellular Module (SIM800C)**:
   * Interface: Primary UART (`/dev/ttyAMA0` on GPIO 14/15) controlled by `telephonyd` C++ daemon.
   * Functions: 2G voice calls, SMS, network registration, signal quality reporting.
   * Audio: Analog handset audio routed to SIM800C audio pins (`MICP/MICN`, `SPKP/SPKN`).
4. **Networking**:
   * Broadcom BCM43438 Wi-Fi supporting STA (Client) and AP (Hotspot) modes.
   * Dropbear SSH server for file transfer and remote terminal access.

---

## 3. Software Architecture

```text
┌─────────────────────────────────────────────────────────────────────────┐
│                     PURE C++ PHONE LAUNCHER (LVGL)                      │
│                                                                         │
│   ┌─────────────────────────────────────────────────────────────────┐   │
│   │ Status Bar: Carrier | Battery | Signal Bars | Wi-Fi | 12:00     │   │
│   ├─────────────────────────────────────────────────────────────────┤   │
│   │                    3x3 App Grid (Active Focus)                  │   │
│   │   [Calls]         [SMS]           [Contacts]                    │   │
│   │   [Email]         [Internet]      [Calculator]                  │   │
│   │   [Clock]         [Alarms]        [Settings]                    │   │
│   ├─────────────────────────────────────────────────────────────────┤   │
│   │ Softkey Bar: [Select]                                    [Back] │   │
│   └─────────────────────────────────────────────────────────────────┘   │
│                                                                         │
│   App Manager & Lifecycle Hook Interface (app.h)                        │
└────────────────────────────────────┬────────────────────────────────────┘
                                     │ IPC / UNIX Sockets
┌────────────────────────────────────┴────────────────────────────────────┐
│                       LIGHTWEIGHT SYSTEM SERVICES                       │
│                                                                         │
│   telephonyd (C++)          wifid (Shell/C++)        dropbear           │
│   - SIM800C AT engine       - STA (wpa_supplicant)   - SSH daemon       │
│   - Call state machine      - AP (hostapd/dnsmasq)   - SFTP server      │
│   - SMS storage & alerts    - Hotspot toggle                            │
└─────────────────────────────────────────────────────────────────────────┘
```

---

## 4. UI Specification: Pure Black Edition (240 × 320)

* **Display Resolution**: 240 pixels (W) × 320 pixels (H) portrait.
* **Palette**:
  * Display Canvas: `#0A0A0A` (Deep matte black).
  * Normal Tiles: `#181818` (Dark charcoal with 7px rounded corners).
  * Active/Focused Tile: `#242424` with bright `#FFFFFF` 2px border for immediate D-pad feedback.
  * Primary Text & Icons: `#FFFFFF` / `#E5E5E5`.
  * Secondary / Labels: `#B4B4B4`.
* **Grid Layout**:
  * 3 columns of 68px width, 3 rows of 62px height.
  * 10px horizontal margins, 8px grid gaps.
  * D-Pad navigates seamlessly across tiles with automatic wrap-around.
* **Softkeys**:
  * Left Softkey: Context-sensitive (`Select`, `Options`, `Call`).
  * Right Softkey: Context-sensitive (`Back`, `Clear`, `Exit`).

---

## 5. Telephony Interrupts, Notifications & SIM Toolkit (STK)

### 5.1 Telephony Interrupts (High-Priority Screen Takeover)
Telephony events pause the currently active foreground app and present an immediate modal overlay:
1. **Incoming Call (`RING`, `+CLIP`)**:
   * Takes over screen instantly with caller name/number.
   * Green Call button = Answer (`ATA`), Red End button = Reject (`ATH`).
   * When call finishes (`NO CARRIER`), gracefully dismisses back to previous screen state.
2. **In-Call Screen**:
   * Shows active call duration, caller ID, and options (Mute, Speaker, Keypad DTMF).
3. **USSD Dialogs (`+CUSD`)**:
   * Interactive modal for carrier balance queries and menu selections (`*100#`).
4. **Class 0 (Flash SMS)**:
   * Urgent full-screen message popups that demand immediate user acknowledgment.

### 5.2 Notification & Launcher Badge System
1. **Status Bar Indicators**:
   * Unread SMS icon (`✉`), missed call indicator, active Wi-Fi, battery percentage, cellular signal bars.
2. **App Tile Badges**:
   * In the 3×3 grid, tiles dynamically display badge counters:
     * `Calls`: Count of missed calls.
     * `SMS`: Count of unread text messages.
     * `Email`: Count of unread emails.
3. **Toast Banners**:
   * Non-blocking temporary overlay banner (e.g. "New SMS from Alice") at the screen header/footer with Left Softkey mapping to "View".

### 5.3 SIM Application Toolkit (STK / SAT)
Full support for carrier SIM services (e.g., M-Pesa, Mobile Money, Roaming, SIM Banking):
* **Proactive SIM Command Engine**: Handled via `AT+STK=1` and `+STKPCI` indications in `telephonyd`.
* **Interactive Prompts**:
  * `DISPLAY TEXT` (0x21): Transaction receipts and carrier alerts.
  * `GET INPUT` / `GET INKEY` (0x23): Secret PIN entry for mobile financial transactions.
  * `SELECT ITEM` (0x24): Navigable carrier menus with D-pad navigation.
  * `SET UP MENU` (0x25): Registers the carrier root application in the launcher.
* **Terminal Response**: User selections or PIN entries are packaged and sent back to the SIM card via `AT+STKTR`.

---

## 6. Repository Layout

```text
FeaturePhone/
├── README.md               # End-to-end master documentation & architecture
├── design/                 # Hardware 3D CAD files (OpenSCAD, STLs)
│   └── v1/                 # Front cover, button cutouts, chassis
├── keypad/                 # Keypad hardware testing & firmware
│   └── test/               # ESP32-S3 PlatformIO anti-ghosting test rig
└── os/                     # Operating System & Phone Software Stack
    ├── launcher/           # Pure C++ LVGL UI, App Manager & Desktop Simulator
    │   ├── include/        # Core interfaces (App, AppManager, StatusBar, Theme)
    │   ├── src/            # Core engine implementation & event loop
    │   ├── apps/           # Modular C++ phone applications
    │   ├── assets/         # Icons, glyphs, and embedded font configurations
    │   └── CMakeLists.txt  # Multi-target build (Desktop PC Simulator & Pi Framebuffer)
    ├── services/           # Background daemons
    │   ├── telephonyd/     # SIM800C cellular modem driver (Calls, SMS)
    │   └── wifid/          # Wi-Fi AP / STA controller
    ├── drivers/            # Device Tree source overlays (.dts/.dtsi)
    └── buildroot/          # Minimal Linux OS configuration for Raspberry Pi Zero W
```

---

## 7. End-to-End Development Roadmap

### Phase 1: Hardware & Physical Interfaces
- [x] Keypad 3×4 matrix hardware validation with anti-ghosting diodes (ESP32-S3 test rig).
- [x] Chassis CAD design in OpenSCAD (front cover, screen opening, button cutouts).
- [ ] Connect keypad & D-Pad directly to Pi Zero W GPIO matrix.
- [ ] Wire SIM800C module and test serial AT communication on Pi UART.

### Phase 2: C++ Launcher & Desktop Simulation
- [x] Scaffold modular C++ launcher with Pure Black theme and bitmap icons.
- [x] Implement D-Pad navigation, 3×3 grid focus manager, multi-page horizontal scrolling, and softkey bar.
- [x] Add PC Desktop Simulator target (build and test UI with keyboard on Linux PC).
- [x] Implement Notification & App Tile Badge System (Unread SMS badge).
- [x] Implement core applications:
  - [x] `Calls` (Dialer + In-Call UI with timer)
  - [x] `SMS` (Message Inbox + T9 Multi-Tap Composer)
  - [x] `Contacts` (Phonebook storage with one-touch dialing)
  - [x] `Calculator` (Arithmetic math engine)
  - [x] `Clock` (Digital clock + Stopwatch tabs)
  - [x] `Alarms` (Configurable alarms with D-Pad minute adjustment)
  - [x] `Settings` (Display, audio, connectivity toggles & sliders)
  - [ ] `STK` (SIM Application Toolkit / Carrier Services / M-Pesa)
  - [ ] `Email` (Minimal text mail reader)
  - [ ] `Internet` (Minimal article/reader engine)

### Phase 3: Telephony & Networking Services
- [x] Implement `telephonyd` C++ daemon for SIM800C UART communication (real UART & mock simulator).
- [x] Implement Proactive SIM Command engine for STK (`+STKPCI`, `AT+STKTR`, M-Pesa PIN dialogs).
- [x] Build UNIX domain socket IPC interface between `telephonyd` and the UI apps (`/tmp/telephonyd.sock`).
- [x] Implement full-screen telephony interrupts (Incoming Call, USSD menus, STK M-Pesa prompt).
- [x] Implement `wifid` script/daemon for switching between Wi-Fi Station and Hotspot modes.

### Phase 4: Minimal Linux OS & Rapid QEMU Emulation Pipeline
- [x] ARMv6 cross-compilation toolchain configured for Pi Zero W (musl libc, hard-float VFP).
- [x] Configure custom Buildroot image for Pi Zero W (`musl`, BusyBox `init`, stripped kernel).
- [x] Integrate ST7789/ILI9341 SPI display driver via Device Tree overlay (`tft240x320-spi.dts`).
- [x] Integrate 3x4 matrix keypad and 5-way D-Pad via Device Tree overlays (`matrix-keypad.dts`, `nav-buttons.dts`).
- [x] Configure read-only root filesystem (`squashfs`) with writable overlay for user data.
- [x] Auto-boot system into C++ launcher on Linux Framebuffer (`/dev/fb0`) via `/etc/init.d/S99launcher`.
- [x] Sub-second fast packaging pipeline (`mke2fs -d` in < 50ms) decoupled from base OS.
- [x] Full-system QEMU Raspberry Pi Zero emulation (`qemu-system-arm -M raspi0`).
- [x] Automated boot test and framebuffer screenshot capture in < 5s (`make test-qemu`).

---

## 8. Rapid Development & QEMU Emulation Pipeline

The operating system development workflow is designed for **sub-second iteration** without slow Buildroot full rebuilds:

```bash
# 1. Cross-compile all apps & services for ARMv6 and repack disk image (< 2 seconds):
make arm

# 2. Boot FeaturePhone OS inside QEMU (interactive serial console):
make qemu

# 3. Boot FeaturePhone OS inside QEMU with graphical window:
make qemu-gui

# 4. Run automated headless test and verify screenshot:
make test-qemu
```

### Resource Footprint on Target (ARMv6 / Pi Zero W):
- **Boot Time**: ~2.4 seconds to interactive UI
- **RAM Usage**: **7 MB** total used out of 432 MB (418 MB free)
- **Active Daemons**: `telephonyd` (SIM800C/STK), `wifid` (Station/Hotspot), `launcher` (Pure Black UI)
