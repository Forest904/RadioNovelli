#!/bin/sh
set -eu

mountpoint=/mnt/microsd
if grep -Fq " $mountpoint " /proc/mounts; then
    umount "$mountpoint"
fi
if grep -q '/dev/mmcblk' /proc/mounts; then
    echo "ERROR: native MMC/eMMC mount remains" >&2
    exit 1
fi
if [ -p /run/board.fifo ]; then
    for command in 'amp_unmute 0' 'amp_fault 1' 'amp_power 0' \
        'speaker_l 0' 'speaker_r 0' 'dvd_power 0'; do
        echo "$command" > /run/board.fifo
    done
fi
sync
for dev in 2184000.usb 2184200.usb; do
    driver=/sys/bus/platform/drivers/imx_usb
    [ -L "$driver/$dev" ] && echo "$dev" > "$driver/unbind"
done
sleep 1
echo "usb_5v_enable 0" > /run/board.fifo
sleep 1
echo "--- final storage power state ---"
grep -H . /sys/class/regulator/regulator.*/name \
    /sys/class/regulator/regulator.*/state 2>/dev/null || true
echo "usb_devices=$(find /sys/bus/usb/devices -mindepth 1 -maxdepth 1 2>/dev/null | wc -l)"
grep -F " $mountpoint " /proc/mounts && { echo "ERROR: microSD mount remains" >&2; exit 1; } || true
grep '/dev/mmcblk' /proc/mounts && { echo "ERROR: eMMC mount remains" >&2; exit 1; } || true
echo "NO_STORAGE_MOUNTS"
echo "tainted=$(cat /proc/sys/kernel/tainted)"
ps
