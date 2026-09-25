#!/bin/sh
set -eu
SELF=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
. "$SELF/cellular-common.sh"

rails_off() {
	cellular_set cellular_usb_vbus 0
	cellular_set cellular_on_off 0
	cellular_set cellular_hw_shutdown 0
	cellular_set cellular_3v8 0
}

case "${1:-}" in
	status)
		cellular-status
		cellular_list_ports || true
		cellular_list_netdevs || true
		;;
	on)
		mkdir -p "$CELLULAR_RUN"
		status_rc=0
		cellular-status on || status_rc=$?
		if [ "$status_rc" -eq 0 ]; then
			echo 'MODEM_ALREADY_POWERED=1'
			cellular_set cellular_usb_vbus 1
			if ! cellular_wait_ports 4 30; then
				echo 'ERROR: powered modem exposed fewer than four normal Telit ports' >&2
				cellular_list_ports || true
				exit 1
			fi
			cellular_list_ports
			cellular_list_netdevs || true
			exit 0
		fi
		[ "$status_rc" -eq 1 ] || {
			echo 'ERROR: cannot read PWRMON; refusing to change modem power' >&2
			exit 1
		}
		# Cold sequence: all translated controls inactive, then stable VBATT,
		# USB VBUS, and the 10 s ON_OFF* pulse used by the production DT.
		cellular_set cellular_usb_vbus 0
		cellular_set cellular_on_off 0
		cellular_set cellular_hw_shutdown 0
		cellular_set cellular_3v8 0
		sleep 1
		cellular_set cellular_3v8 1
		sleep 5
		cellular_set cellular_usb_vbus 1
		cellular_set cellular_on_off 1
		sleep 10
		cellular_set cellular_on_off 0
		if ! cellular_wait_status on 20; then
			echo 'ERROR: PWRMON did not assert; leaving 3V8 on for diagnosis' >&2
			cellular-status || true
			exit 1
		fi
		if ! cellular_wait_ports 4 30; then
			echo 'ERROR: fewer than four normal Telit ports enumerated' >&2
			cellular_list_ports || true
			exit 1
		fi
		echo 'CELLULAR_POWER_ON=1'
		cellular-status
		cellular_list_ports
		cellular_list_netdevs || true
		;;
	normal-off)
		status_rc=0
		cellular-status on || status_rc=$?
		[ "$status_rc" -le 1 ] || {
			echo 'ERROR: cannot read PWRMON; refusing to remove modem power' >&2
			exit 1
		}
		if [ "$status_rc" -eq 0 ]; then
			# Telit documents >=3 s for a network-detaching ON_OFF* shutdown.
			cellular_set cellular_on_off 1
			sleep 4
			cellular_set cellular_on_off 0
			if ! cellular_wait_status off 20; then
				echo 'ERROR: modem stayed on; supply retained, use diagnostics or explicit emergency-off' >&2
				exit 1
			fi
		fi
		rails_off
		echo 'CELLULAR_POWER_ON=0'
		;;
	emergency-off)
		echo 'WARNING: unconditional shutdown; modem network detach/internal cleanup may be skipped' >&2
		cellular_set cellular_hw_shutdown 1
		# cellular_set already waits one second, exceeding Telit's 200 ms minimum.
		cellular_set cellular_hw_shutdown 0
		sleep 1
		rails_off
		echo 'CELLULAR_EMERGENCY_OFF=1'
		;;
	*)
		echo 'usage: cellular-power.sh status|on|normal-off|emergency-off' >&2
		exit 2
		;;
esac
