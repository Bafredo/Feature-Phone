#!/bin/sh
set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
ROOT_DIR="$(cd "$SCRIPT_DIR/../.." && pwd)"

KERNEL="$ROOT_DIR/os/qemu/kernel/kernel-5.4.51.img"
DTB="$ROOT_DIR/os/qemu/kernel/bcm2708-rpi-zero-5.4.51.dtb"
ROOTFS="$ROOT_DIR/os/qemu/rootfs.ext4"

if [ ! -f "$ROOTFS" ]; then
    echo "Rootfs missing. Packing first..."
    "$SCRIPT_DIR/pack_rootfs.sh"
fi

APPEND_CMD="earlyprintk earlycon=pl011,0x20201000 console=ttyAMA0,115200 root=/dev/mmcblk0 rw rootwait initcall_blacklist=bcm2835_pm_driver_init"

case "$1" in
    --gui|-g)
        echo "=========================================================="
        echo " Booting FeaturePhone OS in QEMU (Graphical Window)..."
        echo " Controls: Press Ctrl+Alt+G to grab/ungrab mouse/keyboard"
        echo "=========================================================="
        exec qemu-system-arm \
            -M raspi0 \
            -kernel "$KERNEL" \
            -dtb "$DTB" \
            -drive file="$ROOTFS",format=raw,if=sd \
            -append "$APPEND_CMD" \
            -usb -device usb-kbd \
            -serial stdio
        ;;
    --screenshot|-s)
        OUT="${2:-/tmp/qemu_featurephone.ppm}"
        echo "Capturing QEMU boot screenshot to $OUT..."
        python3 -c "
import socket, time, subprocess, os
sock_path = '/tmp/qemu_shot_$$.sock'
if os.path.exists(sock_path): os.remove(sock_path)
cmd = [
    'qemu-system-arm', '-M', 'raspi0',
    '-kernel', '$KERNEL', '-dtb', '$DTB',
    '-drive', 'file=$ROOTFS,format=raw,if=sd',
    '-append', '$APPEND_CMD',
    '-serial', 'null', '-display', 'none',
    '-monitor', f'unix:{sock_path},server,nowait'
]
proc = subprocess.Popen(cmd)
time.sleep(5)
s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
s.connect(sock_path)
time.sleep(0.5)
s.sendall(b'screendump $OUT\n')
time.sleep(1)
s.sendall(b'quit\n')
s.close()
proc.wait(timeout=3)
if os.path.exists('$OUT'):
    print('Screenshot saved successfully!')
"
        ;;
    *)
        echo "=========================================================="
        echo " Booting FeaturePhone OS in QEMU (Serial Console)..."
        echo " To exit QEMU: Press Ctrl+A, then X"
        echo " For graphical window: $0 --gui"
        echo "=========================================================="
        exec qemu-system-arm \
            -M raspi0 \
            -kernel "$KERNEL" \
            -dtb "$DTB" \
            -drive file="$ROOTFS",format=raw,if=sd \
            -append "$APPEND_CMD" \
            -serial stdio \
            -display none
        ;;
esac
