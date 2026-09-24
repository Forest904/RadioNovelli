#!/bin/sh
# Test 1: export a short WAV over the captured serial console, amplifier off.
set -eu
device=${1:-/dev/sr0}
track=${2:-2}
seconds=${3:-2}
token=${4:-}
[ -n "$token" ] || { echo 'capture token required' >&2; exit 2; }
case "$token" in *[!A-Za-z0-9_-]*) echo 'invalid capture token' >&2; exit 2;; esac
case "$seconds" in 1|2|3|4|5) ;; *) echo 'duration must be 1..5 seconds' >&2; exit 2;; esac
output="/tmp/cdda-$token.wav"
rm -f /run/cdda-extract.ok /run/cdda-host-copy.ok /run/cdda-listener-verified \
    /run/cdda-dry-run.ok "$output"
printk_before=$(cat /proc/sys/kernel/printk)
cleanup() {
    printf '%s\n' "$printk_before" > /proc/sys/kernel/printk 2>/dev/null || true
    rm -f "$output"
}
trap cleanup EXIT INT TERM HUP

# Fail closed: no speaker path is energised by extraction.
for command in 'amp_unmute 0' 'amp_fault 1' 'amp_power 0' \
    'speaker_l 0' 'speaker_r 0'; do
    echo "$command" > /run/board.fifo
done
cd-audio-extract "$device" "$track" "$seconds" "$output"
bytes=$(wc -c < "$output" | tr -d ' ')
sha256=$(sha256sum "$output" | awk '{print $1}')
# Keep asynchronous kernel console lines out of the Base64 payload.  Messages
# remain in the ring buffer and the previous console level is always restored.
printf '1 1 1 1\n' > /proc/sys/kernel/printk
echo "CDDA_EXPORT_BEGIN $token bytes=$bytes sha256=$sha256"
base64 "$output"
echo "CDDA_EXPORT_END $token"
printf '%s\n' "$printk_before" > /proc/sys/kernel/printk
touch /run/cdda-extract.ok
