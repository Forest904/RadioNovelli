#!/bin/sh
set -eu
for m in /mnt/cdrom /mnt/dvd; do
    grep -q " $m " /proc/mounts 2>/dev/null && umount "$m" || true
done
killall tinyplay cd-audio-extract cd-audio-export.sh \
    cd-audio-dry-run.sh cd-audio-play.sh 2>/dev/null || true
rm -f /run/cdda-extract.ok /run/cdda-host-copy.ok \
    /run/cdda-listener-verified /run/cdda-dry-run.ok /tmp/cdda-*.wav
if [ -p /run/board.fifo ]; then
    for command in 'amp_unmute 0' 'amp_fault 1' 'amp_power 0' \
        'speaker_l 0' 'speaker_r 0'; do
        echo "$command" > /run/board.fifo
    done
fi
tinymix set 'Speaker Volume' 0 0 2>/dev/null || true
tinymix set 'Speaker Switch' 0 0 2>/dev/null || true
tinymix set 'Left SPK Mixer Left DAC Switch' 0 2>/dev/null || true
tinymix set 'Right SPK Mixer Right DAC Switch' 0 2>/dev/null || true
sync
echo "dvd_power 0" > /run/board.fifo
sleep 1
# Stop both root buses.  Releasing their DT supplies asserts U13/U19 RESET_N;
# the common downstream 5 V rail is removed only after the buses are quiescent.
for dev in 2184000.usb 2184200.usb; do
    driver=/sys/bus/platform/drivers/imx_usb
    [ -L "$driver/$dev" ] && echo "$dev" > "$driver/unbind"
done
sleep 1
echo "usb_5v_enable 0" > /run/board.fifo
sleep 1
echo "--- final optical power state ---"
grep -H . /sys/class/regulator/regulator.*/name \
    /sys/class/regulator/regulator.*/state 2>/dev/null || true
if command -v devmem >/dev/null 2>&1 && [ -e /dev/mem ]; then
    printf 'GPIO4_DR='; devmem 0x020A8000 32
    printf 'GPIO4_GDIR='; devmem 0x020A8004 32
fi
echo "usb_devices=$(find /sys/bus/usb/devices -mindepth 1 -maxdepth 1 2>/dev/null | wc -l)"
if grep -E 'mmcblk|/dev/mmc' /proc/mounts; then
    echo 'ERROR: eMMC/SD mount remains' >&2
    exit 1
else
    echo 'NO_EMMC_MOUNTS'
fi
echo "tainted=$(cat /proc/sys/kernel/tainted)"
ps
