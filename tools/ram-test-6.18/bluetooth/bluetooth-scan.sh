#!/bin/sh
set -eu
seconds=${1:-20}
rounds=${2:-3}
case "$seconds:$rounds" in
	*[!0-9:]*|:*|*:) echo 'usage: bluetooth-scan.sh [seconds] [rounds]' >&2; exit 2 ;;
esac
[ "$seconds" -ge 5 ] && [ "$rounds" -ge 1 ]

[ -S /run/dbus/system_bus_socket ]
[ -d /sys/class/bluetooth/hci0 ]
scan_pid=
stop_scan() {
	[ -z "$scan_pid" ] || kill "$scan_pid" 2>/dev/null || true
	bluetoothctl scan off >/dev/null 2>&1 || true
}
trap stop_scan EXIT INT TERM
round=1
while [ "$round" -le "$rounds" ]; do
	echo "=== SCAN ROUND $round/$rounds ==="
	round_log=/run/bluetooth-scan-round-$round.log
	: > "$round_log"
	bluetoothctl --timeout "$seconds" scan on >"$round_log" 2>&1 &
	scan_pid=$!
	mac=
	rssi=
	elapsed=0
	while kill -0 "$scan_pid" 2>/dev/null && [ "$elapsed" -lt "$seconds" ]; do
		devices=$(bluetoothctl devices 2>/dev/null || true)
		candidate=$(echo "$devices" | awk '/Beats Fit Pro/ { print $2; exit }')
		if [ -n "$candidate" ]; then
			info=$(bluetoothctl info "$candidate" 2>/dev/null || true)
			live_rssi=$(echo "$info" | sed -n 's/^[[:space:]]*RSSI:[[:space:]]*//p' | head -n 1)
			if [ -n "$live_rssi" ]; then
				mac=$candidate
				rssi=$live_rssi
				echo "DISCOVERY_RSSI round=$round mac=$mac rssi=$rssi"
			fi
		fi
		sleep 1
		elapsed=$((elapsed + 1))
	done
	wait "$scan_pid" || true
	scan_pid=
	cat "$round_log"
	[ -n "$mac" ] && [ -n "$rssi" ] || {
		echo "No live Beats Fit Pro RSSI during discovery round $round" >&2
		exit 1
	}
	info=$(bluetoothctl info "$mac")
	echo "$info"
	echo "$info" | grep -q 'Name: Beats Fit Pro'
	echo "$info" | grep -q 'Class:'
	echo "SCAN_PASS round=$round mac=$mac rssi=$rssi"
	round=$((round + 1))
done
trap - EXIT INT TERM
