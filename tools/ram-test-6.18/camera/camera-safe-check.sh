#!/bin/sh
# GPIO readback proves controller state, not voltage at J56.
set -eu
awk '
/^gpiochip/ { bank=$0 }
/gpio-8 .*regulator-radio4g-ca.*out lo/ && bank ~ /209c000.gpio/ { a=1 }
/gpio-14 .*regulator-radio4g-ca.*out lo/ && bank ~ /20a8000.gpio/ { b=1 }
/gpio-20 / && bank ~ /20ac000.gpio/ { c=1 }
END { exit !(a && b && !c) }
' /sys/kernel/debug/gpio || {
	echo 'Camera rails are not both low, or unloaded PWDN is unexpectedly claimed' >&2
	exit 1
}
if grep -q '^ov5640 ' /proc/modules; then
	echo 'Sensor module still loaded' >&2
	exit 1
fi
[ "$(cat /proc/sys/kernel/tainted)" = 0 ]
if grep -q '/dev/mmcblk' /proc/mounts; then
	echo 'Internal storage is mounted' >&2
	exit 1
fi
