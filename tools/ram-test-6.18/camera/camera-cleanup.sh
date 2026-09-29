#!/bin/sh
set -eu

# Once imx-media has completed its async graph, it holds a reference to the
# bound sensor subdevice.  Unbind the I2C device first so that rmmod can release
# the module and the regulator/GPIO consumers deterministically.
if [ -L /sys/bus/i2c/drivers/ov5640/0-003c ]; then
	printf '%s\n' 0-003c > /sys/bus/i2c/drivers/ov5640/unbind
fi
rmmod ov5640 2>/dev/null || true
sleep 1
rm -f /tmp/camera-vga.raw
echo '=== post-cleanup camera regulators ==='
grep -E 'camera|radio4g_camera' /sys/kernel/debug/regulator/regulator_summary 2>/dev/null || true
echo '=== post-cleanup GPIOs ==='
grep -E 'camera|GPIO1_IO08|GPIO4_IO14|GPIO5_IO20' /sys/kernel/debug/gpio 2>/dev/null || true
if grep -q '^ov5640 ' /proc/modules; then
	echo 'ERROR: ov5640 module remains loaded' >&2
	exit 1
fi
printf 'tainted=%s\n' "$(cat /proc/sys/kernel/tainted)"
[ "$(cat /proc/sys/kernel/tainted)" = 0 ]
camera-safe-check.sh
echo 'PASS: camera stopped, sensor driver removed, capture file deleted.'
