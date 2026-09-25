#!/bin/sh
set -u
SELF=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
. "$SELF/cellular-common.sh"
failed=0

if [ -s "$CELLULAR_RUN/pppd.pid" ]; then
	pid=$(cat "$CELLULAR_RUN/pppd.pid")
	if kill -0 "$pid" 2>/dev/null; then
		kill "$pid" 2>/dev/null || true
		i=0
		while kill -0 "$pid" 2>/dev/null && [ "$i" -lt 10 ]; do
			i=$((i + 1))
			sleep 1
		done
		if kill -0 "$pid" 2>/dev/null; then
			echo 'ERROR: pppd did not stop after SIGTERM' >&2
			failed=1
		fi
	fi
fi
rm -f "$CELLULAR_RUN/pppd.pid"

# Restore PDP context 3 before powering the modem down.  The saved command is
# modem-generated, volatile, mode 0600 and revalidated by cellular-at.
if [ -s "$CELLULAR_RUN/cgdcont3.restore" ]; then
	at_port=$(cellular_at_port 2>/dev/null || true)
	if [ -n "$at_port" ]; then
		cellular-at "$at_port" ATE0 8 >/dev/null || failed=1
		if ! cellular-at "$at_port" - 15 < "$CELLULAR_RUN/cgdcont3.restore"; then
			echo 'ERROR: could not restore PDP context 3' >&2
			failed=1
		fi
	else
		echo 'ERROR: no AT port available to restore PDP context 3' >&2
		failed=1
	fi
fi

# Prefer the graceful Telit shutdown command.  USB may disappear before the
# final OK, so the decisive observation is active-low PWRMON.
if cellular-status on; then
	at_port=$(cellular_at_port 2>/dev/null || true)
	if [ -n "$at_port" ]; then cellular-at "$at_port" 'AT#SHDN' 8 || true; fi
	cellular_wait_status off 20 || true
fi
if ! "$SELF/cellular-power.sh" normal-off; then
	echo 'ERROR: normal modem shutdown failed; rail intentionally left on' >&2
	echo 'Use cellular-power.sh emergency-off only after recording diagnostics.' >&2
	failed=1
fi

if [ -e "$CELLULAR_RUN/resolv.before" ]; then
	cp "$CELLULAR_RUN/resolv.before" /etc/resolv.conf
elif [ -e "$CELLULAR_RUN/resolv.absent" ]; then
	rm -f /etc/resolv.conf
fi
rm -f "$CELLULAR_RUN/apn" "$CELLULAR_RUN/at-port" "$CELLULAR_RUN/data-port" \
	"$CELLULAR_RUN/cgdcont3.restore" \
	"$CELLULAR_RUN/resolv.before" "$CELLULAR_RUN/resolv.absent" \
	"$CELLULAR_RUN/http-example.html"

ppp_processes=$(ps | grep -c '[p]ppd')
ppp_interfaces=$(ifconfig -a 2>/dev/null | grep -c '^ppp[0-9]')
telit_ports=$(cellular_list_ports | wc -l)
telit_netdevs=$(cellular_list_netdevs | wc -l)
powered=1
cellular-status off && powered=0
echo "ppp_processes=$ppp_processes"
echo "ppp_interfaces=$ppp_interfaces"
echo "telit_ports=$telit_ports"
echo "telit_netdevs=$telit_netdevs"
echo "modem_powered=$powered"
echo "tainted=$(cat /proc/sys/kernel/tainted)"
[ "$ppp_processes" -eq 0 ] || failed=1
[ "$ppp_interfaces" -eq 0 ] || failed=1
[ "$telit_ports" -eq 0 ] || failed=1
[ "$telit_netdevs" -eq 0 ] || failed=1
[ "$powered" -eq 0 ] || failed=1
[ "$(cat /proc/sys/kernel/tainted)" -eq 0 ] || failed=1
exit "$failed"
