#!/bin/sh
# Only an explicitly supplied UUID enables persistent storage. RAM stays mount-free.
set -eu
uuid=
for arg in $(cat /proc/cmdline); do
    case "$arg" in radio4g.uuid=*) uuid=${arg#*=};; esac
done
[ -n "$uuid" ] || { echo 'U28A_RESCUE no persistent UUID requested'; exit 0; }
case "$uuid" in *[!a-fA-F0-9-]*) exit 1;; esac
device=
for candidate in /dev/mmcblk[0-9]p[0-9]*; do
    [ -b "$candidate" ] || continue
    case "$(blkid "$candidate")" in
        *"UUID=\"$uuid\""*) [ -z "$device" ] || { echo 'Ambiguous UUID'; exit 1; }; device=$candidate;;
    esac
done
[ -n "$device" ] || { echo 'Persistent UUID not found'; exit 1; }
[ -b "$device" ] || exit 1
mkdir -p /persist
mount -t ext4 -o ro,nosuid,nodev "$device" /persist
[ "$(cat /persist/radio4g-layout)" = radio4g-u28a-v1 ] || { umount /persist; exit 1; }
echo "U28A_STORAGE $device read-only"
if [ -x /usr/bin/radio4g-media-mount ]; then
    radio4g-media-mount || echo 'RADIO4G_MEDIA_P4 unavailable: media features disabled'
fi
radio4g-app start
