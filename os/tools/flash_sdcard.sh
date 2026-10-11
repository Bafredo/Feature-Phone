#!/bin/bash
# ==============================================================================
# FeaturePhone OS - SD Card Flashing Tool
# ==============================================================================
# Target: Raspberry Pi Zero W / Zero 2 W (ARMv6)
# ==============================================================================
set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "$SCRIPT_DIR/../.." && pwd)"

echo "=================================================================="
echo "         FeaturePhone OS - SD Card Flashing Tool                 "
echo "=================================================================="

# Check for root privileges
if [ "$EUID" -ne 0 ]; then
    echo "Error: This script must be run with sudo privileges to write to raw disks."
    echo "Usage: sudo $0 [TARGET_DEVICE]"
    echo "Example: sudo $0 /dev/mmcblk0"
    exit 1
fi

TARGET_DEV="$1"

# If no target specified, detect candidates
if [ -z "$TARGET_DEV" ]; then
    echo "Detected block storage devices:"
    lsblk -d -o NAME,SIZE,TYPE,MODEL,TRAN
    echo ""
    
    if [ -b "/dev/mmcblk0" ]; then
        DEFAULT_DEV="/dev/mmcblk0"
        echo "Auto-detected SD Card reader: $DEFAULT_DEV"
        read -rp "Flash to $DEFAULT_DEV? (y/N): " CONFIRM
        if [[ "$CONFIRM" =~ ^[Yy]$ ]]; then
            TARGET_DEV="$DEFAULT_DEV"
        fi
    fi
fi

if [ -z "$TARGET_DEV" ]; then
    read -rp "Enter target disk device path (e.g. /dev/mmcblk0 or /dev/sdb): " TARGET_DEV
fi

if [ ! -b "$TARGET_DEV" ]; then
    echo "Error: Device '$TARGET_DEV' does not exist or is not a block device."
    exit 1
fi

# Critical safety checks: Never flash main OS disk
ROOT_DISK=$(lsblk -no PKNAME "$(findmnt -n -o SOURCE /)")
if [ -n "$ROOT_DISK" ] && [ "$TARGET_DEV" == "/dev/$ROOT_DISK" ]; then
    echo "FATAL ERROR: Refusing to flash $TARGET_DEV because it hosts the current root filesystem (/)."
    exit 1
fi

if [[ "$TARGET_DEV" == *"/dev/sda"* ]]; then
    echo "WARNING: /dev/sda is typically your main computer drive!"
    read -rp "Are you ABSOLUTELY sure you want to write to $TARGET_DEV? (type 'YES' to proceed): " FORCE_CONFIRM
    if [ "$FORCE_CONFIRM" != "YES" ]; then
        echo "Aborted."
        exit 1
    fi
fi

# Determine partition naming convention
if [[ "$TARGET_DEV" =~ [0-9]$ ]]; then
    P1="${TARGET_DEV}p1"
    P2="${TARGET_DEV}p2"
else
    P1="${TARGET_DEV}1"
    P2="${TARGET_DEV}2"
fi

echo ""
echo "Target Device : $TARGET_DEV"
echo "  Partition 1 : $P1 (FAT32 Boot)"
echo "  Partition 2 : $P2 (ext4 Rootfs)"
echo ""
read -rp "All existing data on $TARGET_DEV will be overwritten. Proceed? (y/N): " PROCEED
if [[ ! "$PROCEED" =~ ^[Yy]$ ]]; then
    echo "Aborted."
    exit 1
fi

# 1. Unmount any mounted partitions
echo "[1/5] Unmounting partitions on $TARGET_DEV..."
umount "${TARGET_DEV}"* 2>/dev/null || true

# 2. Partition disk if needed (64MB FAT32 boot + remainder Linux)
if [ ! -b "$P1" ] || [ ! -b "$P2" ]; then
    echo "[2/5] Creating MBR partition table on $TARGET_DEV..."
    cat <<EOF | sfdisk --force "$TARGET_DEV" >/dev/null
label: dos
unit: sectors

1: start=2048, size=131072, type=c, bootable
2: start=133120, type=83
EOF
    partprobe "$TARGET_DEV" 2>/dev/null || true
    sleep 1
    mkfs.vfat -F 32 -n "boot" "$P1" >/dev/null
fi

# Ensure latest rootfs is packed
if [ ! -f "$ROOT_DIR/os/qemu/rootfs.ext4" ]; then
    echo "Packing latest rootfs image..."
    "$SCRIPT_DIR/pack_rootfs.sh"
fi

# 3. Flash rootfs to Partition 2
echo "[3/5] Writing FeaturePhone OS root filesystem to $P2..."
dd if="$ROOT_DIR/os/qemu/rootfs.ext4" of="$P2" bs=4M status=progress conv=fsync
echo "Expanding rootfs to utilize full partition..."
e2fsck -fy "$P2" >/dev/null 2>&1 || true
resize2fs "$P2" >/dev/null 2>&1 || true

# 4. Mount Partition 1 and install boot files
echo "[4/5] Installing Raspberry Pi Zero W boot files to $P1..."
BOOT_MNT=$(mktemp -d /tmp/fp_boot_XXXXXX)
mount "$P1" "$BOOT_MNT"

# Copy hardware boot files
cp -r "$ROOT_DIR/os/hardware/boot/"* "$BOOT_MNT/"

# Download official Raspberry Pi firmware if not already present on boot partition
FIRMWARE_BASE="https://raw.githubusercontent.com/raspberrypi/firmware/master/boot"
for fw in bootcode.bin start.elf fixup.dat; do
    if [ ! -f "$BOOT_MNT/$fw" ]; then
        echo "  Downloading $fw..."
        curl -sL "$FIRMWARE_BASE/$fw" -o "$BOOT_MNT/$fw"
    fi
done

sync
umount "$BOOT_MNT"
rmdir "$BOOT_MNT"

echo "[5/5] Flushing I/O buffers..."
sync

echo ""
echo "=================================================================="
echo " SUCCESS! FeaturePhone OS has been written to the memory card."
echo "=================================================================="
echo "You can now safely eject the card, insert it into your Raspberry"
echo "Pi Zero W, and power on. The FeaturePhone OS launcher will boot"
echo "directly into the Pure Black UI in under 2 seconds."
echo "=================================================================="
