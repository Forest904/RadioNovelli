#!/bin/sh
# Shared helpers.  This file is sourced by the module-7 scripts.

CELLULAR_RUN=${CELLULAR_RUN:-/run/cellular}
CELLULAR_FIFO=${CELLULAR_FIFO:-/run/board.fifo}

cellular_require_fifo() {
	[ -p "$CELLULAR_FIFO" ] || {
		echo "boardctl FIFO missing: $CELLULAR_FIFO" >&2
		return 1
	}
}

cellular_set() {
    cellular-control "$1" "$2" || return 1
    sleep 1
}

cellular_usb_parent() {
	path=$(readlink -f "$1/device") || return 1
	while [ "$path" != / ]; do
		if [ -r "$path/idVendor" ] && [ -r "$path/idProduct" ]; then
			printf '%s\n' "$path"
			return 0
		fi
		path=${path%/*}
		[ -n "$path" ] || path=/
	done
	return 1
}

cellular_usb_interface() {
	path=$(readlink -f "$1/device") || return 1
	while [ "$path" != / ]; do
		if [ -r "$path/bInterfaceNumber" ]; then
			cat "$path/bInterfaceNumber"
			return 0
		fi
		path=${path%/*}
		[ -n "$path" ] || path=/
	done
	return 1
}

cellular_list_ports() {
	for tty in /sys/class/tty/ttyACM* /sys/class/tty/ttyUSB*; do
		[ -e "$tty" ] || continue
		parent=$(cellular_usb_parent "$tty") || continue
		vendor=$(cat "$parent/idVendor")
		[ "$vendor" = 1bc7 ] || continue
		iface=$(cellular_usb_interface "$tty" 2>/dev/null || echo ff)
		printf '%s %s %s %s\n' "$parent" "$iface" "/dev/${tty##*/}" "$(cat "$parent/idProduct")"
	done | sort -k1,1 -k2,2 -k3,3
}

cellular_list_netdevs() {
	for net in /sys/class/net/*; do
		[ -e "$net/device" ] || continue
		parent=$(cellular_usb_parent "$net") || continue
		[ "$(cat "$parent/idVendor")" = 1bc7 ] || continue
		printf '%s %s %s\n' "$parent" "${net##*/}" "$(cat "$parent/idProduct")"
	done | sort -k1,1 -k2,2
}

cellular_override_port() {
	file=$1
	[ -s "$file" ] || return 1
	port=$(sed -n '1p' "$file")
	[ -c "$port" ] || {
		echo "invalid port override in $file" >&2
		return 1
	}
	printf '%s\n' "$port"
}

# Integrated runtime: reject ambiguous modem parents and duplicate/unknown interfaces.
# Frozen RAM selection remains in tools/ram-test-6.18/cellular/.
cellular_selected_port() {
    wanted=$1
    cellular_list_ports | awk -v wanted="$wanted" '
        { if ($2 == "ff" || seen[$1 SUBSEP $2]++) bad=1;
          if (NR == 1) parent=$1; else if ($1 != parent) bad=1;
          if (NR == wanted) port=$3 }
        END { if (bad || port == "") exit 1; print port }'
}
cellular_at_port() {
    # Explicit overrides are intentionally unavailable in the integrated app.
    [ ! -e "$CELLULAR_RUN/at-port" ] && [ ! -e "$CELLULAR_RUN/data-port" ] || return 1
    cellular_selected_port 1
}
cellular_data_port() {
    [ ! -e "$CELLULAR_RUN/at-port" ] && [ ! -e "$CELLULAR_RUN/data-port" ] || return 1
    cellular_selected_port 4
}

cellular_wait_status() {
	wanted=$1
	timeout=$2
	i=0
	while [ "$i" -lt "$timeout" ]; do
		if cellular-status "$wanted"; then return 0; fi
		i=$((i + 1))
		sleep 1
	done
	return 1
}

cellular_wait_ports() {
	wanted=$1
	timeout=$2
	i=0
	while [ "$i" -lt "$timeout" ]; do
		count=$(cellular_list_ports | wc -l)
		[ "$count" -ge "$wanted" ] && return 0
		i=$((i + 1))
		sleep 1
	done
	return 1
}
