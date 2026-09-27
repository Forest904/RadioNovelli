#!/bin/sh
set -eu

cleanup_on_error() {
	status=$?
	trap - EXIT
	if [ "$status" -ne 0 ]; then
		cat /run/bluetoothd.log /run/bluealsa.log /run/bluealsa-status.log 2>/dev/null || true
		bluetooth-cleanup.sh || true
	fi
	exit "$status"
}

if grep -q '/dev/mmcblk2' /proc/mounts; then
	echo 'Refusing: eMMC is mounted' >&2
	exit 1
fi
[ "$(cat /proc/sys/kernel/tainted)" = 0 ] || {
	echo 'Refusing: kernel already tainted' >&2
	exit 1
}
[ -z "$(pidof bluetoothd 2>/dev/null || true)" ] || {
	echo 'Refusing: bluetoothd is already running' >&2
	exit 1
}
[ -z "$(pidof bluealsa 2>/dev/null || true)" ] || {
	echo 'Refusing: bluealsa is already running' >&2
	exit 1
}
[ -z "$(pidof dbus-daemon 2>/dev/null || true)" ] || {
	echo 'Refusing: dbus-daemon is already running' >&2
	exit 1
}
trap cleanup_on_error EXIT

# cleanup deliberately unbinds hci-ti so BT_EN returns low.  Do not rebind in
# the same boot: the i.MX serdev can retain the operational baud while the
# reset WL1837 returns to 115200, producing an RX flood.  A new cycle requires
# a complete POR, which also keeps the qualification boundary unambiguous.
if [ ! -d /sys/class/bluetooth/hci0 ]; then
	echo 'Refusing: hci0 is absent; perform a complete POR after cleanup' >&2
	exit 1
fi

mkdir -p /run/dbus /run/bluetooth /var/lib/dbus /var/lib/bluetooth /var/lib/bluealsa
if [ ! -S /run/dbus/system_bus_socket ]; then
	dbus-uuidgen --ensure=/var/lib/dbus/machine-id
	dbus-daemon --config-file=/etc/dbus-1/dbus-radio4g.conf --fork \
		--print-pid > /run/dbus-radio4g.pid
fi
if [ ! -r /run/bluetoothd.pid ] || ! kill -0 "$(cat /run/bluetoothd.pid)" 2>/dev/null; then
	bluetoothd --nodetach --debug >/run/bluetoothd.log 2>&1 &
	echo $! > /run/bluetoothd.pid
fi
sleep 1
kill -0 "$(cat /run/bluetoothd.pid)" 2>/dev/null || {
	echo 'bluetoothd exited during startup' >&2
	exit 1
}

attempt=0
while [ "$attempt" -lt 30 ]; do
	if [ -d /sys/class/bluetooth/hci0 ] &&
		btmgmt --index 0 info >/run/btmgmt-info.log 2>&1; then
		break
	fi
	attempt=$((attempt + 1))
	sleep 1
done
if [ ! -d /sys/class/bluetooth/hci0 ] ||
	! btmgmt --index 0 info >/run/btmgmt-info.log 2>&1; then
	echo 'hci0 did not complete firmware initialization' >&2
	cat /run/btmgmt-info.log 2>/dev/null || true
	dmesg | tail -n 120
	exit 1
fi

bt_gpio=$(sed -n '/parent: platform\/20b0000.gpio/,/^$/p' /sys/kernel/debug/gpio |
	grep -E '^ gpio-31 .*\|enable[[:space:]]*\)' || true)
echo "BT_EN_HCI_READY=${bt_gpio:-missing}"
printf '%s\n' "$bt_gpio" | grep -Eq 'out hi' || {
	echo 'BT_EN is not proven high after HCI firmware initialization' >&2
	exit 1
}

echo '=== HCI POWER ON / FIRMWARE GATE ==='
if ! btmgmt --index 0 power on; then
	echo 'Bluetooth power-on failed; preserving diagnostics.' >&2
	dmesg | tail -n 160
	cat /sys/kernel/debug/gpio
	exit 1
fi
sleep 2
if ! btmgmt --index 0 bondable on; then
	echo 'Bluetooth bondable enable failed; preserving diagnostics.' >&2
	btmgmt --index 0 info 2>&1 || true
	exit 1
fi
btmgmt --index 0 info >/run/btmgmt-powered-info.log 2>&1
cat /run/btmgmt-powered-info.log
grep -Eq 'current settings:.*(^|[[:space:]])bondable([[:space:]]|$)' \
	/run/btmgmt-powered-info.log || {
	echo 'Refusing: controller current settings do not contain bondable' >&2
	exit 1
}
bt_gpio=$(sed -n '/parent: platform\/20b0000.gpio/,/^$/p' /sys/kernel/debug/gpio |
	grep -E '^ gpio-31 .*\|enable[[:space:]]*\)' || true)
echo "BT_EN_ON=${bt_gpio:-missing}"
printf '%s\n' "$bt_gpio" | grep -Eq 'out hi' || {
	echo 'BT_EN is not proven high after HCI power-on' >&2
	exit 1
}
bluetoothctl show
dmesg | tail -n 160

# BlueALSA must register the local A2DP Source endpoint before pairing or
# connecting the headphones.
bluealsa -p a2dp-source >/run/bluealsa.log 2>&1 &
echo $! > /run/bluealsa.pid
attempt=0
while [ "$attempt" -lt 10 ]; do
	if kill -0 "$(cat /run/bluealsa.pid)" 2>/dev/null &&
		bluealsa-cli status >/run/bluealsa-status.log 2>&1; then
		break
	fi
	attempt=$((attempt + 1))
	sleep 1
done
if ! kill -0 "$(cat /run/bluealsa.pid)" 2>/dev/null ||
	! bluealsa-cli status >/run/bluealsa-status.log 2>&1; then
	echo 'BlueALSA did not register its D-Bus service' >&2
	cat /run/bluealsa.log /run/bluealsa-status.log 2>/dev/null || true
	exit 1
fi
cat /run/bluealsa-status.log
[ "$(cat /proc/sys/kernel/tainted)" = 0 ]
echo 'tainted=0'
trap - EXIT
