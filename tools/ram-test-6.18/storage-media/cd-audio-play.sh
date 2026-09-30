#!/bin/sh
# Read-only CD-DA playback through the validated internal-speaker path.
set -eu

device=${1:-/dev/sr0}
track=${2:-2}
seconds=${3:-10}
initial=${4:-6}
case "$seconds" in 1|2|3|4|5|6|7|8|9|10|11|12|13|14|15|16|17|18|19|20|45|60|180) ;;
    *) echo 'Use 1..20, 45, 60 or 180 seconds'; exit 2;;
esac
case "$initial" in *[!0-9]*|'') exit 2 ;; esac
[ "$initial" -ge 0 ] && [ "$initial" -le 31 ]
if [ -n "${KNOB_BIN:-}" ]; then command -v "$KNOB_BIN" >/dev/null; fi
[ -e /run/cdda-listener-verified ] || {
    echo 'Refusing playback: PC WAV has not been listened to and approved' >&2
    exit 1
}
[ -e /run/cdda-dry-run.ok ] || {
    echo 'Refusing playback: amplifier-off route test has not passed' >&2
    exit 1
}
test -p /run/board.fifo
pidof boardctl >/dev/null
for tool in cd-audio-pcm tinymix; do command -v "$tool" >/dev/null; done

knob_pid=
safe_audio() {
    if [ -n "$knob_pid" ]; then
        kill "$knob_pid" 2>/dev/null || true
        wait "$knob_pid" 2>/dev/null || true
        knob_pid=
    fi
    echo 'amp_unmute 0' > /run/board.fifo
    echo 'amp_fault 1' > /run/board.fifo
    echo 'amp_power 0' > /run/board.fifo
    echo 'speaker_l 0' > /run/board.fifo
    echo 'speaker_r 0' > /run/board.fifo
    tinymix set 'Speaker Volume' 0 0 >/dev/null 2>&1 || true
    tinymix set 'Speaker Switch' 0 0 >/dev/null 2>&1 || true
    tinymix set 'Left SPK Mixer Left DAC Switch' 0 >/dev/null 2>&1 || true
    tinymix set 'Right SPK Mixer Right DAC Switch' 0 >/dev/null 2>&1 || true
}
trap safe_audio EXIT
trap 'exit 130' INT TERM HUP
safe_audio
cd-audio-pcm "$device" "$track" "$seconds" 2 check

echo 'speaker_l 0' > /run/board.fifo
echo 'speaker_r 0' > /run/board.fifo
tinymix set 'Speaker Switch' 1 1
tinymix set 'Left SPK Mixer Left DAC Switch' 1
tinymix set 'Right SPK Mixer Right DAC Switch' 1
tinymix set 'Speaker Volume' "$initial" "$initial"
echo 'amp_power 1' > /run/board.fifo
sleep 2
echo 'amp_fault 0' > /run/board.fifo
sleep 1
echo 'amp_unmute 1' > /run/board.fifo
echo "CDDA playback device=$device track=$track seconds=$seconds volume=$initial/31 attenuation=-12dB output=internal-stereo knob=${KNOB_BIN:-off}"
if [ -n "${KNOB_BIN:-}" ]; then
    "$KNOB_BIN" "$initial" 31 "$((seconds + 5))" &
    knob_pid=$!
fi
cd-audio-pcm "$device" "$track" "$seconds" 2
