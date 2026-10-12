#!/bin/sh
set -eu
CONF_DIR=${1:-/data/wifi}
IFACE=wlan0
killall hostapd dnsmasq wpa_supplicant udhcpc 2>/dev/null || true
ip link set "$IFACE" down
ip addr flush dev "$IFACE"
ip link set "$IFACE" up
if [ ! -f "$CONF_DIR/wpa_supplicant.conf" ]; then
    umask 077
    printf 'ctrl_interface=/run/wpa_supplicant\nupdate_config=0\n' > "$CONF_DIR/wpa_supplicant.conf"
fi
wpa_supplicant -B -i "$IFACE" -c "$CONF_DIR/wpa_supplicant.conf" -P /run/wpa_supplicant.pid
udhcpc -i "$IFACE" -b -p /run/udhcpc.pid
