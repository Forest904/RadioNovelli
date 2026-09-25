#!/bin/sh
set -eu

show_mmc() {
	for device in /sys/bus/mmc/devices/*; do
		[ -d "$device" ] || continue
		echo "MMC_DEVICE=$device"
		for field in vendor device class modalias; do
			[ -r "$device/$field" ] && echo "$field=$(cat "$device/$field")"
			done
	done
	return 0
}

load_driver() {
	[ -d /sys/module/wlcore ] || insmod /modules/wlcore.ko
	[ -d /sys/module/wl18xx ] || insmod /modules/wl18xx.ko
	[ -d /sys/module/wlcore_sdio ] || insmod /modules/wlcore_sdio.ko
	sleep 2
	dmesg | tail -n 100
	ifconfig -a
	[ -d /sys/class/net/wlan0 ]
}

start_supplicant() {
	config=$1
	[ -s "$config" ]
	if [ -r /run/wpa_supplicant.pid ]; then
		kill "$(cat /run/wpa_supplicant.pid)" 2>/dev/null || true
		rm -f /run/wpa_supplicant.pid
		sleep 1
	fi
	mkdir -p /run/wpa_supplicant
	ifconfig wlan0 up
	wpa_supplicant -B -Dnl80211 -iwlan0 -c"$config" \
		-P/run/wpa_supplicant.pid
}

case "${1:-}" in
	enumerate)
		show_mmc
		# GPIO2_IO20 is the WLAN reset/enable; GPIO6_IO11 is the IRQ.
		# The shared translator OE is a separate SoM signal, not GPIO6_IO31.
		grep -E 'gpio-20 .*reset|gpio-11 ' /sys/kernel/debug/gpio || true
		;;
	driver)
		show_mmc
		load_driver
		grep -i -E 'wlcore|wl18|mmc|sdio' /proc/interrupts || true
		;;
	scan)
		load_driver
		printf 'ctrl_interface=/run/wpa_supplicant\nupdate_config=0\n' > /run/wpa-scan.conf
		start_supplicant /run/wpa-scan.conf
		wpa_cli -p/run/wpa_supplicant -iwlan0 scan
		sleep 6
		wpa_cli -p/run/wpa_supplicant -iwlan0 scan_results
		;;
	connect)
		load_driver
		[ -s /run/wpa.conf ] || { echo '/run/wpa.conf missing' >&2; exit 1; }
		start_supplicant /run/wpa.conf
		attempt=0
		while [ "$attempt" -lt 30 ]; do
			status=$(wpa_cli -p/run/wpa_supplicant -iwlan0 status)
			echo "$status"
			echo "$status" | grep -q '^wpa_state=COMPLETED$' && break
			attempt=$((attempt + 1))
			sleep 1
		done
		echo "$status" | grep -q '^wpa_state=COMPLETED$'
		udhcpc -i wlan0 -s /usr/bin/udhcpc-radio4g.sh -q -n -t 5 -T 3
		ifconfig wlan0
		route -n
		ping -c 3 -W 3 1.1.1.1
		nslookup example.com
		;;
	*)
		echo "usage: wifi-probe.sh enumerate|driver|scan|connect" >&2
		exit 2
		;;
esac
