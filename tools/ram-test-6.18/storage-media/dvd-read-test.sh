#!/bin/sh
# Read-only filesystem and content check for a data DVD.
set -eu
device=${1:-/dev/sr0}
mountpoint=${2:-/mnt/dvd}

mkdir -p "$mountpoint"
grep -q " $mountpoint " /proc/mounts 2>/dev/null && {
    echo "$mountpoint is already mounted" >&2
    exit 1
}
optical-control status "$device"
fstype=
for candidate in udf iso9660; do
    if mount -t "$candidate" -o ro,nosuid,nodev,noexec "$device" "$mountpoint" 2>/dev/null; then
        fstype=$candidate
        break
    fi
done
[ -n "$fstype" ] || { echo "No readable UDF/ISO9660 filesystem" >&2; exit 1; }
cleanup() { umount "$mountpoint" 2>/dev/null || true; }
trap cleanup EXIT INT TERM HUP
echo "dvd_mount=ok filesystem=$fstype options=ro,nosuid,nodev,noexec"
mount | grep " $mountpoint "
find "$mountpoint" -maxdepth 2 -print | head -n 100
sample=$(find "$mountpoint" -type f -size +0c 2>/dev/null | head -n 1 || true)
if [ -n "$sample" ]; then
    echo "sample=$sample"
    dd if="$sample" of=/dev/null bs=64K count=16
else
    echo "sample=none"
fi
cleanup
trap - EXIT INT TERM HUP
echo "dvd_unmount=ok"
