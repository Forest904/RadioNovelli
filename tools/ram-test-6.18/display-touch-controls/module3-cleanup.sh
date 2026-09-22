#!/bin/sh
set -u

for process in touch-event-dump input-event-dump tinyplay tinycap pcm-tone pcm-scale pcm-capture-probe; do
	killall "$process" 2>/dev/null || true
done
command -v wifi-cleanup.sh >/dev/null 2>&1 && wifi-cleanup.sh >/dev/null || true
backlight-test.sh off 2>/dev/null || true
if [ -p /run/board.fifo ]; then
	for command in 'pca_oe 1' 'amp_unmute 0' 'amp_fault 1' 'amp_power 0' \
		'speaker_l 0' 'speaker_r 0' 'dab_enable 0' 'dab_power 0' \
		'dab_reset_n 1'; do
		echo "$command" > /run/board.fifo
	done
fi
tinymix set 'Speaker Volume' 0 0 2>/dev/null || true
sync
echo '=== cleanup verification ==='
backlight-test.sh status 2>/dev/null || true
ps | grep -E 'touch-event-dump|input-event-dump|tinyplay|tinycap|pcm-' | grep -v grep || true
mount | grep -E 'mmc|mmcblk' || true
echo "tainted=$(cat /proc/sys/kernel/tainted)"
