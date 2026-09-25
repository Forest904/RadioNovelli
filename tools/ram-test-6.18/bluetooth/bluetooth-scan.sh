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
round=1
while [ "$round" -le "$rounds" ]; do
	echo "=== SCAN ROUND $round/$rounds ==="
	bluetoothctl --timeout "$seconds" scan on
	devices=$(bluetoothctl devices)
	echo "$devices"
	mac=$(echo "$devices" | awk '/Beats Fit Pro/ { print $2; exit }')
	[ -n "$mac" ]
	info=$(bluetoothctl info "$mac")
	echo "$info"
	echo "$info" | grep -q 'Name: Beats Fit Pro'
	echo "$info" | grep -q 'Class:'
	echo "$info" | grep -q 'UUID:'
	echo "$info" | grep -q 'RSSI:'
	echo "SCAN_PASS round=$round mac=$mac"
	round=$((round + 1))
done
