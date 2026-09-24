#!/bin/sh
set -eu

reader_usb=
reader_node=

show_mmc() {
    echo "--- native MMC/SD devices (never mounted) ---"
    for card in /sys/bus/mmc/devices/*; do
        [ -e "$card" ] || continue
        name=${card##*/}
        printf '%s type=%s name=%s manfid=%s oemid=%s serial=%s capacity_sectors=' \
            "$name" "$(cat "$card/type" 2>/dev/null || echo unknown)" \
            "$(cat "$card/name" 2>/dev/null || echo unknown)" \
            "$(cat "$card/manfid" 2>/dev/null || echo unknown)" \
            "$(cat "$card/oemid" 2>/dev/null || echo unknown)" \
            "$(cat "$card/serial" 2>/dev/null || echo unknown)"
        block=$(find "$card/block" -mindepth 1 -maxdepth 1 -type d 2>/dev/null | head -n 1 || true)
        [ -n "$block" ] && cat "$block/size" || echo 0
        [ -r "$card/cid" ] && echo "  cid=$(cat "$card/cid")"
        [ -r "$card/csd" ] && echo "  csd=$(cat "$card/csd")"
    done
}

reader_disk() {
    for disk in /sys/class/block/sd*; do
        [ -e "$disk" ] || continue
        case ${disk##*/} in *[0-9]) continue ;; esac
        path=$(readlink -f "$disk")
        case "$path" in *"/$reader_node/"*) printf '%s\n' "${disk##*/}" ;; esac
    done
}

echo "=== microSD probe (read-only) ==="
uname -a
cat /proc/cmdline
echo "--- mounts before probe ---"
cat /proc/mounts
if grep -Eq ' (/dev/)?mmcblk|/dev/mmcblk' /proc/mounts; then
    echo "ERROR: native MMC/eMMC is mounted" >&2
    exit 1
fi
show_mmc

echo "--- USB reader identity/topology ---"
for candidate in /sys/bus/usb/devices/*; do
    [ -r "$candidate/idVendor" ] || continue
    [ "$(cat "$candidate/idVendor"):$(cat "$candidate/idProduct")" = 0424:2240 ] || continue
    [ -z "$reader_usb" ] || { echo "ERROR: multiple 0424:2240 readers" >&2; exit 1; }
    reader_usb=$candidate
done
[ -n "$reader_usb" ] || { echo "ERROR: USB2244 reader absent" >&2; exit 1; }
reader_node=${reader_usb##*/}
case "$reader_node" in *-1.4) ;; *) echo "ERROR: reader is not on U13 downstream port 4: $reader_node" >&2; exit 1 ;; esac
case $(readlink -f "$reader_usb") in *'/2184200.usb/'*) ;; *) echo "ERROR: reader is not below observed USB controller 2184200.usb" >&2; exit 1 ;; esac
reader_hub=${reader_usb%.*}
[ "$(cat "$reader_hub/idVendor" 2>/dev/null):$(cat "$reader_hub/idProduct" 2>/dev/null)" = 0424:2514 ] || {
    echo "ERROR: reader parent is not U13 USB2514B" >&2
    exit 1
}
vid=$(cat "$reader_usb/idVendor")
pid=$(cat "$reader_usb/idProduct")
[ "$vid:$pid" = 0424:2240 ] || { echo "ERROR: unexpected reader $vid:$pid" >&2; exit 1; }
printf 'controller=2184200.usb hub=%s reader-node=%s id=%s:%s manufacturer=%s product=%s serial=%s\n' \
    "${reader_hub##*/}" "$reader_node" "$vid" "$pid" \
    "$(cat "$reader_usb/manufacturer" 2>/dev/null || echo unknown)" \
    "$(cat "$reader_usb/product" 2>/dev/null || echo unknown)" \
    "$(cat "$reader_usb/serial" 2>/dev/null || echo unknown)"

disk=$(reader_disk)
[ -n "$disk" ] || { echo "ERROR: reader SCSI disk absent" >&2; exit 1; }
[ "$(printf '%s\n' "$disk" | wc -l)" -eq 1 ] || { echo "ERROR: ambiguous reader disks: $disk" >&2; exit 1; }
sys=/sys/class/block/$disk
dev=/dev/$disk
[ "$(cat "$sys/removable")" = 1 ] || { echo "ERROR: $dev is not removable" >&2; exit 1; }
case $(readlink -f "$sys") in *"/$reader_node/"*) ;; *) echo "ERROR: $dev topology changed" >&2; exit 1 ;; esac

# A rescan changes kernel state only.  Set the disk read-only immediately
# afterwards and before reading partition or filesystem metadata.
echo 1 > "$sys/device/rescan"
sleep 1
block-readonly "$dev"
sectors=$(cat "$sys/size")
vendor=$(cat "$sys/device/vendor" 2>/dev/null || echo unknown)
model=$(cat "$sys/device/model" 2>/dev/null || echo unknown)
rev=$(cat "$sys/device/rev" 2>/dev/null || echo unknown)
printf 'reader-disk=%s removable=1 sectors=%s bytes=%s scsi-vendor=%s scsi-model=%s scsi-rev=%s\n' \
    "$dev" "$sectors" "$(awk -v s="$sectors" 'BEGIN { printf "%.0f", s * 512 }')" \
    "$vendor" "$model" "$rev"

if [ "$sectors" -eq 0 ]; then
    echo "MICROSD_STATE absent"
else
    echo "MICROSD_STATE present"
    echo "--- partition table ---"
    fdisk -l "$dev"
    echo "--- block nodes and filesystems ---"
    for node in "$sys" "$sys"/${disk}*; do
        [ -e "$node" ] || continue
        name=${node##*/}
        case "$name" in "$disk") ;; "$disk"[0-9]*) block-readonly "/dev/$name" ;; *) continue ;; esac
        printf '%s start=%s sectors=%s ' "/dev/$name" \
            "$(cat "$node/start" 2>/dev/null || echo 0)" "$(cat "$node/size")"
        blkid "/dev/$name" || true
    done
fi
echo "tainted=$(cat /proc/sys/kernel/tainted)"
