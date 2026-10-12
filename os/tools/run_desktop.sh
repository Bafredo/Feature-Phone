#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
make -C "$ROOT" native
export FEATUREPHONE_RUNTIME_DIR=$(mktemp -d /tmp/featurephone-desktop.XXXXXX)
# Desktop state is persistent and distinct from embedded /data.
export FEATUREPHONE_DATA_DIR=${FEATUREPHONE_DATA_DIR:-${XDG_DATA_HOME:-$HOME/.local/share}/featurephone}
mkdir -p "$FEATUREPHONE_DATA_DIR"
chmod 700 "$FEATUREPHONE_DATA_DIR"
children=""
cleanup() {
    for child in $children; do kill "$child" 2>/dev/null || true; done
    for child in $children; do wait "$child" 2>/dev/null || true; done
    echo "Simulation logs: $FEATUREPHONE_RUNTIME_DIR"
}
trap cleanup EXIT
trap 'exit 130' INT TERM
for service in telephonyd wifid; do
    "$ROOT/os/services/$service/bin/$service" --mock >"$FEATUREPHONE_RUNTIME_DIR/$service.log" 2>&1 &
    children="$children $!"
done
"$ROOT/os/services/alarmd/bin/alarmd" >"$FEATUREPHONE_RUNTIME_DIR/alarmd.log" 2>&1 &
children="$children $!"
echo "Explicit simulation; saved data: $FEATUREPHONE_DATA_DIR"
"$ROOT/os/launcher/bin/launcher_sim" "$@"
