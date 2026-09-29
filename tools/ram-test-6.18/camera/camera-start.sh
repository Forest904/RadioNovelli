#!/bin/sh
set -eu

if [ "${1:-}" != CAMERA_PREFLIGHT_OK ]; then
	echo 'Refusing to power the camera.' >&2
	echo 'Run camera-preflight.sh, complete its physical checks, then use:' >&2
	echo '  camera-start.sh CAMERA_PREFLIGHT_OK' >&2
	exit 2
fi
[ -f /modules/ov5640.ko ] || { echo 'Missing /modules/ov5640.ko' >&2; exit 1; }
camera-safe-check.sh
[ -d /sys/bus/platform/drivers/mmio-mux ] || {
	echo 'Missing MMIO mux provider; do not power camera' >&2
	exit 1
}
if grep -q 'ipu1_csi0_mux' /sys/kernel/debug/devices_deferred; then
	echo 'CSI0 mux probe is deferred; do not power camera' >&2
	exit 1
fi
# GPIO5_IO20 is the recovered PWDN control and stays unclaimed until ov5640
# loads.  camera-safe-check.sh has confirmed both J56 module rails are low;
# loading the driver owns and sequences both regulators.
cleanup_on_error() {
	status=$?
	if [ "$status" -ne 0 ]; then
		echo 'Camera start failed; removing ov5640 and switching both rails off.' >&2
		camera-cleanup.sh || echo 'ERROR: cleanup not confirmed' >&2
	fi
	exit "$status"
}
trap cleanup_on_error EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
if grep -q '^ov5640 ' /proc/modules; then
	echo 'ov5640 already loaded'
else
	insmod /modules/ov5640.ko || {
		dmesg | tail -80
		exit 1
	}
fi
sleep 1
dmesg | grep -Ei 'imx.media|ipu.*csi|ov5640|camera|regulator.*camera' | tail -120 || true
find /dev -maxdepth 1 \( -name 'media*' -o -name 'video*' -o -name 'v4l-subdev*' \) -print
if ! find /sys/bus/i2c/drivers/ov5640 -maxdepth 1 -type l -name '*-003c' | grep -q .; then
	if dmesg | grep -q 'wrong chip identifier, expected 0x5640, got 0x5642'; then
		echo 'ERROR: CAMERA_ID=0x5642 (OV5642).' >&2
		echo 'Linux 6.18 has no in-tree OV5642 driver; no OV5640 register table was applied.' >&2
	elif dmesg | grep -q 'failed to read chip identifier'; then
		echo 'ERROR: CAMERA_ID=unreadable; check 3V3_CAM, 5V_CAM, XCLK, PWDN, RESET and SCCB.' >&2
	else
		echo 'ERROR: OV5640 chip identity was not confirmed.' >&2
	fi
	echo 'Cleaning up without attempting capture.' >&2
	rmmod ov5640 2>/dev/null || true
	exit 1
fi
camera_media=
for media in /dev/media*; do
	[ -e "$media" ] || continue
	topology=$(media-ctl -d "$media" -p 2>&1) || {
		printf '%s\n' "$topology"
		continue
	}
	printf '%s\n' "$topology"
	if printf '%s\n' "$topology" | grep -q 'ov5640 '; then
		camera_media=$media
	fi
done
[ -n "$camera_media" ] || {
	echo 'ERROR: OV5640 bound but absent from every media graph.' >&2
	exit 1
}
trap - EXIT
echo "PASS: OV5640 identity confirmed in $camera_media."
