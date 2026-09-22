#!/bin/sh
# Explicit RAM-only L/R test. boardctl must already own the verified GPIOs.
set -eu
channel=${1:-}
volume=${2:-12}
output=${3:-internal}
case "$channel" in
    left) relay=speaker_l ;;
    right) relay=speaker_r ;;
    *) echo 'usage: speaker-scale-test.sh left|right [12|15|16|18|21] [internal|external]'; exit 2;;
esac
case "$volume" in 12|15|16|18|21) ;; *) echo 'Use volume 12, 15, 16, 18 or 21'; exit 2;; esac
case "$output" in internal|external) ;; *) echo 'Use output internal or external'; exit 2;; esac
test -p /run/board.fifo
pidof boardctl >/dev/null
command -v pcm-scale >/dev/null
safe_audio() {
    echo 'amp_unmute 0' > /run/board.fifo
    echo 'amp_fault 1' > /run/board.fifo
    echo 'amp_power 0' > /run/board.fifo
    echo 'speaker_l 0' > /run/board.fifo
    echo 'speaker_r 0' > /run/board.fifo
    tinymix set 'Speaker Volume' 0 0
    tinymix set 'Speaker Switch' 0 0
    tinymix set 'Left SPK Mixer Left DAC Switch' 0
    tinymix set 'Right SPK Mixer Right DAC Switch' 0
}
trap safe_audio EXIT
trap 'exit 130' INT TERM HUP
safe_audio
# Relay level 0 selects the internal speaker on both channels.
echo 'speaker_l 0' > /run/board.fifo
echo 'speaker_r 0' > /run/board.fifo
if [ "$output" = external ]; then
    echo "$relay 1" > /run/board.fifo
fi
tinymix set 'Speaker Switch' 1 1
tinymix set 'Left SPK Mixer Left DAC Switch' 1
tinymix set 'Right SPK Mixer Right DAC Switch' 1
tinymix set 'Speaker Volume' "$volume" "$volume"
echo 'amp_power 1' > /run/board.fifo
sleep 2
echo 'amp_fault 0' > /run/board.fifo
sleep 1
echo 'amp_unmute 1' > /run/board.fifo
pcm-scale "$channel"
