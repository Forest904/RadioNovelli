#!/bin/sh
# Read-only observations, no mount, radio playback, GPIO writes or credentials.
set -eu
echo V1_OBSERVATIONS_BEGIN
uname -r
cat /proc/cmdline
[ "$(cat /sys/class/block/mmcblk2/device/cid)" = 150100384753443452137c5b58e83400 ]
[ "$(cat /sys/class/block/mmcblk2p4/start)" = 3997696 ]
[ "$(cat /sys/class/block/mmcblk2p4/size)" = 10883072 ]
blkid /dev/mmcblk2p4 | grep -F 'UUID="2050957e-f703-4505-9f4c-41047bf8f2c6"'
cat /proc/mounts
echo "V1_TAINTED $(cat /proc/sys/kernel/tainted)"
root=$(cat /run/radio4g-app-root)
case "$root" in /persist/bundles/p4-*/app) ;; *) exit 1;; esac
"$root/current/radio4g-ui" --device-identity
radio4g-camera --device-identity
radio4g-microphone --device-identity
"$root/current/radio4g-ui" --storage-check
for device in /sys/bus/usb/devices/*; do
    [ -r "$device/idVendor" ] || continue
    echo "V1_USB ${device##*/} $(cat "$device/idVendor"):$(cat "$device/idProduct")"
done
for disk in /sys/class/block/sd*; do
    [ -e "$disk" ] || continue
    echo "V1_SD ${disk##*/} path=$(readlink -f "$disk") sectors=$(cat "$disk/size") ro=$(cat "$disk/ro")"
done
for root in /data/radio4g/v1/camera /data/radio4g/v1/microphone; do
    [ ! -d "$root" ] || find "$root" -type f -exec sha256sum '{}' \;
done
grep -E 'ram-(amp_|dab_|dvd)' /sys/kernel/debug/gpio || :
for rtc in /sys/class/rtc/rtc*; do
    [ ! -r "$rtc/date" ] || { cat "$rtc/date" "$rtc/time"; }
done
date -u
echo 'V1_OBSERVATIONS_END functional_gates=not_inferred'
