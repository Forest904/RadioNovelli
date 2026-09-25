#!/bin/sh
set -eu
SELF=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
. "$SELF/cellular-common.sh"

require_apn() {
	file="$CELLULAR_RUN/apn"
	[ -s "$file" ] || {
		echo 'create /run/cellular/apn with the operator APN and mode 0600' >&2
		return 1
	}
	mode=$(stat -c '%a' "$file")
	[ "$mode" = 600 ] || { echo "$file must have mode 0600 (is $mode)" >&2; return 1; }
	apn=$(sed -n '1p' "$file")
	case "$apn" in
		''|*[!A-Za-z0-9.-]*) echo 'APN contains unsupported characters' >&2; return 1 ;;
	esac
	[ "${#apn}" -le 100 ] || { echo 'APN is longer than 100 characters' >&2; return 1; }
	printf '%s\n' "$apn"
}

non_ppp_default_route() {
	route -n | awk '$1 == "0.0.0.0" && $8 != "ppp0" { found=1 } END { exit !found }'
}

link_up() {
	[ ! -s "$CELLULAR_RUN/pppd.pid" ] || {
		pid=$(cat "$CELLULAR_RUN/pppd.pid")
		kill -0 "$pid" 2>/dev/null && { echo "pppd already running as $pid" >&2; return 1; }
		rm -f "$CELLULAR_RUN/pppd.pid"
	}
	if ifconfig ppp0 >/dev/null 2>&1; then
		echo 'ppp0 already exists without the tracked pppd; run cellular-cleanup.sh first' >&2
		return 1
	fi
	cellular-status on || { echo 'modem is not powered' >&2; return 1; }
	if non_ppp_default_route; then
		echo 'another default route is active; clean up Wi-Fi before the isolated LTE test' >&2
		return 1
	fi
	apn=$(require_apn)
	at_port=$(cellular_at_port) || { echo 'no Telit AT port' >&2; return 1; }
	data_port=$(cellular_data_port) || {
		echo 'no fourth Telit data port; set /run/cellular/data-port only after identifying it' >&2
		return 1
	}
	[ "$at_port" != "$data_port" ] || { echo 'AT and data ports must differ' >&2; return 1; }

	# APN is later embedded in an AT command.  Make command echo suppression a
	# hard prerequisite so it cannot reappear in the serial evidence.
	cellular-at "$at_port" ATE0 8 >/dev/null
	sim=$(cellular-at "$at_port" 'AT+CPIN?' 8)
	printf '%s\n' "$sim"
	printf '%s\n' "$sim" | grep -q '+CPIN: READY' || {
		echo 'SIM is not ready; run cellular-pin.sh if it requests SIM PIN' >&2
		return 1
	}
	registration=$("$SELF/cellular-probe.sh" wait-register)
	printf '%s\n' "$registration"
	if printf '%s\n' "$registration" | grep -q '^CELLULAR_REGISTRATION=roaming$' && \
	   [ "${CELLULAR_ALLOW_ROAMING:-0}" != 1 ]; then
		echo 'registered while roaming; retry with CELLULAR_ALLOW_ROAMING=1 only if data roaming is authorized' >&2
		return 1
	fi

	# Android used PDP context 3 and ATD*99***3#.  The APN is restricted to a
	# safe grammar before being inserted into this single AT command.  The
	# modem may retain PDP context definitions; the previous value is captured
	# first in the serial evidence.
	old_contexts=$(cellular-at "$at_port" 'AT+CGDCONT?' 10)
	printf '%s\n' "$old_contexts"
	restore_context=$(printf '%s\n' "$old_contexts" | tr -d '\r' | sed -n \
		's/^+CGDCONT: *3,/AT+CGDCONT=3,/p' | tail -n 1)
	[ -n "$restore_context" ] || restore_context='AT+CGDCONT=3'
	umask 077
	printf '%s\n' "$restore_context" > "$CELLULAR_RUN/cgdcont3.restore"
	printf 'AT+CGDCONT=3,"IP","%s"\n' "$apn" | cellular-at "$at_port" - 15
	attach=$(cellular-at "$at_port" 'AT+CGATT?' 10)
	printf '%s\n' "$attach"
	if ! printf '%s\n' "$attach" | grep -q '+CGATT: 1'; then
		cellular-at "$at_port" 'AT+CGATT=1' 60
	fi

	if [ -e /etc/resolv.conf ]; then
		cp /etc/resolv.conf "$CELLULAR_RUN/resolv.before"
	else
		: > "$CELLULAR_RUN/resolv.absent"
	fi
	rm -f /etc/ppp/resolv.conf "$CELLULAR_RUN/pppd.log"
	/usr/sbin/pppd "$data_port" 115200 \
		nodetach noauth noipdefault ipcp-accept-local ipcp-accept-remote \
		defaultroute usepeerdns mtu 1280 mru 1280 \
		lcp-echo-interval 30 lcp-echo-failure 4 maxfail 1 \
		connect /usr/bin/cellular-chat.sh \
		logfile "$CELLULAR_RUN/pppd.log" &
	pid=$!
	echo "$pid" > "$CELLULAR_RUN/pppd.pid"

	i=0
	while [ "$i" -lt 45 ]; do
		if ! kill -0 "$pid" 2>/dev/null; then
			echo 'pppd exited before ppp0 became ready' >&2
			cat "$CELLULAR_RUN/pppd.log" >&2 || true
			return 1
		fi
		if ifconfig ppp0 >/dev/null 2>&1 && route -n | grep -q '^0\.0\.0\.0 .*ppp0$'; then
			break
		fi
		i=$((i + 1))
		sleep 1
	done
	if ! ifconfig ppp0 >/dev/null 2>&1 || \
	   ! route -n | grep -q '^0\.0\.0\.0 .*ppp0$'; then
		echo 'ppp0 with its default route did not become ready within 45 seconds' >&2
		cat "$CELLULAR_RUN/pppd.log" >&2 || true
		return 1
	fi
	if [ -s /etc/ppp/resolv.conf ]; then cp /etc/ppp/resolv.conf /etc/resolv.conf; fi
	echo "CELLULAR_AT_PORT=$at_port"
	echo "CELLULAR_DATA_PORT=$data_port"
	echo 'CELLULAR_LINK_UP=1'
	ifconfig ppp0
	route -n
}

verify_link() {
	ifconfig ppp0
	route -n
	defaults=$(route -n | awk '$1 == "0.0.0.0" { print $8 }')
	[ "$defaults" = ppp0 ] || {
		echo "default route is not exclusively ppp0: $defaults" >&2
		return 1
	}
	ping -I ppp0 -c 3 -W 5 1.1.1.1
	[ -s /etc/resolv.conf ] || { echo 'peer supplied no DNS servers' >&2; return 1; }
	nslookup example.com
	rm -f "$CELLULAR_RUN/http-example.html"
	wget -T 20 -O "$CELLULAR_RUN/http-example.html" http://example.com/
	grep -q 'Example Domain' "$CELLULAR_RUN/http-example.html"
	rm -f "$CELLULAR_RUN/http-example.html"
	echo 'CELLULAR_IPV4_DNS_HTTP_OK=1'
}

case "${1:-}" in
	up) link_up ;;
	verify) verify_link ;;
	all) link_up; verify_link ;;
	*) echo 'usage: cellular-connect.sh up|verify|all' >&2; exit 2 ;;
esac
