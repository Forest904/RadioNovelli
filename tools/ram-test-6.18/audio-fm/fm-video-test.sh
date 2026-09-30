#!/bin/sh
# Supervised internal-speaker FM video, using the qualified T4B sequence.
set -eu
seconds=${1:-180}
frequency=${2:-87900}
initial=${3:-14}
case "$seconds" in 10|45|60|180) ;; *) exit 2 ;; esac
case "$frequency" in *[!0-9]*|'') exit 2 ;; esac
[ "$frequency" -ge 87600 ] && [ "$frequency" -le 107900 ]
case "$initial" in *[!0-9]*|'') exit 2 ;; esac
[ "$initial" -ge 0 ] && [ "$initial" -le 31 ]
if [ -n "${KNOB_BIN:-}" ]; then command -v "$KNOB_BIN" >/dev/null; fi
test -p /run/board.fifo
[ "$(pidof boardctl | wc -w)" -eq 1 ]
[ "$(cat /proc/sys/kernel/tainted)" = 0 ]
! grep -q '/dev/mmcblk' /proc/mounts
fm_pid=
audio_off() {
    echo 'amp_unmute 0' > /run/board.fifo
    echo 'amp_fault 1' > /run/board.fifo
    echo 'amp_power 0' > /run/board.fifo
    echo 'speaker_l 0' > /run/board.fifo
    echo 'speaker_r 0' > /run/board.fifo
    tinymix set 'Speaker Volume' 0 0 >/dev/null 2>&1 || true
    tinymix set 'Speaker Switch' 0 0 >/dev/null 2>&1 || true
    for route in 'Left SPK Mixer INB1 Switch' 'Right SPK Mixer INB2 Switch' \
        'Left SPK Mixer Left DAC Switch' 'Right SPK Mixer Right DAC Switch'; do
        tinymix set "$route" 0 >/dev/null 2>&1 || true
    done
}
cleanup() {
    audio_off
    if [ -n "$fm_pid" ]; then
        kill "$fm_pid" 2>/dev/null || true
        wait "$fm_pid" 2>/dev/null || true
    fi
    echo 'dab_power 0' > /run/board.fifo
    echo 'dab_enable 0' > /run/board.fifo
    echo 'dab_reset_n 1' > /run/board.fifo
}
trap cleanup EXIT
trap 'exit 130' INT TERM HUP
cleanup
t4b-fm-smoke "$frequency" "$((seconds + 20))" >/run/fm-video.log 2>&1 &
fm_pid=$!
attempt=0
while ! grep -q "^FM_READY frequency_khz=$frequency " /run/fm-video.log; do
    kill -0 "$fm_pid" 2>/dev/null || { cat /run/fm-video.log; exit 1; }
    [ "$attempt" -lt 20 ] || { echo 'FM readiness timeout'; exit 1; }
    attempt=$((attempt + 1))
    sleep 1
done
tinymix set 'Left SPK Mixer INB1 Switch' 1
tinymix set 'Right SPK Mixer INB2 Switch' 1
tinymix set 'Speaker Switch' 1 1
tinymix set 'Speaker Volume' "$initial" "$initial"
echo 'amp_power 1' > /run/board.fifo
sleep 2
echo 'amp_fault 0' > /run/board.fifo
sleep 1
echo "FM_VIDEO_BEGIN frequency_khz=$frequency seconds=$seconds volume=$initial knob=${KNOB_BIN:-off}"
echo 'amp_unmute 1' > /run/board.fifo
if [ -n "${KNOB_BIN:-}" ]; then
    "$KNOB_BIN" "$initial" 31 "$seconds"
else
    elapsed=0
    while [ "$elapsed" -lt "$seconds" ]; do
        sleep 1
        kill -0 "$fm_pid" 2>/dev/null || { cat /run/fm-video.log; exit 1; }
        elapsed=$((elapsed + 1))
    done
fi
audio_off
echo 'FM_VIDEO_END'
wait "$fm_pid"
fm_pid=
cat /run/fm-video.log
[ "$(cat /proc/sys/kernel/tainted)" = 0 ]
echo 'FM_VIDEO_PASS'
