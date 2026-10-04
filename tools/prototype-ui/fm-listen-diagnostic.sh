#!/bin/sh
# Supervised U10 diagnostic on the persistent system; no storage writes.
set -eu
test -p /run/board.fifo
[ "$(pidof boardctl | wc -w)" -eq 1 ]
[ -z "$(pidof radio4g-ui || true)" ]
[ -z "$(pidof t4b-fm-smoke || true)" ]
[ "$(cat /proc/sys/kernel/tainted)" = 0 ]
grep -Eq 'ram-amp_power.*out lo' /sys/kernel/debug/gpio
grep -Eq 'ram-amp_unmute.*out lo' /sys/kernel/debug/gpio
grep -Eq 'ram-amp_fault.*out hi' /sys/kernel/debug/gpio
child=
off() {
    echo 'amp_unmute 0' > /run/board.fifo
    echo 'amp_fault 1' > /run/board.fifo
    echo 'amp_power 0' > /run/board.fifo
    tinymix set 'Speaker Volume' 0 0
    tinymix set 'Speaker Switch' 0 0
    for route in 'Left SPK Mixer INB1 Switch' 'Right SPK Mixer INB2 Switch' \
        'Left SPK Mixer Left DAC Switch' 'Right SPK Mixer Right DAC Switch'; do
        tinymix set "$route" 0
    done
}
cleanup() {
    set +e
    off
    if [ -n "$child" ]; then kill "$child"; wait "$child"; fi
    echo 'dab_power 0' > /run/board.fifo
    echo 'dab_enable 0' > /run/board.fifo
    echo 'dab_reset_n 1' > /run/board.fifo
}
trap cleanup EXIT
trap 'exit 130' INT TERM HUP
off
echo 'speaker_l 0' > /run/board.fifo
echo 'speaker_r 0' > /run/board.fifo
t4b-fm-smoke 98700 25 > /tmp/u10-tuner.log 2>&1 &
child=$!
i=0
while ! grep -q '^FM_READY frequency_khz=98700 ' /tmp/u10-tuner.log; do
    kill -0 "$child"
    [ "$i" -lt 25 ]
    i=$((i+1)); sleep 1
done
tinymix set 'Left SPK Mixer INB1 Switch' 1
tinymix set 'Right SPK Mixer INB2 Switch' 1
tinymix set 'Speaker Switch' 1 1
tinymix set 'Speaker Volume' 16 16
echo 'amp_power 1' > /run/board.fifo
sleep 2
echo 'amp_fault 0' > /run/board.fifo
sleep 1
echo 'U10_LISTEN_BEGIN 98700 raw=16 seconds=10'
echo 'amp_unmute 1' > /run/board.fifo
sleep 10
off
echo 'U10_LISTEN_END'
wait "$child"
child=
cat /tmp/u10-tuner.log
