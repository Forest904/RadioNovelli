#!/bin/sh
set -eu
mac=${1:-}
case "$mac" in
	??:??:??:??:??:??) ;;
	*) echo 'usage: bluetooth-pair.sh XX:XX:XX:XX:XX:XX' >&2; exit 2 ;;
esac

[ -r /run/bluealsa.pid ]
kill -0 "$(cat /run/bluealsa.pid)"
bluealsa-cli status
bluetoothctl --timeout 45 --agent NoInputNoOutput pair "$mac"
bluetoothctl trust "$mac"
bluetoothctl connect "$mac"

attempt=0
while [ "$attempt" -lt 15 ]; do
	info=$(bluetoothctl info "$mac")
	pcms=$(bluealsa-cli list-pcms)
	echo "$info" | grep -q 'Connected: yes' &&
		echo "$pcms" | grep -qi "dev_$(echo "$mac" | tr ':' '_')/a2dpsrc/sink" && break
	attempt=$((attempt + 1))
	sleep 1
done
echo "$info"
echo '=== BLUEALSA PCMS ==='
echo "$pcms"
echo "$info" | grep -q 'Connected: yes'
echo "$info" | grep -q 'Audio Sink'
echo "$pcms" | grep -qi "dev_$(echo "$mac" | tr ':' '_')/a2dpsrc/sink"
