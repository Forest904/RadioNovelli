#!/bin/sh
# Read-only preflight AND postflight. Never claims a capsule was enumerated.
set -eu
mode=${1:-inspect}
case "$mode" in inspect|final) ;; *) exit 2;; esac
echo MICROPHONE_CHECK_BEGIN
uname -a
cat /proc/cmdline
cat /proc/asound/cards
cat /proc/asound/pcm
mount
[ "$(cat /proc/sys/kernel/tainted)" = 0 ]
[ "$(pidof boardctl | wc -w)" -eq 1 ]
! pidof tinycap tinyplay aplay radio4g-microphone >/dev/null 2>&1
grep -Eq 'ram-amp_unmute.*out lo' /sys/kernel/debug/gpio
grep -Eq 'ram-amp_fault.*out hi' /sys/kernel/debug/gpio
grep -Eq 'ram-amp_power.*out lo' /sys/kernel/debug/gpio
grep -Eq 'ram-speaker_l.*out lo' /sys/kernel/debug/gpio
grep -Eq 'ram-speaker_r.*out lo' /sys/kernel/debug/gpio
grep -Eq 'ram-dab_power.*out lo' /sys/kernel/debug/gpio
grep -Eq 'ram-dab_enable.*out lo' /sys/kernel/debug/gpio
grep -Eq 'ram-dab_reset_n.*out hi' /sys/kernel/debug/gpio
for control in 'MIC Bias Switch' 'Left ADC Mixer MIC1 Switch' 'Right ADC Mixer MIC1 Switch' \
    'Left ADC Mixer MIC2 Switch' 'Right ADC Mixer MIC2 Switch'; do
    printf '%s: ' "$control"
    value=$(tinymix get "$control")
    printf '%s\n' "$value"
    [ "$mode" != final ] || [ "$value" = Off ]
done
tinymix get 'Speaker Volume'
tinymix get 'Speaker Switch'
if [ "$mode" = final ]; then
    tinymix get 'Speaker Volume' | grep -q '^0, 0 '
    tinymix get 'Speaker Switch' | grep -q '^Off, Off$'
fi
echo "MICROPHONE_CHECK_PASS mode=$mode capsule_identity=unverified"
