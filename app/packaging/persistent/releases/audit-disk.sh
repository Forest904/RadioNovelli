#!/bin/sh
# Read-only collection, explicitly run by the operator in a future session.
# No mount, remount, fsck repair, block flags, serial transfer or partition writes.
set -eu
echo RADIO4G_DISK_AUDIT_BEGIN
[ "$(cat /sys/class/block/mmcblk2/device/cid)" = 150100384753443452137d1358903400 ]
uname -a
cat /proc/partitions /proc/mounts /proc/cmdline
for entry in /sys/class/block/mmcblk2 /sys/class/block/mmcblk2p*; do
    echo "BLOCK ${entry##*/}"
    for field in start size partition ro queue/logical_block_size queue/physical_block_size; do
        if [ -r "$entry/$field" ]; then printf '%s=' "$field"; cat "$entry/$field"; fi
    done
done
fdisk -l /dev/mmcblk2
if command -v sfdisk >/dev/null 2>&1; then
    sfdisk --dump /dev/mmcblk2
else
    echo AUDIT_MISSING_SFDISK_COMPLETE_TABLE_REQUIRED
fi
for part in /dev/mmcblk2p*; do
    blkid "$part" || true
    if command -v dumpe2fs >/dev/null 2>&1; then dumpe2fs -h "$part" 2>/dev/null || true; fi
done
df -k
if grep -q '^/dev/mmcblk2p10 /persist ext4 ro,' /proc/mounts; then
    du -sk /persist/bundles/* /persist/app /persist/radio4g-data 2>/dev/null || true
    ls -ld /persist/bundles/* /persist/app/current /persist/app/previous 2>/dev/null || true
fi
echo "TAINTED=$(cat /proc/sys/kernel/tainted)"
echo 'Separate offline backup must include MBR, every EBR, boot areas and partition data.'
echo 'Do not run resize or repair on mounted filesystems; no automatic next step.'
echo RADIO4G_DISK_AUDIT_END
