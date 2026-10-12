#!/bin/sh
# Run on the phone after hardware bring-up; sampling never dials or sends SMS.
set -u
if [ "${1:-}" = --help ]; then
    echo 'soak.sh [duration_seconds=259200] [interval_seconds=60] [log=/data/qualification.log]'
    exit 0
fi
DURATION=${1:-259200}
INTERVAL=${2:-60}
LOG=${3:-${FEATUREPHONE_DATA_DIR:-/data}/qualification.log}
case "$DURATION:$INTERVAL" in *[!0-9:]*|:*|*:) echo 'Invalid duration or interval' >&2; exit 2 ;; esac
[ "$DURATION" -ge 1 ] && [ "$INTERVAL" -ge 1 ] && [ "$INTERVAL" -le 60 ] || exit 2
umask 077
stop=0
trap 'stop=1' INT TERM
uptime_seconds() { awk '{print int($1)}' /proc/uptime; }
started=$(uptime_seconds)
failures=0
samples=0
while [ "$stop" -eq 0 ]; do
    now=$(uptime_seconds)
    [ $((now-started)) -lt "$DURATION" ] || break
    if [ -f "$LOG" ] && [ "$(wc -c < "$LOG")" -gt 262144 ]; then
        mv "$LOG" "$LOG.1" || exit 1
    fi
    {
        echo "sample=$samples elapsed=$((now-started)) epoch=$(date +%s)"
        cat /proc/loadavg
        awk '/MemAvailable:|MemFree:|Cached:/{print}' /proc/meminfo
        df -k "${FEATUREPHONE_DATA_DIR:-/data}"
        for health in "${FEATUREPHONE_RUNTIME_DIR:-/run}/"*.health; do
            [ ! -f "$health" ] || { echo "$health"; cat "$health"; }
        done
        for service in telephonyd wifid alarmd; do
            if ! phone-status "$service"; then
                echo "FAILED_QUERY=$service"
                failures=$((failures+1))
            fi
        done
    } >> "$LOG" 2>&1 || exit 1
    samples=$((samples+1))
    remaining=$((DURATION-$(uptime_seconds)+started))
    [ "$remaining" -gt 0 ] || break
    delay=$INTERVAL
    [ "$delay" -le "$remaining" ] || delay=$remaining
    sleep "$delay"
done
echo "samples=$samples failed_queries=$failures" >> "$LOG"
[ "$failures" -eq 0 ]
