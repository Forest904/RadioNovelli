#!/bin/sh
# RAM-only MIC2/J19 record and headphone playback test.
set -eu

mode=${1:-}
case "$mode" in record|play) ;; *) echo 'usage: microphone-test record|play'; exit 2;; esac
sample=/tmp/microphone.wav

set_control() {
    tinymix set "$1" "$2" >/dev/null
}

safe_audio() {
    tinymix set 'Headphone Volume' 0 0 >/dev/null 2>&1 || true
    tinymix set 'Headphone Switch' 0 0 >/dev/null 2>&1 || true
    for control in \
        'Left HP Mixer Left DAC Switch' \
        'Right HP Mixer Right DAC Switch' \
        'Left ADC Mixer MIC2 Switch' \
        'Right ADC Mixer MIC2 Switch'
    do
        set_control "$control" 0 2>/dev/null || true
    done
    set_control 'MIC Bias Switch' 0 2>/dev/null || true
}
trap safe_audio EXIT
trap 'exit 130' INT TERM HUP

command -v tinymix >/dev/null
safe_audio

if [ "$mode" = record ]; then
    command -v tinycap >/dev/null
    rm -f /tmp/microphone-preroll.wav "$sample"
    set_control 'MIC Bias Switch' 1
    set_control 'MIC2 Boost Volume' 0
    set_control 'MIC2 Volume' 20
    set_control 'ADCL Volume' 0
    set_control 'ADCR Volume' 0
    set_control 'ADCL Boost Volume' 0
    set_control 'ADCR Boost Volume' 0
    set_control 'Left ADC Mixer MIC2 Switch' 1
    set_control 'Right ADC Mixer MIC2 Switch' 1
    # Discard the route/preamplifier startup transient before the real sample.
    tinycap /tmp/microphone-preroll.wav -D 0 -d 0 -c 2 -r 48000 -b 16 -p 1024 -n 4 -t 1 >/dev/null
    rm -f /tmp/microphone-preroll.wav
    echo 'recording=/tmp/microphone.wav seconds=8 source=MIC2 gain_pga_db=9 gain_preamp_db=0'
    tinycap "$sample" -D 0 -d 0 -c 2 -r 48000 -b 16 -p 1024 -n 4 -t 8
    test -s "$sample"
    safe_audio
    ls -l "$sample"
    exit 0
fi

command -v tinyplay >/dev/null
test -s "$sample" || { echo 'Record /tmp/microphone.wav first' >&2; exit 1; }
set_control 'Left HP Mixer Left DAC Switch' 1
set_control 'Right HP Mixer Right DAC Switch' 1
tinymix set 'Headphone Switch' 1 1 >/dev/null
tinymix set 'Headphone Volume' 15 15 >/dev/null
echo 'playing=/tmp/microphone.wav headphone_volume=15'
tinyplay "$sample" -D 0 -d 0
