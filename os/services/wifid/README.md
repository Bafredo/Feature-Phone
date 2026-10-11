# wifid: Wi-Fi Station & Hotspot Manager

`wifid` manages the Raspberry Pi Zero W onboard BCM43438 Wi-Fi chip, supporting dynamic switching between **Client mode (STA)** and **Access Point mode (AP / Hotspot)**.

## Modes

1. **Station Mode (STA)**:
   * Client connection to existing Wi-Fi networks (home/office/phone tethering).
   * Backed by `wpa_supplicant` via `/etc/wpa_supplicant/wpa_supplicant.conf`.
   * IP address leased via DHCP client (`udhcpc`).

2. **Access Point Mode (AP / Hotspot)**:
   * Broadcasts a standalone Wi-Fi hotspot (e.g. `FeaturePhone-AP`).
   * Backed by `hostapd` and lightweight DHCP/DNS server (`dnsmasq`).
   * Allows connecting your laptop or tablet directly to the phone for SSH access or file transfer anywhere in the field.

## Control
Controlled via scripts in `scripts/` or UNIX socket commands from the `WiFi` settings application.
