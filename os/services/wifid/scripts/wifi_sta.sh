#!/bin/sh
# wifi_sta.sh - Switch wlan0 to Station (Client) mode
set -e

IFACE="wlan0"
WPA_CONF="/etc/wpa_supplicant/wpa_supplicant.conf"

echo "[wifid] Switching $IFACE to Station (STA) mode..."

# Kill any running AP daemons
killall hostapd 2>/dev/null || true
killall dnsmasq 2>/dev/null || true

# Bring down and clear IP
ip addr flush dev "$IFACE" 2>/dev/null || true
ip link set "$IFACE" down

# Bring up interface
ip link set "$IFACE" up

# Start wpa_supplicant if not running
if ! pgrep -x "wpa_supplicant" > /dev/null; then
    wpa_supplicant -B -i "$IFACE" -c "$WPA_CONF"
fi

# Request DHCP address via BusyBox udhcpc
udhcpc -i "$IFACE" -b -q -p /var/run/udhcpc.pid

echo "[wifid] Station mode active. Assigned IP: $(ip -4 addr show dev $IFACE | grep -oP '(?<=inet\s)\d+(\.\d+){3}')"
