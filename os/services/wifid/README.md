# wifid

Wi-Fi is an asynchronous launcher service. It executes bounded argv-based system commands, writes private WPA/hostapd configuration and uses `wpa_cli`, `hostapd_cli` and `ip` observations for status. Configuration acceptance is displayed as connecting until association and an IP are observed. Hotspot credentials are random per installation and stored privately; no shared production password exists.

Actions are `get_status`, `scan`, `set_mode` (`off`, `sta`, `ap`), and `connect` (`ssid`, `psk`). Frames follow the [shared protocol](../../README.md). `--mock` explicitly enables fixtures; absent hardware never enables them.

Station/AP scripts restart their owned network stack before switching modes. The current dedicated-device implementation uses `killall` for hostapd/dnsmasq/wpa_supplicant/udhcpc and expects exclusive ownership of wlan0. Do not run it on a desktop network stack. `FEATUREPHONE_WIFI_SCRIPT_DIR` selects the installed script location. Status survives daemon restart through observation of running network services; a new device starts off until station or AP is selected.

Supported credentials are open networks or WPA passphrases of 8–63 printable ASCII bytes, with SSID up to 32 UTF-8 bytes. Enterprise/EAP, WPA3 provisioning, multiple interfaces, saved-network selection and automatic boot reconnection are not implemented. Real scans, bad credentials, DHCP loss and repeated mode transitions remain hardware test gates. Host tests run mock mode and cannot qualify the radio or shell networking stack.
