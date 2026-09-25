#!/bin/sh
set -eu
mac=${1:-}
seconds=${2:-120}
case "$mac" in
	??:??:??:??:??:??) ;;
	*) echo 'usage: bluetooth-coexistence-test.sh XX:XX:XX:XX:XX:XX [seconds>=90]' >&2; exit 2 ;;
esac
case "$seconds" in *[!0-9]*|'') exit 2 ;; esac
[ "$seconds" -ge 90 ]
[ -s /run/wpa.conf ]

audio_pid=
cleanup() {
	[ -z "$audio_pid" ] || kill -TERM "$audio_pid" 2>/dev/null || true
	[ -z "$audio_pid" ] || wait "$audio_pid" 2>/dev/null || true
	[ -z "$audio_pid" ] || cat /run/bluetooth-coexistence-audio.log 2>/dev/null || true
}
trap cleanup EXIT
trap 'exit 130' INT TERM HUP

bluetooth-audio-test.sh "$mac" "$seconds" >/run/bluetooth-coexistence-audio.log 2>&1 &
audio_pid=$!
sleep 5
kill -0 "$audio_pid"
wifi-probe.sh connect
kill -0 "$audio_pid"
ping -c 20 -W 3 1.1.1.1
kill -0 "$audio_pid"
wait "$audio_pid"
audio_pid=
cat /run/bluetooth-coexistence-audio.log
bluetoothctl info "$mac" | grep -q 'Connected: yes'
grep -i -E 'wlcore|wl18|mmc|sdio' /proc/interrupts || true
dmesg | tail -n 200
[ "$(cat /proc/sys/kernel/tainted)" = 0 ]
echo "COEXISTENCE_PASS seconds=$seconds"
