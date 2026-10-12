#!/bin/sh
set -eu
SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT_DIR=$(CDPATH= cd -- "$SCRIPT_DIR/../.." && pwd)
CROSS_PREFIX=${FEATUREPHONE_CROSS_PREFIX:-$ROOT_DIR/os/toolchain/bin/arm-linux-}
for component in launcher services/telephonyd services/wifid services/alarmd services/supervisor; do
    make -C "$ROOT_DIR/os/$component" arm -j2 ARM_CXX="${CROSS_PREFIX}g++"
 done
"${CROSS_PREFIX}gcc" -O2 -Wall -Wextra "$SCRIPT_DIR/keypad_cli.c" -o "$ROOT_DIR/os/qemu/rootfs/usr/bin/keypad"
"${CROSS_PREFIX}g++" -std=c++17 -O2 -DTARGET_EMBEDDED "$SCRIPT_DIR/phone_status.cpp" -o "$ROOT_DIR/os/qemu/rootfs/usr/bin/phone-status"
# An alternate toolchain needs matching runtime libraries in the QEMU root.
if [ -n "${FEATUREPHONE_CROSS_PREFIX:-}" ]; then
    for library in libstdc++.so.6 libgcc_s.so.1; do
        source=$("${CROSS_PREFIX}g++" -print-file-name="$library")
        [ -f "$source" ] || { echo "Missing runtime: $library" >&2; exit 1; }
        case "$library" in libstdc++*) destination="$ROOT_DIR/os/qemu/rootfs/usr/lib/$library" ;; *) destination="$ROOT_DIR/os/qemu/rootfs/lib/$library" ;; esac
        cp -L "$source" "$destination"
        "${CROSS_PREFIX}strip" --strip-debug "$destination"
    done
    sysroot=$("${CROSS_PREFIX}gcc" -print-sysroot)
    cp -L "$sysroot/lib/libc.so" "$ROOT_DIR/os/qemu/rootfs/lib/ld-musl-armhf.so.1"
fi
"$SCRIPT_DIR/pack_rootfs.sh"
