#!/bin/sh
set -eu
mac=${1:-}
case "$mac" in
	??:??:??:??:??:??) ;;
	*) echo 'usage: bluetooth-reconnect.sh XX:XX:XX:XX:XX:XX' >&2; exit 2 ;;
esac

bluetoothctl disconnect "$mac"
sleep 3
bluetoothctl info "$mac" | grep -q 'Connected: no'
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
echo "$pcms"
echo "$info" | grep -q 'Connected: yes'
echo "$pcms" | grep -qi "dev_$(echo "$mac" | tr ':' '_')/a2dpsrc/sink"
