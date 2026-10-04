#!/bin/sh
# Install into an existing, live-identified filesystem. No format/partition/raw write.
# Arguments must come from the recorded U26 inventory, never guessed defaults.
set -eu
device=${1:?device}; cid=${2:?CID}; start=${3:?start sector}; size=${4:?sector count}
uuid=${5:?filesystem UUID}; bundle=${6:?verified bundle directory}
case "$device" in /dev/mmcblk[0-9]p[0-9]*) ;; *) exit 2;; esac
name=${device##*/}
parent=${name%p*}
[ -b "$device" ]
[ "$(cat /sys/class/block/"$parent"/device/type)" = MMC ]
[ "$(cat /sys/class/block/"$parent"/device/cid)" = "$cid" ]
[ "$(cat /sys/class/block/"$name"/start)" = "$start" ]
[ "$(cat /sys/class/block/"$name"/size)" = "$size" ]
case "$(blkid "$device")" in *"UUID=\"$uuid\""*) ;; *) exit 1;; esac
[ "$(cat /proc/sys/kernel/tainted)" = 0 ]
[ "$(pidof boardctl | wc -w)" -eq 1 ]
for condition in 'amp_unmute.*out lo' 'amp_fault.*out hi' 'amp_power.*out lo' 'dab_power.*out lo'; do
    grep -Eq "ram-$condition" /sys/kernel/debug/gpio
done
if grep -q "$device " /proc/mounts; then echo 'Target already mounted'; exit 1; fi
(cd "$bundle" && sha256sum -c INSTALL-SHA256SUMS)
mkdir -p /mnt/u28a-install
mount -t ext4 -o rw,nosuid,nodev "$device" /mnt/u28a-install
finish() { sync; umount /mnt/u28a-install; }
trap finish EXIT
target=/mnt/u28a-install
# A versioned boot directory keeps partially copied sets out of boot paths.
build=$(sha256sum "$bundle/system/initramfs.cpio.gz")
build=${build%% *}
destination=$target/boot/u28a-$build
[ ! -e "$destination" ] || { echo 'Build directory already exists; inspect before retry'; exit 1; }
mkdir -p "$target/boot"
mkdir "$destination"
for file in zImage initramfs.cpio.gz board.dtb; do
    cp "$bundle/system/$file" "$destination/$file"
    expected=$(sha256sum "$bundle/system/$file"); expected=${expected%% *}
    echo "$expected  $destination/$file" | sha256sum -c -
done
apphash=$(sha256sum "$bundle/app/radio4g-ui"); apphash=${apphash%% *}
mkdir -p "$target/app/releases/$apphash"
cp "$bundle/app/radio4g-ui" "$target/app/releases/$apphash/radio4g-ui"
chmod 755 "$target/app/releases/$apphash/radio4g-ui"
cp "$bundle/app/SHA256SUMS" "$target/app/releases/$apphash/SHA256SUMS"
(cd "$target/app/releases/$apphash" && sha256sum -c SHA256SUMS)
[ ! -e "$target/app/current" ] && [ ! -L "$target/app/current" ]
ln -s "releases/$apphash" "$target/app/current"
cp -R "$bundle/licenses" "$target/app/licenses"
printf 'radio4g-u28a-v1\n' > "$target/radio4g-layout"
sync
echo "U28A_FILES_COPIED boot=/boot/u28a-$build uuid=$uuid app=$apphash"
# Caller must remount read-only and rehash before changing U-Boot.
