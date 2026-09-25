#!/bin/sh
set -u
mac=${1:-}

if [ -n "$mac" ]; then
	bluetoothctl disconnect "$mac" 2>/dev/null || true
	bluetoothctl remove "$mac" 2>/dev/null || true
fi
if [ -r /run/bluealsa.pid ]; then
	kill "$(cat /run/bluealsa.pid)" 2>/dev/null || true
fi
attempt=0
while [ -n "$(pidof bluealsa 2>/dev/null || true)" ] && [ "$attempt" -lt 10 ]; do
	attempt=$((attempt + 1))
	sleep 1
done
btmgmt --index 0 power off 2>/dev/null || true
sleep 1
# Unbinding invokes hci_ll close and drives the serdev enable GPIO low.  The
# start script can rebind the same device for another cycle without rebooting.
if [ -w /sys/bus/serial/drivers/hci-ti/unbind ]; then
	for device in /sys/bus/serial/drivers/hci-ti/*; do
		[ -L "$device" ] || continue
		[ -r "$device/of_node/compatible" ] || continue
		if tr '\000' '\n' < "$device/of_node/compatible" | grep -qx 'ti,wl1837-st'; then
			basename "$device" > /sys/bus/serial/drivers/hci-ti/unbind
			break
		fi
	done
fi
bt_gpio=$(sed -n '/parent: platform\/20b0000.gpio/,/^$/p' /sys/kernel/debug/gpio |
	grep -E '^ gpio-31 .*\|enable[[:space:]]*\)' || true)
echo "BT_EN_AFTER_UNBIND=${bt_gpio:-unclaimed_with_pulldown}"
bt_safe=0
[ -z "$bt_gpio" ] &&
	grep -q 'MX6DL_PAD_EIM_BCLK.*0x130b0' \
		/sys/kernel/debug/pinctrl/20e0000.pinctrl/pinconf-pins && bt_safe=1
if [ -r /run/bluetoothd.pid ]; then
	kill "$(cat /run/bluetoothd.pid)" 2>/dev/null || true
fi
if [ -r /run/dbus-radio4g.pid ]; then
	kill "$(cat /run/dbus-radio4g.pid)" 2>/dev/null || true
fi
attempt=0
while { [ -n "$(pidof bluetoothd 2>/dev/null || true)" ] ||
	[ -n "$(pidof bluealsa 2>/dev/null || true)" ] ||
	[ -n "$(pidof dbus-daemon 2>/dev/null || true)" ]; } && [ "$attempt" -lt 10 ]; do
	attempt=$((attempt + 1))
	sleep 1
done
rm -f /run/bluealsa.pid /run/bluetoothd.pid /run/dbus-radio4g.pid
rm -f /run/dbus/system_bus_socket

processes=$(ps | grep -Ec '[b]luetoothd|[b]luealsa')
dbus_processes=$(ps | grep -Ec '[d]bus-daemon')
hci_present=0
[ ! -d /sys/class/bluetooth/hci0 ] || hci_present=1
tainted=$(cat /proc/sys/kernel/tainted)
echo "bluetooth_processes=$processes"
echo "dbus_processes=$dbus_processes"
echo "hci0=$([ "$hci_present" -eq 0 ] && echo absent || echo present)"
sed -n '/parent: platform\/20b0000.gpio/,/^$/p' /sys/kernel/debug/gpio
echo "wifi_device=$([ -d /sys/class/net/wlan0 ] && echo present || echo absent)"
echo "tainted=$tainted"
echo 'logs_preserved=/run/bluetoothd.log,/run/bluealsa.log,/run/bluetooth-audio.log'
[ "$bt_safe" -eq 1 ]
[ "$processes" -eq 0 ]
[ "$dbus_processes" -eq 0 ]
[ "$hci_present" -eq 0 ]
[ "$tainted" = 0 ]
