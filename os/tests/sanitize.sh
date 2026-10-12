#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
WORK=$(mktemp -d /tmp/featurephone-sanitize.XXXXXX)
# Keep failure artifacts available for inspection; no cleanup of unrelated files.
g++ -std=c++17 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -pthread \
    -I"$ROOT/os/launcher/include" -I"$ROOT/os/services/telephonyd/include" \
    -I"$ROOT/os/services/wifid/include" \
    "$ROOT/os/tests/core_test.cpp" "$ROOT/os/services/telephonyd/src/at_channel.cpp" \
    "$ROOT/os/services/telephonyd/src/stk_engine.cpp" \
    "$ROOT/os/services/wifid/src/wifi_manager.cpp" \
    "$ROOT/os/launcher/src/interrupt_manager.cpp" "$ROOT/os/launcher/src/telephony_client.cpp" \
    "$ROOT/os/launcher/src/graphics.cpp" "$ROOT/os/launcher/src/font.cpp" \
    "$ROOT/os/launcher/src/t9_engine.cpp" "$ROOT/os/launcher/apps/calculator/calculator_app.cpp" -o "$WORK/core_test"
"$WORK/core_test" "$WORK/data"
printf 'Sanitizer artifacts: %s\n' "$WORK"
