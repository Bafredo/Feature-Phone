#!/bin/sh
# wifi_scan.sh - Scan available wireless networks
set -e

IFACE="wlan0"

# Use wpa_cli if running, else iw scan
if pgrep -x "wpa_supplicant" > /dev/null; then
    wpa_cli -i "$IFACE" scan > /dev/null 2>&1 || true
    sleep 1
    wpa_cli -i "$IFACE" scan_results 2>/dev/null | awk 'NR>2 {print $5 "\t" $3}'
else
    iw dev "$IFACE" scan 2>/dev/null | grep -E "SSID:|signal:" | awk '
        /signal:/ {sig=$2}
        /SSID:/ {print $2 "\t" sig}
    '
fi
