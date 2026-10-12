# FeaturePhone

A keypad phone for Raspberry Pi Zero W, with a SIM800C modem and a 240×320 SPI display. The OS is a C++17 application stack on embedded Linux: a custom bitmap renderer, Linux framebuffer/input drivers, BusyBox init, and independent telephony, Wi-Fi and alarm services.

The launcher provides Calls, SMS, Contacts, Calculator, Clock, Alarms, Settings and Wi-Fi. SIM Apps appears when the modem reports supported SIM Toolkit capabilities. Contacts, messages, drafts, call history, alarms and settings persist across restart. Normal operation starts with empty user data; simulation is explicit.

```sh
make native
./os/tools/run_desktop.sh
make test
make sanitize
make arm
make test-qemu
```

Native prerequisites: GNU make, a C++17 compiler, Python 3 and X11 development headers (`g++ libx11-dev` on Debian/Ubuntu). ARM builds expect the ARMv6 hard-float musl toolchain at `os/toolchain`; image assembly also needs `mke2fs`. QEMU tests require `qemu-system-arm` with `raspi0` support. Build outputs and local toolchains are ignored by Git.

For screenshots without an X server:

```sh
FEATUREPHONE_DATA_DIR=/tmp/phone-preview-data ./os/launcher/bin/launcher_sim --test --output /tmp/phone-preview
```

See [OS architecture and operation](os/README.md), [hardware image build](os/buildroot/README.md), [authoritative GPIO map](os/drivers/device-tree/README.md), and [qualification evidence and remaining hardware gates](os/QUALIFICATION.md). [The implementation plan](OS_ROBUSTNESS_PLAN.md) records the original scope and current status.

`design/` contains the physical design and `keypad/test/` the separate ESP32 keypad test rig. Software tests and QEMU do not establish real modem, audio, battery, Wi-Fi, display-controller or power-cut reliability. Nothing in these build commands flashes a physical device.
