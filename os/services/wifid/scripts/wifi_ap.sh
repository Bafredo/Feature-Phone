#!/bin/sh
set -eu
CONF_DIR=${1:-/data/wifi}
IFACE=wlan0
killall hostapd dnsmasq wpa_supplicant udhcpc 2>/dev/null || true
ip link set "$IFACE" down
ip addr flush dev "$IFACE"
ip addr add 192.168.4.1/24 dev "$IFACE"
ip link set "$IFACE" up
hostapd -B -P /run/hostapd.pid "$CONF_DIR/hostapd.conf"
dnsmasq -C "$CONF_DIR/dnsmasq.conf" --pid-file=/run/dnsmasq.pid --dhcp-leasefile=/run/dnsmasq.leases
