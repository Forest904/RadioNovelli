#!/bin/sh
# Explicit RAM test only; boardctl must already own the verified GPIO lines.
set -eu
volume=${1:-21}
case "$volume" in 15|18|21) ;; *) echo 'Use volume 15, 18 or 21'; exit 2;; esac
test -p /run/board.fifo
pidof boardctl >/dev/null
command -v pcm-tone >/dev/null
safe_audio() {
    echo 'amp_unmute 0' > /run/board.fifo
    echo 'amp_fault 1' > /run/board.fifo
    echo 'amp_power 0' > /run/board.fifo
    tinymix set 'Speaker Volume' 0 0
}
trap safe_audio EXIT
trap 'exit 130' INT TERM HUP
safe_audio
echo 'speaker_l 0' > /run/board.fifo
echo 'speaker_r 0' > /run/board.fifo
tinymix set 'Speaker Switch' 1 1
tinymix set 'Left SPK Mixer Left DAC Switch' 1
tinymix set 'Right SPK Mixer Right DAC Switch' 1
tinymix set 'Speaker Volume' "$volume" "$volume"
echo 'amp_power 1' > /run/board.fifo
sleep 2
echo 'amp_fault 0' > /run/board.fifo
sleep 1
echo 'amp_unmute 1' > /run/board.fifo
pcm-tone
