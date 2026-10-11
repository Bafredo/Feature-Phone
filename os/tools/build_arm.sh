#!/bin/sh
set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
ROOT_DIR="$(cd "$SCRIPT_DIR/../.." && pwd)"

echo "=========================================================="
echo " Cross-compiling FeaturePhone Apps & Services for ARMv6..."
echo "=========================================================="

START_TIME=$(date +%s%N)

# Build all three components in parallel
(cd "$ROOT_DIR/os/launcher" && make arm -j4) &
PID_L=$!
(cd "$ROOT_DIR/os/services/telephonyd" && make arm -j4) &
PID_T=$!
(cd "$ROOT_DIR/os/services/wifid" && make arm -j4) &
PID_W=$!

wait $PID_L
wait $PID_T
wait $PID_W

# Build native C keypad controller
"$ROOT_DIR/os/toolchain/bin/arm-linux-gcc" -O2 "$ROOT_DIR/os/tools/keypad_cli.c" -o "$ROOT_DIR/os/qemu/rootfs/usr/bin/keypad"
chmod +x "$ROOT_DIR/os/qemu/rootfs/usr/bin/keypad"

END_TIME=$(date +%s%N)
ELAPSED_MS=$(( (END_TIME - START_TIME) / 1000000 ))
echo "All binaries cross-compiled in ${ELAPSED_MS} ms."

# Auto-repack rootfs
"$SCRIPT_DIR/pack_rootfs.sh"
echo "Ready for QEMU test run."
