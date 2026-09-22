#!/bin/sh
# Read-only snapshot for the RAM-only LVDS gate.
set -eu

echo '=== model ==='
tr '\000' '\n' </proc/device-tree/model
echo '=== cmdline ==='
cat /proc/cmdline
echo '=== drm ==='
for entry in /sys/class/drm/*; do
	[ -e "$entry" ] || continue
	echo "[$entry]"
	for attribute in status enabled modes; do
		[ -r "$entry/$attribute" ] && {
			printf '%s=' "$attribute"
			tr '\n' ',' <"$entry/$attribute"
			echo
		}
	done
done
echo '=== framebuffer ==='
ls -l /dev/fb* /sys/class/graphics 2>/dev/null || true
for entry in /sys/class/graphics/fb*; do
	[ -e "$entry" ] || continue
	echo "[$entry]"
	for attribute in name modes virtual_size stride; do
		[ -r "$entry/$attribute" ] && {
			printf '%s=' "$attribute"
			tr '\n' ',' <"$entry/$attribute"
			echo
		}
	done
done
echo '=== backlight (observation only) ==='
ls -l /sys/class/backlight 2>/dev/null || true
echo '=== kernel display log ==='
dmesg | grep -Ei 'drm|imx-ipuv3|ipu|ldb|lvds|framebuffer|fb0|backlight' || true
echo '=== safety ==='
printf 'tainted='
cat /proc/sys/kernel/tainted
mount
