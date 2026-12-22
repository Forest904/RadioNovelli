#!/bin/sh
# U26: read-only inventory. Does not mount, format, or change block flags.
set -eu
echo U26_INVENTORY_BEGIN
uname -a
cat /proc/cmdline /proc/partitions /proc/mounts
for disk in /sys/class/block/mmcblk*; do
    [ -e "$disk" ] || continue
    echo "BLOCK ${disk##*/} path=$(readlink -f "$disk")"
    for field in size start partition ro device/type device/name device/cid device/csd device/manfid device/serial; do
        [ ! -r "$disk/$field" ] || { printf '%s=' "$field"; cat "$disk/$field"; }
    done
done
for disk in /dev/mmcblk[0-9]; do
    [ -b "$disk" ] || continue
    fdisk -l "$disk"
done
blkid || true
cat /sys/kernel/debug/gpio
echo "U26_INVENTORY_END tainted=$(cat /proc/sys/kernel/tainted)"
