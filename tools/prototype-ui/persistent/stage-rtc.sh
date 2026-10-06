#!/bin/sh
# Stage a separate boot directory on the already identified p10. No boot switch.
set -eu
cid=${1:?observed CID required}
uuid=${2:?observed UUID required}
start=${3:?observed start required}
size=${4:?observed size required}
old=/persist/boot/u28a-7817a7486963187497a97ce3be08aaf1b200069c7073247922fd553001a3ec31
new=/persist/boot/rtc-e5476c7bb34261ea
[ "$(cat /sys/class/block/mmcblk2/device/cid)" = "$cid" ]
[ "$(cat /sys/class/block/mmcblk2p10/start)" = "$start" ]
[ "$(cat /sys/class/block/mmcblk2p10/size)" = "$size" ]
case "$(blkid /dev/mmcblk2p10)" in *"UUID=\"$uuid\""*) ;; *) exit 1;; esac
grep -q '^/dev/mmcblk2p10 /persist ext4 ro,' /proc/mounts
[ "$(cat /persist/radio4g-layout)" = radio4g-u28a-v1 ]
[ ! -e "$new" ]
radio4g-app stop
echo '766b72f1b7d2858c7fcbe483205ef3ad40524f7e1ee05b6ba39dd4c939d4ea0d  '"$old/zImage" | sha256sum -c -
echo '2cd613c87928c3ac28d5fb6b61e6a038c843b12220f8f20d438f52666037a47b  '"$old/board.dtb" | sha256sum -c -
echo '7817a7486963187497a97ce3be08aaf1b200069c7073247922fd553001a3ec31  '"$old/initramfs.cpio.gz" | sha256sum -c -
echo 'e5476c7bb34261ea1286e6dc144d155e40de0ac3e4d5a9dd97b50dc643e58d92  /tmp/rtc-zImage' | sha256sum -c -
echo '196dcfd22012946839b132e701fdde6f23b36d3c5ee52ad56b73bcef81fa6547  /tmp/rtc-board.dtb' | sha256sum -c -
mount -o remount,rw /persist
finish() { sync; mount -o remount,ro /persist; }
trap finish EXIT
mkdir "$new"
cp /tmp/rtc-zImage "$new/zImage"
cp /tmp/rtc-board.dtb "$new/board.dtb"
cp "$old/initramfs.cpio.gz" "$new/initramfs.cpio.gz"
finish
trap - EXIT
echo 'e5476c7bb34261ea1286e6dc144d155e40de0ac3e4d5a9dd97b50dc643e58d92  '"$new/zImage" | sha256sum -c -
echo '196dcfd22012946839b132e701fdde6f23b36d3c5ee52ad56b73bcef81fa6547  '"$new/board.dtb" | sha256sum -c -
echo '7817a7486963187497a97ce3be08aaf1b200069c7073247922fd553001a3ec31  '"$new/initramfs.cpio.gz" | sha256sum -c -
echo "RTC_STAGED $new; old boot and app preserved, no environment change"
