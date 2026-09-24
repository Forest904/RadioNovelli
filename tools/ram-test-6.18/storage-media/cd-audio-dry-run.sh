#!/bin/sh
# Test 2: exercise CD -> TinyALSA -> MAX98089 route with the amplifier off.
set -eu
device=${1:-/dev/sr0}
track=${2:-2}
seconds=${3:-3}
[ -e /run/cdda-listener-verified ] || {
    echo 'Refusing dry-run: PC WAV has not been listened to and approved' >&2
    exit 1
}
safe_audio() {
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
rm -f /run/cdda-dry-run.ok
safe_audio
tinymix set 'Speaker Switch' 1 1
tinymix set 'Left SPK Mixer Left DAC Switch' 1
tinymix set 'Right SPK Mixer Right DAC Switch' 1
tinymix set 'Speaker Volume' 6 6
echo 'CDDA_DRY_RUN amp_power=0 amp_fault=1 amp_unmute=0 speaker_volume=6'
cd-audio-pcm "$device" "$track" "$seconds" 2
touch /run/cdda-dry-run.ok
echo 'CDDA_DRY_RUN ok=1 amplifier_remained_off=1'

