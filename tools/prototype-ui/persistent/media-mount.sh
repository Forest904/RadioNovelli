#!/bin/sh
# Mount the identified existing p4 read-only. Never create or repair a filesystem.
set -eu
[ "$(cat /sys/class/block/mmcblk2/device/cid)" = 150100384753443452137c5b58e83400 ]
[ "$(cat /sys/class/block/mmcblk2p4/start)" = 3997696 ]
[ "$(cat /sys/class/block/mmcblk2p4/size)" = 10883072 ]
blkid /dev/mmcblk2p4 | grep -Fq 'UUID="2050957e-f703-4505-9f4c-41047bf8f2c6"'
[ ! -L /data ]
[ ! -e /data ] || [ -d /data ]
mkdir -p /data
! grep -q ' /data ' /proc/mounts
mount -t ext4 -o ro,noload,nosuid,nodev,noexec /dev/mmcblk2p4 /data
grep -q '^/dev/mmcblk2p4 /data ext4 ro,' /proc/mounts || { umount /data; exit 1; }
echo 'RADIO4G_MEDIA_P4 readonly'
