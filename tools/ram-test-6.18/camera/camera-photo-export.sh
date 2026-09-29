#!/bin/sh
set -eu
token=${1:-}
case "$token" in ''|*[!0-9a-f]*) exit 2 ;; esac
[ "${#token}" -eq 16 ] || exit 2
printk_saved=
restore_printk() {
	[ -z "$printk_saved" ] || printf '%s\n' "$printk_saved" > /proc/sys/kernel/printk
	printk_saved=
}
finish() {
	status=$?
	trap - EXIT
	restore_printk || status=1
	rm -f /tmp/camera-scene.uyvy /tmp/camera-pattern.uyvy
	camera-cleanup.sh >&2 || status=1
	echo "CAMERA_EXPORT_STATUS $token status=$status"
	echo "CAMERA_EXPORT_DONE $token"
	exit "$status"
}
trap finish EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
# Capture fresh scene and test-pattern frames; never export stale data.
rm -f /tmp/camera-scene.uyvy /tmp/camera-pattern.uyvy
camera-capture.sh >&2
# The serial console shares the data channel. Suppress ordinary printk output
# only for the framed base64 block, then restore the exact previous settings.
# The host still rejects any remaining contamination and never accepts a bad
# length or digest.
printk_saved=$(cat /proc/sys/kernel/printk)
printf '1\n' > /proc/sys/kernel/printk
for kind in scene pattern; do
	photo=/tmp/camera-$kind.uyvy
	[ "$(wc -c < "$photo")" -eq 614400 ]
	digest=$(sha256sum "$photo")
	digest=${digest%% *}
	echo "CAMERA_EXPORT_BEGIN $token kind=$kind bytes=614400 sha256=$digest"
	base64 "$photo"
	echo "CAMERA_EXPORT_END $token kind=$kind"
done
restore_printk
