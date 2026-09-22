#!/bin/sh
set -u

echo '=== model/cmdline ==='
tr '\0' '\n' </proc/device-tree/model 2>/dev/null
cat /proc/cmdline
echo '=== display ==='
for connector in /sys/class/drm/card*-*; do
	[ -d "$connector" ] || continue
	echo "[$connector]"
	for item in status enabled modes; do
		[ -r "$connector/$item" ] && sed "s/^/$item=/" "$connector/$item"
	done
done
for fb in /sys/class/graphics/fb*; do
	[ -d "$fb" ] || continue
	echo "[$fb]"
	for item in name modes virtual_size stride bits_per_pixel; do
		[ -r "$fb/$item" ] && sed "s/^/$item=/" "$fb/$item"
	done
done
echo '=== backlight ==='
backlight-test.sh status 2>&1 || true
cat /sys/kernel/debug/pwm 2>/dev/null || true
grep -H -i 'MX6DL_PAD_GPIO_9' \
	/sys/kernel/debug/pinctrl/*/pinmux-pins 2>/dev/null || true
echo '=== I2C3 clients ==='
for client in /sys/bus/i2c/devices/2-*; do
	[ -d "$client" ] || continue
	name=$(cat "$client/name" 2>/dev/null || echo unknown)
	driver=$(readlink "$client/driver" 2>/dev/null || echo unbound)
	echo "$client name=$name driver=$driver"
done
echo '=== input ==='
for event in /sys/class/input/event*; do
	[ -d "$event" ] || continue
	echo "/dev/input/${event##*/} name=$(cat "$event/device/name" 2>/dev/null)"
done
cat /proc/bus/input/devices 2>/dev/null
echo '=== safety controller ==='
ps | grep '[b]oardctl' || true
[ -p /run/board.fifo ] && echo 'board.fifo=ready' || echo 'board.fifo=missing'
echo '=== relevant kernel log ==='
dmesg | grep -Ei 'drm|ipu|ldb|backlight|pwm|edt|ft5|ft6|touch|rotary|gpio-keys|input' || true
echo '=== storage/taint ==='
mount
echo "tainted=$(cat /proc/sys/kernel/tainted)"
