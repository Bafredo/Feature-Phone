#!/bin/sh
set -eu
TARGET_DIR=$1
BOARD_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
PROJECT_ROOT=$(CDPATH= cd -- "$BOARD_DIR/../../../.." && pwd)
if [ -f "$TARGET_DIR/etc/inittab" ]; then
    sed -i '/::sysinit:\/bin\/mount -o remount,rw \/$/d; /::respawn:.*getty/d' "$TARGET_DIR/etc/inittab"
fi
mkdir -p "$TARGET_DIR/boot/overlays" "$TARGET_DIR/usr/bin" "$TARGET_DIR/usr/libexec/wifid" "$TARGET_DIR/data"
install -m 0644 "$BOARD_DIR/config.txt" "$TARGET_DIR/boot/config.txt"
install -m 0644 "$BOARD_DIR/cmdline.txt" "$TARGET_DIR/boot/cmdline.txt"
for spec in launcher:launcher services/telephonyd:telephonyd services/wifid:wifid services/alarmd:alarmd services/supervisor:phone-supervise; do
    component=${spec%:*}
    binary=${spec#*:}
    source="$PROJECT_ROOT/os/$component/bin/${binary}_arm"
    [ -f "$source" ] || { echo "Missing $source; build ARM components first" >&2; exit 1; }
    install -m 0755 "$source" "$TARGET_DIR/usr/bin/$binary"
done
if [ -n "${FEATUREPHONE_CROSS_PREFIX:-}" ]; then
    CROSS_PREFIX=$FEATUREPHONE_CROSS_PREFIX
elif [ -x "$HOST_DIR/bin/arm-linux-gcc" ]; then
    CROSS_PREFIX=$HOST_DIR/bin/arm-linux-
elif [ -x "$HOST_DIR/bin/arm-buildroot-linux-musleabihf-gcc" ]; then
    CROSS_PREFIX=$HOST_DIR/bin/arm-buildroot-linux-musleabihf-
else
    echo "Missing ARM C/C++ cross-compiler in $HOST_DIR/bin" >&2
    exit 1
fi
"${CROSS_PREFIX}gcc" -O2 -Wall -Wextra "$PROJECT_ROOT/os/tools/keypad_cli.c" -o "$TARGET_DIR/usr/bin/keypad"
"${CROSS_PREFIX}g++" -std=c++17 -O2 -DTARGET_EMBEDDED "$PROJECT_ROOT/os/tools/phone_status.cpp" -o "$TARGET_DIR/usr/bin/phone-status"
for script in "$PROJECT_ROOT/os/services/wifid/scripts/"*.sh; do
    install -m 0755 "$script" "$TARGET_DIR/usr/libexec/wifid/"
done
for overlay in matrix-keypad nav-buttons tft240x320-spi; do
    "${HOST_DIR:?Buildroot HOST_DIR required}/bin/dtc" -@ -I dts -O dtb -o "$TARGET_DIR/boot/overlays/$overlay.dtbo" "$PROJECT_ROOT/os/drivers/device-tree/$overlay.dts"
done
chmod 700 "$TARGET_DIR/data"
mkdir -p "$TARGET_DIR/usr/share/featurephone"
install -m 0644 "$PROJECT_ROOT/os/launcher/assets/alarm.wav" "$TARGET_DIR/usr/share/featurephone/alarm.wav"
install -m 0755 "$PROJECT_ROOT/os/tools/soak.sh" "$TARGET_DIR/usr/bin/phone-soak"
chmod +x "$TARGET_DIR/etc/init.d/"S*
printf 'zerophone\n' > "$TARGET_DIR/etc/hostname"
