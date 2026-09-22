#!/bin/sh
# RAM-only MAX98089 headphone/jack test. Never enables the external amplifier.
set -eu

mode=${1:-}
volume=${2:-8}
case "$mode" in detect|left|right) ;; *) echo 'usage: headphone-jack-test detect|left|right [8|10|12|15]'; exit 2;; esac
case "$volume" in 8|10|12|15) ;; *) echo 'Use headphone volume 8, 10, 12 or 15'; exit 2;; esac

command -v tinymix >/dev/null
regmap=$(find /sys/kernel/debug/regmap -maxdepth 1 -type d -name '*0010' | head -n 1)
test -n "$regmap"
test -r "$regmap/registers"

set_control() {
    tinymix set "$1" "$2" >/dev/null
}

safe_audio() {
    tinymix set 'Headphone Volume' 0 0 >/dev/null 2>&1 || true
    tinymix set 'Headphone Switch' 0 0 >/dev/null 2>&1 || true
    for control in \
        'Left HP Mixer Left DAC Switch' \
        'Left HP Mixer Right DAC Switch' \
        'Right HP Mixer Left DAC Switch' \
        'Right HP Mixer Right DAC Switch' \
        'Left HP Mixer MIC1 Switch' \
        'Left HP Mixer MIC2 Switch' \
        'Right HP Mixer MIC1 Switch' \
        'Right HP Mixer MIC2 Switch' \
        'Left HP Mixer INA1 Switch' \
        'Left HP Mixer INA2 Switch' \
        'Right HP Mixer INA1 Switch' \
        'Right HP Mixer INA2 Switch' \
        'Left HP Mixer INB1 Switch' \
        'Left HP Mixer INB2 Switch' \
        'Right HP Mixer INB1 Switch' \
        'Right HP Mixer INB2 Switch'
    do
        set_control "$control" 0 2>/dev/null || true
    done
    tinymix set 'Jack Detection Switch' 0 >/dev/null 2>&1 || true
}
trap safe_audio EXIT
trap 'exit 130' INT TERM HUP

jack_raw() {
    awk '$1 == "02:" { print $2; exit }' "$regmap/registers"
}

jack_state() {
    raw=$(jack_raw)
    test -n "$raw"
    value=$((0x$raw))
    state=$(((value >> 6) & 3))
    case "$state" in
        0) label=inserted-grounded ;;
        1) label=inserted-microphone ;;
        2) label=reserved ;;
        3) label=removed ;;
    esac
    printf 'jack_status=0x%s jksns=%s state=%s\n' "$raw" "$state" "$label"
}

safe_audio
# Datasheet requirement: JDWK (register 0x4e bit 0) is already zero before JDETEN.
bias=$(awk '$1 == "4e:" { print $2; exit }' "$regmap/registers")
test $((0x$bias & 1)) -eq 0 || { echo "Unsafe JDWK state: 0x$bias" >&2; exit 1; }
set_control 'Jack Detection Switch' 1
sleep 1

if [ "$mode" = detect ]; then
    echo 'Toggle the headphone plug during this 12-second observation window.'
    i=0
    while [ "$i" -lt 24 ]; do
        jack_state
        sleep 0.5
        i=$((i + 1))
    done
    exit 0
fi

raw=$(jack_raw)
state=$(((0x$raw >> 6) & 3))
case "$state" in
    0|1) ;;
    *) echo "No valid inserted jack: status=0x$raw jksns=$state" >&2; exit 1;;
esac

command -v pcm-scale >/dev/null
if [ "$mode" = left ]; then
    # The populated unit presents the direct right path at the left earpiece.
    route='Right HP Mixer Right DAC Switch'
    pcm_channel=right
else
    # Likewise, the direct left path is heard at the right earpiece.
    route='Left HP Mixer Left DAC Switch'
    pcm_channel=left
fi
set_control "$route" 1
tinymix set 'Headphone Switch' 1 1 >/dev/null
tinymix set 'Headphone Volume' "$volume" "$volume" >/dev/null
printf 'physical_channel=%s pcm_channel=%s route=%s\n' "$mode" "$pcm_channel" "$route"
pcm-scale "$pcm_channel"
