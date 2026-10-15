#!/bin/sh
# Read-only preflight. Run under the one serial recorder after identifying its owner.
set -eu
echo RADIO4G_P4_INVENTORY_BEGIN
uname -a
cat /proc/cmdline /proc/mounts /proc/sys/kernel/tainted
for path in /sys/class/block/mmcblk2/device/cid /sys/class/block/mmcblk2/size \
    /sys/class/block/mmcblk2p4/start /sys/class/block/mmcblk2p4/size \
    /sys/class/block/mmcblk2p10/start /sys/class/block/mmcblk2p10/size; do
    [ -r "$path" ] || { echo "MISSING $path"; exit 1; }
    printf '%s=' "$path"; cat "$path"
done
blkid /dev/mmcblk2p4 /dev/mmcblk2p10
[ "$(cat /sys/class/block/mmcblk2/device/cid)" = 150100384753443452137c5b58e83400 ]
[ "$(cat /sys/class/block/mmcblk2p4/start)" = 3997696 ]
[ "$(cat /sys/class/block/mmcblk2p4/size)" = 10883072 ]
[ "$(cat /sys/class/block/mmcblk2p10/start)" = 3272704 ]
[ "$(cat /sys/class/block/mmcblk2p10/size)" = 716800 ]
blkid /dev/mmcblk2p4 | grep -Fq 'UUID="2050957e-f703-4505-9f4c-41047bf8f2c6"'
blkid /dev/mmcblk2p10 | grep -Fq 'UUID="0d52e73e-cf1f-43d0-a574-ae29aab6fb90"'
for part in 4 10; do
    echo "SUPERBLOCK_BEGIN_$part"
    dd if="/dev/mmcblk2p$part" of="/run/radio4g-p$part-superblock" bs=1024 skip=1 count=1 2>/dev/null
    base64 "/run/radio4g-p$part-superblock"
    echo "SUPERBLOCK_END_$part"
done
if grep -q '^/dev/mmcblk2p4 ' /proc/mounts; then
    echo 'P4_ALREADY_MOUNTED: inspect existing mount, refusing a second mount'; exit 1
fi
mkdir -p /run/radio4g-p4-inspect
mount -t ext4 -o ro,noload,nosuid,nodev,noexec /dev/mmcblk2p4 /run/radio4g-p4-inspect
mounted_p10=0
cleanup() {
    [ "$mounted_p10" -eq 0 ] || umount /run/radio4g-p10-inspect
    umount /run/radio4g-p4-inspect
}
trap cleanup EXIT HUP INT TERM
grep ' /run/radio4g-p4-inspect ' /proc/mounts
echo P4_TOP_LEVEL
find /run/radio4g-p4-inspect -mindepth 1 -maxdepth 2 -exec ls -ldn '{}' +
du -sk /run/radio4g-p4-inspect/* 2>/dev/null || :
df -k /run/radio4g-p4-inspect
if grep -q '^/dev/mmcblk2p10 /persist ext4 ro,' /proc/mounts; then p10=/persist
elif grep -q '^/dev/mmcblk2p10 /run/radio4g-p10-inspect ext4 ro,' /proc/mounts; then p10=/run/radio4g-p10-inspect
else
    mkdir -p /run/radio4g-p10-inspect
    mount -t ext4 -o ro,noload,nosuid,nodev,noexec /dev/mmcblk2p10 /run/radio4g-p10-inspect
    p10=/run/radio4g-p10-inspect
    mounted_p10=1
fi
echo P10_APP_ARCHIVES
find "$p10/radio4g-data" -mindepth 1 -maxdepth 4 -exec ls -ldn '{}' + 2>/dev/null || :
find "$p10/radio4g-data/camera/v1" -type f -exec sha256sum '{}' + 2>/dev/null || :
echo "RADIO4G_P4_INVENTORY_END tainted=$(cat /proc/sys/kernel/tainted)"
