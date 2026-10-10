#!/bin/sh
set -eu

cleanup_on_error() {
	status=$?
	if [ "$status" -ne 0 ]; then
		[ -z "${diag:-}" ] || printf '0\n' > "$diag" || true
		echo 'Capture failed; deleting partial data and switching the sensor off.' >&2
		rm -f /tmp/camera-vga.raw /tmp/camera-*.uyvy
		camera-cleanup.sh || echo 'ERROR: cleanup not confirmed' >&2
	fi
	exit "$status"
}
trap cleanup_on_error EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

media=${1:-}
if [ -z "$media" ]; then
	for candidate in /dev/media*; do
		[ -e "$candidate" ] || continue
		if media-ctl -d "$candidate" -p 2>/dev/null | grep -q 'ov5640 '; then
			media=$candidate
		fi
	done
fi
[ -n "$media" ] && [ -e "$media" ] || {
	echo 'No media device containing OV5640 was found.' >&2
	exit 1
}
sensor=$(media-ctl -d "$media" -p | sed -n 's/.*entity [0-9][0-9]*: \(ov5640 [^(]*\) (.*/\1/p' | head -n 1)
[ -n "$sensor" ] || { echo 'OV5640 media entity not found' >&2; media-ctl -d "$media" -p; exit 1; }

media-ctl -d "$media" -l "'$sensor':0 -> 'ipu1_csi0_mux':4[1]"
media-ctl -d "$media" -l "'ipu1_csi0_mux':5 -> 'ipu1_csi0':0[1]"
media-ctl -d "$media" -l "'ipu1_csi0':2 -> 'ipu1_csi0 capture':0[1]"
media-ctl -d "$media" -V "'$sensor':0 [fmt:UYVY8_2X8/640x480 field:none]"
media-ctl -d "$media" -V "'ipu1_csi0_mux':5 [fmt:UYVY8_2X8/640x480 field:none]"
media-ctl -d "$media" -V "'ipu1_csi0':2 [fmt:AYUV32/640x480 field:none]"

video=$(media-ctl -d "$media" -e 'ipu1_csi0 capture')
[ -c "$video" ] || { echo "Capture node absent: $video" >&2; exit 1; }
subdev=$(media-ctl -d "$media" -e "$sensor")
[ -c "$subdev" ] || { echo "Sensor subdevice absent: $subdev" >&2; exit 1; }
v4l2-ctl -d "$video" --all
v4l2-ctl -d "$video" --list-formats-ext
echo '=== negotiated media graph before streaming ==='
media-ctl -d "$media" -p
v4l2-ctl -d "$subdev" --list-ctrls

capture_batch() {
	label=$1
	photo=$2
	rm -f /tmp/camera-vga.raw "$photo"
	v4l2-ctl -d "$video" --set-fmt-video=width=640,height=480,pixelformat=UYVY \
		--stream-mmap=4 --stream-count=10 --stream-to=/tmp/camera-vga.raw &
	capture_pid=$!
	(
		sleep 30
		kill -TERM "$capture_pid" 2>/dev/null || true
	) &
	watchdog_pid=$!
	if wait "$capture_pid"; then
		capture_status=0
	else
		capture_status=$?
	fi
	kill "$watchdog_pid" 2>/dev/null || true
	wait "$watchdog_pid" 2>/dev/null || true
	[ "$capture_status" -eq 0 ] || return "$capture_status"
	v4l2-ctl -d "$video" --get-fmt-video
	dmesg | grep -E 'CSI_HREF_TEST|DVP audit|DVP_REG|CSI_(SENS|ACT|OUT|TST|CCIR|MIPI|SKIP)' || true
	[ "$(wc -c < /tmp/camera-vga.raw)" -eq 6144000 ] || {
		echo "Expected exactly ten packed VGA UYVY $label frames (6144000 bytes)" >&2
		return 1
	}
	dd if=/tmp/camera-vga.raw of="$photo" bs=614400 skip=9 count=1 2>/dev/null
	[ "$(wc -c < "$photo")" -eq 614400 ] || return 1
	echo "CAMERA_FRAME kind=$label bytes=614400"
	sha256sum "$photo"
}

# A/B/A changes only CSI HREF acceptance, never rebinds the sensor.
set -- /sys/module/*/parameters/camera_href_invert
[ "$#" -eq 1 ] && [ -w "$1" ] || { echo 'Unique HREF parameter missing' >&2; exit 1; }
diag=$1
for phase in normal inverted restored; do
    case "$phase" in inverted) mode=1; prefix=href_ ;; restored) mode=0; prefix=restored_ ;; *) mode=0; prefix= ;; esac
    printf '%s\n' "$mode" > "$diag"
    [ "$(cat "$diag")" = "$mode" ]
    echo "HREF_REQUEST phase=$phase invert=$mode"
    v4l2-ctl -d "$subdev" --set-ctrl=test_pattern=0
    capture_batch "${prefix}scene" "/tmp/camera-${prefix}scene.uyvy"
    v4l2-ctl -d "$subdev" --set-ctrl=test_pattern=1
    capture_batch "${prefix}pattern" "/tmp/camera-${prefix}pattern.uyvy"
done
v4l2-ctl -d "$subdev" --set-ctrl=test_pattern=0
printf '0\n' > "$diag"
rm -f /tmp/camera-vga.raw
trap - EXIT
echo 'TRANSFER_READY: six HREF A/B/A frames; pixel validity requires host analysis.'
