#!/bin/sh
# post-build.sh - Prepare minimal FeaturePhone rootfs
set -e

TARGET_DIR="$1"
BOARD_DIR="$(dirname "$0")"

echo "[Buildroot] Executing FeaturePhone post-build customizations..."

# 1. Disable getty on tty1 so launcher has direct console ownership
if [ -f "$TARGET_DIR/etc/inittab" ]; then
    sed -i '/tty1::respawn:/d' "$TARGET_DIR/etc/inittab"
fi

# 2. Install config.txt and cmdline.txt to boot directory
install -d -m 0755 "$TARGET_DIR/boot"
install -m 0644 "$BOARD_DIR/config.txt" "$TARGET_DIR/boot/config.txt"
install -m 0644 "$BOARD_DIR/cmdline.txt" "$TARGET_DIR/boot/cmdline.txt"

# 3. Ensure permissions on init scripts and binaries
chmod +x "$TARGET_DIR/etc/init.d/S"* 2>/dev/null || true

# 4. Set host name
echo "zerophone" > "$TARGET_DIR/etc/hostname"

echo "[Buildroot] Post-build complete."
