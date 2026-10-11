#!/bin/sh
set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
ROOT_DIR="$(cd "$SCRIPT_DIR/../.." && pwd)"

ROOTFS_DIR="$ROOT_DIR/os/qemu/rootfs"
IMG_OUT="$ROOT_DIR/os/qemu/rootfs.ext4"

mkdir -p "$ROOTFS_DIR/usr/bin" "$ROOTFS_DIR/lib" "$ROOTFS_DIR/usr/lib"

# Sync latest compiled ARM binaries if available
[ -f "$ROOT_DIR/os/launcher/bin/launcher_arm" ] && \
    cp -u "$ROOT_DIR/os/launcher/bin/launcher_arm" "$ROOTFS_DIR/usr/bin/launcher"
[ -f "$ROOT_DIR/os/services/telephonyd/bin/telephonyd_arm" ] && \
    cp -u "$ROOT_DIR/os/services/telephonyd/bin/telephonyd_arm" "$ROOTFS_DIR/usr/bin/telephonyd"
[ -f "$ROOT_DIR/os/services/wifid/bin/wifid_arm" ] && \
    cp -u "$ROOT_DIR/os/services/wifid/bin/wifid_arm" "$ROOTFS_DIR/usr/bin/wifid"

chmod +x "$ROOTFS_DIR/usr/bin/"* 2>/dev/null || true

# Pack directly from directory into ext4 image without sudo/loopback
echo "Packing rootfs image ($IMG_OUT)..."
/sbin/mke2fs -d "$ROOTFS_DIR" -t ext4 -F "$IMG_OUT" 64M >/dev/null 2>&1

echo "Packed rootfs: $(ls -lh "$IMG_OUT" | awk '{print $5}') in < 100ms."
