#!/bin/sh
# wifi_ap.sh - Switch wlan0 to Access Point (Hotspot) mode
set -e

IFACE="wlan0"
AP_IP="192.168.4.1/24"
HOSTAPD_CONF="/etc/hostapd/hostapd.conf"
DNSMASQ_CONF="/etc/dnsmasq.conf"

echo "[wifid] Switching $IFACE to Access Point (AP / Hotspot) mode..."

# Terminate wpa_supplicant and DHCP client
killall wpa_supplicant 2>/dev/null || true
killall udhcpc 2>/dev/null || true

# Bring interface down, clear leases, set static IP
ip link set "$IFACE" down
ip addr flush dev "$IFACE" 2>/dev/null || true
ip addr add "$AP_IP" dev "$IFACE"
ip link set "$IFACE" up

# Start hostapd and dnsmasq
hostapd -B "$HOSTAPD_CONF"
dnsmasq -C "$DNSMASQ_CONF"

echo "[wifid] Access point active. Gateway: 192.168.4.1"
