#!/bin/sh
set -eu
SELF=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
. "$SELF/cellular-common.sh"

at() {
	port=$(cellular_at_port) || {
		echo 'no Telit AT port; inspect enumerate output or set /run/cellular/at-port' >&2
		return 1
	}
	cellular-at "$port" "$1" "${2:-5}"
}

enumerate() {
	found=0
	for dev in /sys/bus/usb/devices/*; do
		[ -r "$dev/idVendor" ] || continue
		[ "$(cat "$dev/idVendor")" = 1bc7 ] || continue
		found=1
		echo "TELIT_USB_PATH=${dev##*/}"
		echo "TELIT_USB_ID=1bc7:$(cat "$dev/idProduct")"
		[ -r "$dev/manufacturer" ] && echo "MANUFACTURER=$(cat "$dev/manufacturer")"
		[ -r "$dev/product" ] && echo "PRODUCT=$(cat "$dev/product")"
	done
	cellular_list_ports | while read -r parent iface port product; do
		echo "TELIT_PORT=$port interface=$iface pid=$product usb=${parent##*/}"
	done
	cellular_list_netdevs | while read -r parent net product; do
		echo "TELIT_NETDEV=$net pid=$product usb=${parent##*/}"
	done
	[ "$found" -eq 1 ]
}

sim_ready() {
	answer=$(at 'AT+CPIN?' 8)
	printf '%s\n' "$answer"
	printf '%s\n' "$answer" | grep -q '+CPIN: READY'
}

registered() {
	answer=$(at 'AT+CEREG?' 8)
	printf '%s\n' "$answer"
	stat=$(printf '%s\n' "$answer" | awk '
		/\+CEREG:/ {
			sub(/^.*\+CEREG:[[:space:]]*/, "")
			n=split($0, field, ",")
			value=(n > 1 ? field[2] : field[1])
			gsub(/^[[:space:]]+/, "", value)
			gsub(/[^0-9].*$/, "", value)
			print value
		}' | tail -n 1)
	case "$stat" in
		1) REGISTRATION_KIND=home; return 0 ;;
		5) REGISTRATION_KIND=roaming; return 0 ;;
		*) return 1 ;;
	esac
}

case "${1:-}" in
	enumerate)
		cellular-status
		enumerate
		;;
	identity)
		at AT
		at ATE0
		at 'AT+CGMI' 10
		at 'AT+CGMM' 10
		at 'AT+CGMR' 10
		# IMEI, IMSI and ICCID are intentionally not queried or logged.
		;;
	sim)
		sim_ready
		;;
	network)
		at 'AT+CPIN?' 8
		at 'AT+CEREG?' 8
		at 'AT+CGREG?' 8
		at 'AT+CREG?' 8
		at 'AT+CGATT?' 8
		at 'AT+CSQ' 8
		at 'AT+CESQ' 8
		at 'AT+COPS?' 30
		;;
	wait-register)
		sim_ready || { echo 'SIM is not ready' >&2; exit 1; }
		i=0
		while [ "$i" -lt 60 ]; do
			if registered; then
				echo 'CELLULAR_REGISTERED=1'
				echo "CELLULAR_REGISTRATION=$REGISTRATION_KIND"
				exit 0
			fi
			i=$((i + 1))
			sleep 2
		done
		echo 'network registration timed out after 120 seconds' >&2
		exit 1
		;;
	all)
		cellular-status
		enumerate
		at AT
		at ATE0
		at 'AT+CGMI' 10
		at 'AT+CGMM' 10
		at 'AT+CGMR' 10
		at 'AT+CPIN?' 8
		at 'AT+CEREG?' 8
		at 'AT+CGREG?' 8
		at 'AT+CREG?' 8
		at 'AT+CGATT?' 8
		at 'AT+CSQ' 8
		at 'AT+CESQ' 8
		;;
	*)
		echo 'usage: cellular-probe.sh enumerate|identity|sim|network|wait-register|all' >&2
		exit 2
		;;
esac
