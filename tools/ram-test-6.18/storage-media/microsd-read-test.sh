#!/bin/sh
set -eu

[ "$#" -eq 1 ] || [ "$#" -eq 2 ] || {
    echo "usage: microsd-read-test.sh RELATIVE_FILE [EXPECTED_SHA256]" >&2
    exit 2
}
relative=$1
expected=${2:-}
case "$relative" in ''|/*|../*|*/../*|*/..) echo "ERROR: unsafe relative path" >&2; exit 2 ;; esac

mountpoint=/mnt/microsd
mounted=0
cleanup() {
    if [ "$mounted" -eq 1 ]; then
        umount "$mountpoint" || { echo "ERROR: microSD unmount failed" >&2; exit 1; }
    fi
}
trap cleanup EXIT HUP INT TERM

detect_fstype() {
    device=$1
    type=$(blkid "$device" 2>/dev/null | sed -n 's/.* TYPE="\([^"]*\)".*/\1/p')
    [ -n "$type" ] && { printf '%s\n' "$type"; return; }

    # The BusyBox blkid in the audited rescue userspace prints labels and UUIDs
    # but not TYPE.  Fall back to fixed, documented on-disk signatures without
    # ever trying a writable or auto-detected mount.
    signature=$(dd if="$device" bs=1 skip=3 count=8 2>/dev/null)
    [ "$signature" = EXFAT ] && { echo exfat; return; }
    signature=$(dd if="$device" bs=1 skip=82 count=8 2>/dev/null)
    [ "$signature" = FAT32 ] && { echo vfat; return; }
    signature=$(dd if="$device" bs=1 skip=54 count=8 2>/dev/null)
    case "$signature" in FAT12|FAT16) echo vfat; return ;; esac
    magic=$(od -An -tx1 -j 1080 -N 2 "$device" 2>/dev/null | tr -d ' \n')
    [ "$magic" = 53ef ] && { echo ext4; return; }
    echo unknown
}

disk=
reader_node=
for candidate in /sys/bus/usb/devices/*; do
    [ -r "$candidate/idVendor" ] || continue
    [ "$(cat "$candidate/idVendor"):$(cat "$candidate/idProduct")" = 0424:2240 ] || continue
    [ -z "$reader_node" ] || { echo "ERROR: multiple USB2244 readers" >&2; exit 1; }
    reader_node=${candidate##*/}
done
[ -n "$reader_node" ] || { echo "ERROR: USB2244 reader not found" >&2; exit 1; }
for candidate in /sys/class/block/sd*; do
    [ -e "$candidate" ] || continue
    case ${candidate##*/} in *[0-9]) continue ;; esac
    case $(readlink -f "$candidate") in *"/$reader_node/"*) disk=${candidate##*/} ;; esac
done
[ -n "$disk" ] || { echo "ERROR: USB2244 disk not found" >&2; exit 1; }
case "$disk" in mmcblk*) echo "ERROR: refusing native MMC/eMMC" >&2; exit 1 ;; esac
block-readonly "/dev/$disk"
[ "$(cat "/sys/class/block/$disk/size")" -gt 0 ] || { echo "ERROR: no media" >&2; exit 1; }

partition=
partition_type=
for candidate in /sys/class/block/$disk/${disk}[0-9]*; do
    [ -e "$candidate" ] || continue
    candidate_name=${candidate##*/}
    candidate_type=$(detect_fstype "/dev/$candidate_name")
    case "$candidate_type" in vfat|exfat|ext2|ext3|ext4) ;; *) continue ;; esac
    [ -z "$partition" ] || { echo "ERROR: multiple readable filesystem partitions" >&2; exit 1; }
    partition=$candidate_name
    partition_type=$candidate_type
done
[ -n "$partition" ] || partition=$disk
device=/dev/$partition
block-readonly "$device"
fstype=${partition_type:-$(detect_fstype "$device")}
case "$fstype" in
    vfat|exfat) options=ro,nosuid,nodev,noexec,noatime ;;
    ext2|ext3|ext4) options=ro,noload,nosuid,nodev,noexec,noatime ;;
    *) echo "ERROR: unsupported or unknown filesystem '$fstype' on $device" >&2; exit 1 ;;
esac

mkdir -p "$mountpoint"
mount -t "$fstype" -o "$options" "$device" "$mountpoint"
mounted=1
awk -v m="$mountpoint" '$2 == m { n=split($4, a, ","); for (i=1; i<=n; i++) if (a[i] == "ro") ok=1 } END { exit !ok }' /proc/mounts || {
    echo "ERROR: mount is not read-only" >&2
    exit 1
}
target=$mountpoint/$relative
[ -f "$target" ] || {
    echo "ERROR: file not found: $relative" >&2
    echo "--- files available (depth <= 3) ---"
    find "$mountpoint" -maxdepth 3 -type f -print
    exit 1
}
size=$(wc -c < "$target")
hash1=$(sha256sum "$target" | awk '{print $1}')
hash2=$(sha256sum "$target" | awk '{print $1}')
[ "$hash1" = "$hash2" ] || { echo "ERROR: repeated hashes differ" >&2; exit 1; }
if [ -n "$expected" ] && [ "$hash1" != "$expected" ]; then
    echo "ERROR: expected $expected, observed $hash1" >&2
    exit 1
fi
printf 'MICROSD_READ_OK disk=%s partition=%s filesystem=%s mount=ro file=%s bytes=%s sha256=%s repeated=match\n' \
    "/dev/$disk" "$device" "$fstype" "$relative" "$size" "$hash1"
umount "$mountpoint"
mounted=0
echo "MICROSD_UNMOUNT_OK"
if grep -Fq " $mountpoint " /proc/mounts; then
    echo "ERROR: microSD mount remains" >&2
    exit 1
fi
echo "tainted=$(cat /proc/sys/kernel/tainted)"
