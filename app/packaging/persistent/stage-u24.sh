#!/bin/sh
# Stage the U24 launcher in a new p10 boot directory; never switch boot here.
set -eu
old=/persist/boot/rtc-e5476c7bb34261ea
new=/persist/boot/u24-b2ad320644ee
archive=/tmp/u24-initramfs.cpio.gz
[ "$(cat /sys/class/block/mmcblk2/device/cid)" = 150100384753443452137c5b58e83400 ]
[ "$(cat /sys/class/block/mmcblk2p10/start)" = 3272704 ]
[ "$(cat /sys/class/block/mmcblk2p10/size)" = 716800 ]
case "$(blkid /dev/mmcblk2p10)" in *'UUID="0d52e73e-cf1f-43d0-a574-ae29aab6fb90"'*) ;; *) exit 1;; esac
grep -q '^/dev/mmcblk2p10 /persist ext4 ro,' /proc/mounts
[ "$(cat /persist/radio4g-layout)" = radio4g-u28a-v1 ]
[ ! -e "$new" ]
echo '7817a7486963187497a97ce3be08aaf1b200069c7073247922fd553001a3ec31  '"$old/initramfs.cpio.gz" | sha256sum -c -
echo 'b2ad320644eeac7972dff21c9c74dfd3d527384c85cdcfd7787fa81bf1dfae78  '"$archive" | sha256sum -c -
radio4g-app stop
gzip -t "$archive"
gzip -dc "$archive" | cpio -it 2>/tmp/u24-cpio-list.log | grep -Eq '^\.?/?usr/bin/radio4g-app$'
mount -o remount,rw /persist
finish() { sync; mount -o remount,ro /persist; }
trap finish EXIT
mkdir "$new"
cp "$old/zImage" "$new/zImage"
cp "$old/board.dtb" "$new/board.dtb"
cp "$archive" "$new/initramfs.cpio.gz"
finish
trap - EXIT
sha256sum "$new"/*
echo 'b2ad320644eeac7972dff21c9c74dfd3d527384c85cdcfd7787fa81bf1dfae78  '"$new/initramfs.cpio.gz" | sha256sum -c -
echo "U24_STAGED $new; boot environment unchanged"
