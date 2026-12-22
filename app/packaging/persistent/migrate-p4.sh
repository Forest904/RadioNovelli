#!/bin/sh
# Manual post-approval copy. The original p10 archive is never removed.
set -eu
[ "${1:-}" = copy-verified-camera ] || { echo 'Usage: migrate-p4.sh copy-verified-camera' >&2; exit 2; }
src=/persist/radio4g-data/camera/v1
dst=/data/radio4g/v1/camera
tmp=/data/radio4g/v1/.camera-migration
manifest=/tmp/camera-p10.sha256
[ -f "$manifest" ]
echo 'ede183a5bae9b700503c63fcabb7e2562099e95da69506e543727988c06fd09a  /tmp/camera-p10.sha256' | sha256sum -c -
[ -d "$src" ] && [ ! -L "$src" ]
[ ! -e "$dst" ] && [ ! -e "$tmp" ]
[ "$(cat /sys/class/block/mmcblk2/device/cid)" = 150100384753443452137c5b58e83400 ]
[ "$(cat /sys/class/block/mmcblk2p4/start)" = 3997696 ]
[ "$(cat /sys/class/block/mmcblk2p4/size)" = 10883072 ]
[ "$(cat /sys/class/block/mmcblk2p10/start)" = 3272704 ]
[ "$(cat /sys/class/block/mmcblk2p10/size)" = 716800 ]
blkid /dev/mmcblk2p4 | grep -Fq 'UUID="2050957e-f703-4505-9f4c-41047bf8f2c6"'
blkid /dev/mmcblk2p10 | grep -Fq 'UUID="0d52e73e-cf1f-43d0-a574-ae29aab6fb90"'
[ "$(dd if=/dev/mmcblk2p4 bs=1 skip=1082 count=2 2>/dev/null | base64 | tr -d '\r\n')" = AQA= ] || {
    echo 'p4 ext4 is not clean; recover before migration' >&2; exit 1;
}
grep -q '^/dev/mmcblk2p10 /persist ext4 ro,' /proc/mounts
grep -q '^/dev/mmcblk2p4 /data ext4 ro,' /proc/mounts
[ "$(df -k /data | tail -1 | awk '{print $4}')" -gt 600000 ]
[ "$(find "$src" -mindepth 1 -maxdepth 1 -type d | wc -l)" -eq 26 ]
[ "$(find "$src" -type f | wc -l)" -eq 104 ]
! find "$src" -type l -print -quit | grep -q .
! pidof radio4g-ui >/dev/null 2>&1
! pidof radio4g-camera >/dev/null 2>&1
cd "$src"
sha256sum -c "$manifest"
find . -exec ls -ldn '{}' + | awk '{if (substr($1,1,1)=="d") $5="DIR_SIZE"; print}' | sort > /tmp/radio4g-p4-source.meta
mount -o remount,rw,nosuid,nodev,noexec /data
finish() { sync; mount -o remount,ro,nosuid,nodev,noexec /data; }
trap finish EXIT HUP INT TERM
mkdir -m 700 /data/radio4g
mkdir -m 700 /data/radio4g/v1
cp -a "$src" "$tmp"
cd "$tmp"
sha256sum -c "$manifest"
find . -exec ls -ldn '{}' + | awk '{if (substr($1,1,1)=="d") $5="DIR_SIZE"; print}' | sort > /tmp/radio4g-p4-copy.meta
cmp /tmp/radio4g-p4-source.meta /tmp/radio4g-p4-copy.meta
sync
mv "$tmp" "$dst"
sync
finish
trap - EXIT HUP INT TERM
grep -q '^/dev/mmcblk2p4 /data ext4 ro,' /proc/mounts
echo 'RADIO4G_P4_CAMERA_COPIED verified=26 originals=p10-retained'
