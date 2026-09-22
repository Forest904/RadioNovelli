#!/bin/sh
set -eu

backlight=
for candidate in /sys/class/backlight/*; do
	[ -d "$candidate" ] || continue
	backlight=$candidate
	break
done
[ -n "$backlight" ] || { echo "no backlight class device" >&2; exit 1; }

case "${1:-status}" in
	status)
		for item in type brightness actual_brightness max_brightness bl_power; do
			[ -r "$backlight/$item" ] && echo "$item=$(cat "$backlight/$item")"
		done
		;;
	off)
		echo 0 > "$backlight/brightness"
		echo "BACKLIGHT_OFF brightness=$(cat "$backlight/brightness")"
		;;
	min)
		echo 1 > "$backlight/brightness"
		echo "BACKLIGHT_MIN brightness=$(cat "$backlight/brightness")"
		;;
	set)
		level=${2:-}
		case "$level" in ''|*[!0-9]*) echo "level must be 0..8" >&2; exit 2;; esac
		# Index 8 is the highest level already observed live as safe and visible.
		[ "$level" -le 8 ] || { echo "level above guarded limit 8" >&2; exit 2; }
		echo "$level" > "$backlight/brightness"
		echo "BACKLIGHT_SET brightness=$(cat "$backlight/brightness")"
		;;
	*)
		echo "usage: $0 status|off|min|set LEVEL(0..8)" >&2
		exit 2
		;;
esac
