#!/bin/sh
set -eu
# Buildroot's firmware/genimage stage takes the kernel and firmware from BINARIES_DIR.
# Copy custom overlays into that same boot-image source, not only the rootfs /boot.
mkdir -p "$BINARIES_DIR/rpi-firmware/overlays"
cp "$TARGET_DIR/boot/overlays/"*.dtbo "$BINARIES_DIR/rpi-firmware/overlays/"
cp "$TARGET_DIR/boot/config.txt" "$BINARIES_DIR/rpi-firmware/config.txt"
cp "$TARGET_DIR/boot/cmdline.txt" "$BINARIES_DIR/rpi-firmware/cmdline.txt"
GENIMAGE_TMP="$BUILD_DIR/genimage-featurephone"
rm -rf "$GENIMAGE_TMP"
"$HOST_DIR/bin/genimage" --rootpath "$TARGET_DIR" --tmppath "$GENIMAGE_TMP" --inputpath "$BINARIES_DIR" --outputpath "$BINARIES_DIR" --config "${BR2_EXTERNAL_FEATUREPHONE_PATH:-$PWD}/board/raspberrypi0w/genimage.cfg"
