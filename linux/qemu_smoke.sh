#!/bin/sh
set -eu

if [ "$#" -lt 2 ]; then
    echo "Usage: $0 ISO LOG [QEMU_OPTIONS]" >&2
    exit 2
fi
ISO=$1
LOG=$2
shift 2
rm -f "$LOG" "$LOG.qemu"
qemu-system-x86_64 "$@" -cdrom "$ISO" -boot d -display none \
    -serial "file:$LOG" -no-reboot -no-shutdown 2>"$LOG.qemu" &
pid=$!
cleanup() {
    kill "$pid" 2>/dev/null || true
    wait "$pid" 2>/dev/null || true
}
trap cleanup EXIT INT TERM
attempt=0
attempt_limit=${QEMU_SMOKE_ATTEMPTS:-45}
while [ "$attempt" -lt "$attempt_limit" ]; do
    if [ -f "$LOG" ] && grep -q 'INFINITOS_REAL_TEST_END' "$LOG"; then
        if grep -q 'INFINITOS_REAL_TEST_OK' "$LOG"; then
            exit 0
        fi
        cat "$LOG" "$LOG.qemu" || true
        exit 1
    fi
    if ! kill -0 "$pid" 2>/dev/null; then
        wait "$pid" || true
        cat "$LOG" "$LOG.qemu" || true
        exit 1
    fi
    sleep 2
    attempt=$((attempt + 1))
done
echo "QEMU self-test timed out" >&2
cat "$LOG" "$LOG.qemu" || true
exit 1
