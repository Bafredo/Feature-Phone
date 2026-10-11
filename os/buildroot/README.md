# Buildroot Minimal Linux Configuration for Pi Zero W

This directory houses the Buildroot configuration and board files to generate an ultra-fast, minimal Linux OS image.

## Target Configuration
* **Architecture**: ARMv6 (Broadcom BCM2835 / Raspberry Pi Zero W).
* **C Library**: `musl` (lean, high performance, fast boot).
* **Init System**: BusyBox `init` (boots in under 2 seconds, no systemd overhead).
* **Services Included**:
  * Dropbear SSH server + SFTP.
  * `wpa_supplicant`, `hostapd`, `dnsmasq`.
  * ALSA / audio support.
  * Direct framebuffer and Linux input subsystems.
* **Auto-Start**:
  * Runs `/etc/init.d/S99launcher` which launches the C++ phone UI directly on `/dev/tty1` with zero desktop or login prompt.
* **Filesystem**:
  * Read-only `squashfs` / `ext4` rootfs to ensure 100% immunity to SD card corruption on sudden power loss.
  * Small writable overlay partition for contacts, SMS messages, and configuration.
