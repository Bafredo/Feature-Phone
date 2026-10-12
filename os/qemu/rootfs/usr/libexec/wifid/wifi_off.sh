#!/bin/sh
# wifi_off.sh - Power down Wi-Fi interface to conserve battery
set -e

IFACE="wlan0"

echo "[wifid] Powering off $IFACE..."

killall hostapd 2>/dev/null || true
killall dnsmasq 2>/dev/null || true
killall wpa_supplicant 2>/dev/null || true
killall udhcpc 2>/dev/null || true

ip addr flush dev "$IFACE" 2>/dev/null || true
ip link set "$IFACE" down

echo "[wifid] Wi-Fi interface down."
