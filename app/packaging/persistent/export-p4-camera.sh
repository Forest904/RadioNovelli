#!/bin/sh
# Read-only export before rolling back an app that cannot read p4.
set -eu
[ "$(cat /sys/class/block/mmcblk2/device/cid)" = 150100384753443452137c5b58e83400 ]
[ "$(cat /sys/class/block/mmcblk2p4/start)" = 3997696 ]
[ "$(cat /sys/class/block/mmcblk2p4/size)" = 10883072 ]
blkid /dev/mmcblk2p4 | grep -Fq 'UUID="2050957e-f703-4505-9f4c-41047bf8f2c6"'
grep -q '^/dev/mmcblk2p4 /data ext4 ro,' /proc/mounts
[ -d /data/radio4g/v1/camera ]
cd /data/radio4g/v1/camera
find . -type f -exec sha256sum '{}' + | sort > /tmp/p4-camera-rollback.sha256
find . -mindepth 1 -maxdepth 1 -type d | wc -l
find . -type f | wc -l
set -- camera
if [ -d /data/radio4g/v1/camera-orientation ]; then
    set -- "$@" camera-orientation
    find ../camera-orientation -type f -exec sha256sum '{}' + | sort >> /tmp/p4-camera-rollback.sha256
fi
tar -cf - -C /data/radio4g/v1 "$@" | gzip -1 > /tmp/radio4g-p4-camera-rollback.tgz
sha256sum /tmp/p4-camera-rollback.sha256 /tmp/radio4g-p4-camera-rollback.tgz
wc -c /tmp/radio4g-p4-camera-rollback.tgz
echo 'Export both /tmp files to the host and verify all hashes before creating /tmp/p4-new-camera-export.verified'
