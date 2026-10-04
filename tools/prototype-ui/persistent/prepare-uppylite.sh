#!/bin/sh
# U26: erase only the old Ubuntu filesystem contents on the user-selected p10.
# Preserve the partition table, filesystem UUID, eMMC boot areas, and p6 rescue.
set -eu
device=/dev/mmcblk2p10
disk=/sys/class/block/mmcblk2
partition=/sys/class/block/mmcblk2p10
mountpoint=/mnt/u28a-uppylite
[ -b "$device" ]
[ "$(cat "$disk/device/type")" = MMC ]
[ "$(cat "$disk/device/cid")" = 150100384753443452137c5b58e83400 ]
[ "$(cat "$partition/start")" = 3272704 ]
[ "$(cat "$partition/size")" = 716800 ]
case "$(blkid "$device")" in
    *'LABEL="uppylite"'*'UUID="0d52e73e-cf1f-43d0-a574-ae29aab6fb90"'*) ;;
    *) echo 'Unexpected filesystem identity'; exit 1;;
esac
[ "$(cat /proc/sys/kernel/tainted)" = 0 ]
[ "$(pidof boardctl | wc -w)" -eq 1 ]
for condition in 'amp_unmute.*out lo' 'amp_fault.*out hi' 'amp_power.*out lo' 'dab_power.*out lo'; do
    grep -Eq "ram-$condition" /sys/kernel/debug/gpio
done
if grep -q "^$device " /proc/mounts; then echo 'Target already mounted'; exit 1; fi
mkdir -p "$mountpoint"
mount -t ext4 -o rw,nosuid,nodev "$device" "$mountpoint"
finish() { sync; umount "$mountpoint"; }
trap finish EXIT
grep -q "^$device $mountpoint ext4 rw," /proc/mounts
grep -q '^ID=ubuntu$' "$mountpoint/etc/os-release"
grep -q '^VERSION_ID="16.04"$' "$mountpoint/etc/os-release"
echo "U26_TARGET_CONFIRMED $device old=Ubuntu-16.04.2"
for entry in "$mountpoint"/* "$mountpoint"/.[!.]* "$mountpoint"/..?*; do
    [ -e "$entry" ] || [ -L "$entry" ] || continue
    [ "${entry##*/}" = lost+found ] && continue
    rm -rf -- "$entry"
done
sync
echo "U26_OLD_ROOT_REMOVED $device"
