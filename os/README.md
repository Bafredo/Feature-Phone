# FeaturePhone OS Stack

This directory contains the entire operating system, services, and user interface software stack for the Raspberry Pi Zero W Feature Phone.

---

## Directory Organization

```text
os/
├── launcher/               # Pure C++ LVGL UI & App Engine
│   ├── include/            # Core interfaces (App, AppManager, StatusBar, Theme)
│   ├── src/                # Core window engine, event loop & input dispatcher
│   ├── apps/               # Modular applications:
│   │   ├── calls/          # Phone dialer, in-call screen, call history
│   │   ├── sms/            # SMS inbox, thread viewer, T9 text composer
│   │   ├── contacts/       # Address book storage and search
│   │   ├── email/          # Lightweight IMAP/SMTP client
│   │   ├── internet/       # Text/article reader engine
│   │   ├── calculator/     # Numeric calculator
│   │   ├── clock/          # Clock, timer, and alarm manager
│   │   ├── wifi/           # AP hotspot / STA Wi-Fi manager
│   │   └── settings/       # System volume, display, date/time, battery
│   ├── assets/             # Vector icons and fonts
│   └── CMakeLists.txt      # Multi-target build (PC Simulator & Target Linux)
│
├── services/               # Background Daemons
│   ├── telephonyd/         # C++ SIM800C AT engine (Calls, SMS, Signal)
│   └── wifid/              # Wi-Fi AP / STA connection manager
│
├── drivers/                # Hardware Device Tree Overlays
│   └── device-tree/        # DTS files for SPI display, matrix keypad, I2S
│
└── buildroot/              # Buildroot embedded Linux configuration
    ├── configs/            # Pi Zero W defconfig (musl, busybox, dropbear)
    └── board/              # Rootfs overlays and auto-boot scripts
```

---

## Key Principles

1. **Pure C++ UI with LVGL**: Minimal RAM footprint (<6 MB), direct hardware rendering on `/dev/fb0` or `/dev/fb1`.
2. **Dual-Target Development**: Every UI component can be compiled and tested on your desktop PC using keyboard navigation before deploying to the Raspberry Pi.
3. **Decoupled Architecture**: Telephony (`telephonyd`) and Networking (`wifid`) run as independent background daemons communicating with the UI over lightweight UNIX domain sockets.
