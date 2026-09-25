#!/bin/sh
set -eu
mac=${1:-}
seconds=${2:-60}
case "$mac" in
	??:??:??:??:??:??) ;;
	*) echo 'usage: bluetooth-audio-test.sh XX:XX:XX:XX:XX:XX' >&2; exit 2 ;;
esac
case "$seconds" in *[!0-9]*|'') echo 'seconds must be an integer' >&2; exit 2 ;; esac
[ "$seconds" -ge 60 ]

[ -r /run/bluealsa.pid ]
kill -0 "$(cat /run/bluealsa.pid)"
bluetoothctl info "$mac" | grep -q 'Connected: yes'
pcms=$(bluealsa-cli list-pcms)
echo "$pcms" | grep -qi "dev_$(echo "$mac" | tr ':' '_')/a2dpsrc/sink"

speaker_pid=
stop_speaker() {
	[ -z "$speaker_pid" ] || kill -INT "$speaker_pid" 2>/dev/null || true
	[ -z "$speaker_pid" ] || wait "$speaker_pid" 2>/dev/null || true
}
trap stop_speaker EXIT
trap 'exit 130' INT TERM HUP

speaker-test -D "bluealsa:DEV=$mac,PROFILE=a2dp" \
	-c 2 -r 48000 -t sine -f 440 -l 0 >/run/bluetooth-audio.log 2>&1 &
speaker_pid=$!
sleep 2
if ! kill -0 "$speaker_pid" 2>/dev/null; then
	set +e
	wait "$speaker_pid"
	status=$?
	set -e
	speaker_pid=
	cat /run/bluetooth-audio.log
	echo "speaker-test exited early: $status" >&2
	exit 1
fi
sleep $((seconds - 2))
if ! kill -0 "$speaker_pid" 2>/dev/null; then
	set +e
	wait "$speaker_pid"
	status=$?
	set -e
	speaker_pid=
	cat /run/bluetooth-audio.log
	echo "speaker-test did not run for $seconds seconds: $status" >&2
	exit 1
fi
kill -INT "$speaker_pid" 2>/dev/null || true
set +e
wait "$speaker_pid"
status=$?
set -e
speaker_pid=
case "$status" in 0|130) ;; *) cat /run/bluetooth-audio.log; exit "$status" ;; esac
tail -n 40 /run/bluetooth-audio.log
kill -0 "$(cat /run/bluealsa.pid)"
bluealsa-cli list-pcms | grep -qi "dev_$(echo "$mac" | tr ':' '_')/a2dpsrc/sink"
bluetoothctl info "$mac"
[ "$(cat /proc/sys/kernel/tainted)" = 0 ]
echo "audio_test_seconds=$seconds"
echo 'tainted=0'
