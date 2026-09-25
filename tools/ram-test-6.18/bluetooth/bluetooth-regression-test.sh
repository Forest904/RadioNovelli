#!/bin/sh
set -eu
frequency=${1:-99600}
case "$frequency" in *[!0-9]*|'') exit 2 ;; esac
[ "$frequency" -ge 87600 ] && [ "$frequency" -le 107900 ]
[ ! -d /sys/class/bluetooth/hci0 ]
[ -z "$(pidof bluetoothd 2>/dev/null || true)" ]
[ -z "$(pidof bluealsa 2>/dev/null || true)" ]
[ "$(cat /proc/sys/kernel/tainted)" = 0 ]

fm_pid=
audio_off() {
	echo 'amp_unmute 0' > /run/board.fifo
	echo 'amp_fault 1' > /run/board.fifo
	echo 'amp_power 0' > /run/board.fifo
	echo 'speaker_l 0' > /run/board.fifo
	echo 'speaker_r 0' > /run/board.fifo
	tinymix set 'Speaker Volume' 0 0 >/dev/null 2>&1 || true
	tinymix set 'Speaker Switch' 0 0 >/dev/null 2>&1 || true
	tinymix set 'Left SPK Mixer INB1 Switch' 0 >/dev/null 2>&1 || true
	tinymix set 'Right SPK Mixer INB2 Switch' 0 >/dev/null 2>&1 || true
}
emergency_cleanup() {
	audio_off
	if [ -n "$fm_pid" ]; then
		kill "$fm_pid" 2>/dev/null || true
		wait "$fm_pid" 2>/dev/null || true
	fi
	echo 'dab_power 0' > /run/board.fifo
	echo 'dab_enable 0' > /run/board.fifo
	echo 'dab_reset_n 1' > /run/board.fifo
}
trap emergency_cleanup EXIT
trap 'exit 130' INT TERM HUP
emergency_cleanup

t4b-fm-smoke "$frequency" 15 >/run/bluetooth-fm-regression.log 2>&1 &
fm_pid=$!
attempt=0
while ! grep -q '^FM_READY ' /run/bluetooth-fm-regression.log 2>/dev/null; do
	kill -0 "$fm_pid" 2>/dev/null || {
		cat /run/bluetooth-fm-regression.log
		exit 1
	}
	[ "$attempt" -lt 15 ] || { echo 'FM readiness timeout' >&2; exit 1; }
	attempt=$((attempt + 1))
	sleep 1
done

tinymix set 'Left SPK Mixer Left DAC Switch' 0 >/dev/null
tinymix set 'Right SPK Mixer Right DAC Switch' 0 >/dev/null
tinymix set 'Left SPK Mixer INB1 Switch' 1 >/dev/null
tinymix set 'Right SPK Mixer INB2 Switch' 1 >/dev/null
tinymix set 'Speaker Switch' 1 1 >/dev/null
tinymix set 'Speaker Volume' 16 16 >/dev/null
echo 'amp_power 1' > /run/board.fifo
sleep 2
echo 'amp_fault 0' > /run/board.fifo
sleep 1
echo 'FM_LISTEN_BEGIN'
echo 'amp_unmute 1' > /run/board.fifo
sleep 8
echo 'FM_LISTEN_END'
audio_off
set +e
wait "$fm_pid"
fm_status=$?
set -e
fm_pid=
cat /run/bluetooth-fm-regression.log
[ "$fm_status" -eq 0 ]
[ "$(cat /proc/sys/kernel/tainted)" = 0 ]
grep -E 'ram-(amp_|speaker_|dab_)' /sys/kernel/debug/gpio
tinymix get 'Speaker Volume'
tinymix get 'Left SPK Mixer INB1 Switch'
tinymix get 'Right SPK Mixer INB2 Switch'
echo "REGRESSION_PASS frequency_khz=$frequency"
