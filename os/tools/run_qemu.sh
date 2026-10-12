#!/bin/sh
set -eu
SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT_DIR=$(CDPATH= cd -- "$SCRIPT_DIR/../.." && pwd)
KERNEL="$ROOT_DIR/os/qemu/kernel/kernel-5.4.51.img"
DTB="$ROOT_DIR/os/qemu/kernel/bcm2708-rpi-zero-5.4.51.dtb"
ROOTFS="$ROOT_DIR/os/qemu/rootfs.ext4"
[ -f "$ROOTFS" ] || "$SCRIPT_DIR/pack_rootfs.sh"
APPEND_CMD='earlycon=pl011,0x20201000 console=ttyAMA0,115200 root=/dev/mmcblk0p1 rootfstype=ext4 ro rootwait initcall_blacklist=bcm2835_pm_driver_init'
case "${1:-}" in
    --screenshot|-s)
        exec python3 "$SCRIPT_DIR/test_qemu.py" --output "${2:-/tmp/qemu_featurephone.ppm}"
        ;;
    --gui|-g)
        exec qemu-system-arm -M raspi0 -kernel "$KERNEL" -dtb "$DTB" -drive "file=$ROOTFS,format=raw,if=sd" -append "$APPEND_CMD" -serial stdio
        ;;
    '')
        exec qemu-system-arm -M raspi0 -kernel "$KERNEL" -dtb "$DTB" -drive "file=$ROOTFS,format=raw,if=sd" -append "$APPEND_CMD" -serial stdio -display none
        ;;
    *) echo 'Usage: run_qemu.sh [--gui | --screenshot PATH]' >&2; exit 2 ;;
esac
