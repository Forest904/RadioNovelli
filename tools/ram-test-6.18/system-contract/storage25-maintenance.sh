#!/bin/sh
# Runs only in the independent storage rescue. Each write phase is explicit.
set -eu
. /etc/storage25-delivery.conf

action=${1:-probe}
case "$action" in probe|backup|reshape|finish-p4|stage|restore) ;; *) exit 2 ;; esac
disk=/dev/mmcblk2
p4=${disk}p4
p10=${disk}p10
p4_uuid=436b6660-170a-4ad0-b345-cf950b83b59f
p10_uuid=0d52e73e-cf1f-43d0-a574-ae29aab6fb90
table_positions='0 81920 2181120 3231744 3250176 3264512 3270656'
changed='3270656 3264512 0'
network=/run/storage25-net
lock=/run/storage25-maintenance.lock
mounted=
work=
stage=
fail() { printf 'STORAGE25_ERROR %s\n' "$*" >&2; exit 1; }
matches() { printf '%s  %s\n' "$1" "$2" | sha256sum -c >/dev/null; }
close_mount() {
    [ -n "$mounted" ] || return 0
    if grep -Fq " $mounted ext4 rw," /proc/mounts; then
        sync && mount -o remount,ro "$mounted" || return 1
    fi
    umount "$mounted" || return 1
    mounted=
}
cleanup() {
    rc=$?
    trap - EXIT
    if [ -n "$stage" ] && [ -d "$stage" ]; then
        rm -rf -- "$stage" || rc=1
    fi
    if ! close_mount; then rc=1; echo STORAGE25_UNMOUNT_FAILED; fi
    if [ -n "$work" ]; then rm -rf -- "$work"; fi
    rmdir "$lock" || rc=1
    echo "STORAGE25_RESULT phase=$action rc=$rc"
    exit "$rc"
}
grep -q 'RADIO4G_STORAGE_RESCUE_RAM_ONLY' /init || fail "independent rescue required"
if grep -q 'radio4g.uuid=' /proc/cmdline || grep -q '^/dev/mmcblk' /proc/mounts || pidof radio4g-ui; then
    fail "eMMC must be unmounted and the UI idle"
fi
[ "$(cat /proc/sys/kernel/tainted)" = 0 ] || fail "tainted kernel"
[ "$(cat /sys/class/block/mmcblk2/device/cid)" = "$CID" ] || fail "eMMC CID mismatch"
[ "$(cat /sys/class/block/mmcblk2/size)" = 15269888 ] || fail "eMMC size mismatch"
[ "$(cat /sys/class/block/mmcblk2/queue/logical_block_size)" = 512 ] || fail "sector size mismatch"
[ "$(cat /sys/class/block/mmcblk2boot0/force_ro)" = 1 ] || fail "boot0 writable"
[ "$(cat /sys/class/block/mmcblk2boot1/force_ro)" = 1 ] || fail "boot1 writable"
mkdir "$lock" || fail "maintenance lock busy"
trap cleanup EXIT
trap 'exit 1' HUP INT TERM
umask 077
work=$(mktemp -d /tmp/storage25.XXXXXXXX)
read -r origin < "$network/origin"
printf '%s\n' "$origin" | grep -Eq '^https://[0-9]{1,3}(\.[0-9]{1,3}){3}:[0-9]{1,5}$' || fail "bench HTTPS origin required"

https() {
    curl --disable --proto '=https' --noproxy '*' --fail --silent --show-error \
        --cacert "$network/ca.pem" --cert "$network/client.pem" --key "$network/client.key" \
        --connect-timeout 10 --max-time 1800 "$@"
}
get() { https --output "$2" "$origin/$1"; }
put() {
    hash=$(sha256sum "$2"); hash=${hash%% *}
    https --header "X-Content-SHA256: $hash" --upload-file "$2" "$origin/backup/$1"
}
[ "$(https "$origin/health")" = radio4g-storage25 ] || fail "incorrect bench endpoint"
sector_name() { printf 'partition-lba-%08d.bin' "$1"; }
read_table() {
    for lba in $table_positions; do
        dd if="$disk" of="$work/captured-$lba" bs=512 count=1 skip="$lba" 2>/dev/null
        [ "$(wc -c < "$work/captured-$lba")" -eq 512 ] || fail "short table sector"
    done
    cat "$work/captured-0" "$work/captured-81920" "$work/captured-2181120" \
        "$work/captured-3231744" "$work/captured-3250176" "$work/captured-3264512" \
        "$work/captured-3270656" > "$work/observed-table"
}
check_geometry() {
    [ "$(cat /sys/class/block/mmcblk2p10/start)" = 3272704 ] &&
        [ "$(cat /sys/class/block/mmcblk2p10/size)" = "$1" ] &&
        [ "$(cat /sys/class/block/mmcblk2p4/start)" = "$2" ] &&
        [ "$(cat /sys/class/block/mmcblk2p4/size)" = "$3" ] || fail "partition geometry mismatch"
}
check_p10_uuid() { blkid "$p10" | grep -Fq "UUID=\"$p10_uuid\""; }
check_p4_uuid() { blkid "$p4" | grep -Fq "UUID=\"$p4_uuid\""; }
read_table
verify_old() {
    matches "$OLD_TABLE" "$work/observed-table"
    check_geometry 4194304 7475200 7405568
    check_p10_uuid
    check_p4_uuid
}
verify_new_table() {
    matches "$NEW_TABLE" "$work/observed-table"
    check_geometry 5242880 8523776 6356992
}
artifact() {
    get "artifacts/$1" "$work/$1"
    hash=$(artifact_hashes | awk -v file="$1" '$2 == file { print $1 }')
    [ "${#hash}" -eq 64 ] && matches "$hash" "$work/$1" || fail "artifact digest mismatch: $1"
}
receipt() {
    get receipt "$work/receipt"
    table_hash=$(awk '$2=="table" {print $1}' "$work/receipt")
    p10_hash=$(awk '$2=="p10" {print $1}' "$work/receipt")
    [ "$table_hash" = "$OLD_TABLE" ] || fail "backup table receipt mismatch"
    printf '%s\n' "$p10_hash" | grep -Eq '^[0-9a-f]{64}$' || fail "invalid p10 receipt"
}
verify_discardable_p4() {
    mount -t ext4 -o ro,noload,nosuid,nodev,noexec "$p4" /data
    mounted=/data
    find /data > "$work/p4-paths"
    while IFS= read -r path; do
        [ ! -L "$path" ] || fail "unexpected p4 link: $path"
        case "$path" in
            /data|/data/lost+found|/data/radio4g|/data/radio4g/v1|/data/radio4g/v1/camera|/data/radio4g/v1/camera-orientation|/data/radio4g/v1/microphone)
                [ -d "$path" ] || fail "p4 data directory mismatch: $path" ;;
            /data/radio4g/v1/.storage-check-20261019)
                [ -f "$path" ] && matches 897cd0b574e0c56df7d59e4b4df8debb47ea6bc5658618e46bd0a51eabed026b "$path" ||
                    fail "unexpected historical p4 marker"
                cp "$path" /run/storage25-p4-marker ;;
            /data/radio4g/v1/camera/*)
                relative=${path#/data/radio4g/v1/camera/}
                if printf '%s\n' "$relative" | grep -Eq '^([0-9]{8}|\.[0-9]{8}\.(tmp|deleted))$'; then
                    [ -d "$path" ] || fail "unexpected p4 photo directory: $path"
                elif printf '%s\n' "$relative" | grep -Eq '^([0-9]{8}|\.[0-9]{8}\.(tmp|deleted))/(raw\.uyvy|first\.uyvy|thumb\.rgb565|record)$'; then
                    [ -f "$path" ] || fail "unexpected p4 photo file: $path"
                else
                    fail "unexpected p4 photo entry: $path"
                fi ;;
            /data/radio4g/v1/camera-orientation/*)
                [ -f "$path" ] && printf '%s\n' "${path##*/}" | grep -Eq '^[0-9]{8}(\.tmp)?$' ||
                    fail "unexpected p4 photo orientation: $path" ;;
            /data/radio4g/v1/microphone/*)
                [ -f "$path" ] || fail "unexpected p4 microphone entry: $path"
                case "${path#/data/radio4g/v1/microphone/}" in
                    */*) fail "unexpected p4 microphone subdirectory: $path" ;;
                    m[0-9]*.wav|m[0-9]*.wav.sha256|m[0-9]*.wav.txt|m[0-9]*.wav.tmp|m[0-9]*.wav.sha256.tmp|m[0-9]*.wav.txt.tmp) ;;
                    *) fail "unexpected p4 microphone file: $path" ;;
                esac ;;
            *) fail "unexpected p4 data: $path" ;;
        esac
    done < "$work/p4-paths"
    close_mount
}
prepare_caches() {
    cache_dir=/persist/radio4g-data/v1
    [ ! -e "$cache_dir" ] || [ "$(readlink -f "$cache_dir")" = "$cache_dir" ] ||
        fail "unexpected cache directory"
    mkdir -p "$work/caches"
    for name in fm-catalog.v1 dab-catalog.v1; do
        if [ -e "$cache_dir/.$name.tmp" ] || [ -e "$cache_dir/.$name.previous.tmp" ]; then
            fail "pending station cache transaction: $name"
        fi
        for file in "$name" "$name.previous"; do
            if [ -e "$cache_dir/$file" ] || [ -L "$cache_dir/$file" ]; then
                storage25-cache "$cache_dir/$file" "$work/caches/$file"
            fi
        done
    done
}
publish_caches() {
    for file in "$work"/caches/*; do
        [ -f "$file" ] || continue
        temp=$(mktemp "$cache_dir/.storage25.XXXXXXXX")
        cat "$file" > "$temp"
        cmp "$file" "$temp"
        sync
        mv -Tf "$temp" "$cache_dir/${file##*/}"
        cmp "$file" "$cache_dir/${file##*/}"
    done
}
create_p4() {
    /usr/bin/mke2fs -t ext4 -F -U "$p4_uuid" -L data -E lazy_itable_init=0,lazy_journal_init=0 "$p4"
    check_p4_uuid
    /usr/bin/e2fsck -f -n "$p4"
    mount -t ext4 -o rw,nosuid,nodev,noexec "$p4" /data
    mounted=/data
    mkdir -p -m 0700 /data/radio4g/v1/camera /data/radio4g/v1/microphone
    if [ -f /run/storage25-p4-marker ]; then
        cp /run/storage25-p4-marker /data/radio4g/v1/.storage-check-20261019
        matches 897cd0b574e0c56df7d59e4b4df8debb47ea6bc5658618e46bd0a51eabed026b /data/radio4g/v1/.storage-check-20261019
    fi
    close_mount
}
write_table() {
    prefix=$1
    for lba in $changed; do
        [ "$(wc -c < "$work/$prefix-$lba.bin")" -eq 512 ] || fail "invalid table sector"
        dd if="$work/$prefix-$lba.bin" of="$disk" bs=512 count=1 seek="$lba" conv=notrunc
    done
    sync
    storage25-reread
    read_table
}
mkdir -p /data /persist

case "$action" in
probe)
    sha256sum "$work/observed-table"
    cat /proc/partitions
    blkid "$p4" "$p10"
    df -k /tmp
    ;;
backup)
    verify_old
    for lba in $table_positions; do
        put "$(sector_name "$lba")" "$work/captured-$lba"
    done
    for n in $(seq 0 31); do
        name=$(printf 'p10-%02d.bin' "$n")
        dd if="$p10" of="$work/$name" bs=1048576 skip="$((n * 64))" count=64 2>/dev/null
        [ "$(wc -c < "$work/$name")" -eq 67108864 ] || fail "short backup part"
        put "$name" "$work/$name"
        rm "$work/$name"
        echo "STORAGE25_BACKUP_PART $name"
    done
    receipt
    matches "$p10_hash" "$p10"
    echo "STORAGE25_BACKUP_VERIFIED sha256=$p10_hash"
    ;;
reshape)
    [ "${2:-}" = discard-test-media ] || fail "explicit p4 test media disposition required"
    verify_old
    receipt
    verify_discardable_p4
    mount -t ext4 -o ro,noload,nosuid,nodev /dev/mmcblk2p10 /persist
    mounted=/persist
    prepare_caches
    close_mount
    matches "$p10_hash" "$p10" || fail "p10 differs from verified backup"
    /usr/bin/e2fsck -f -n "$p10"
    for lba in $changed; do artifact "table-after-$lba.bin"; done
    write_table table-after
    verify_new_table
    check_p10_uuid
    rc=0
    /usr/bin/e2fsck -f -p "$p10" || rc=$?
    [ "$rc" -le 1 ] || fail "p10 check failed: $rc"
    /usr/bin/resize2fs "$p10"
    /usr/bin/e2fsck -f -n "$p10"
    create_p4
    echo STORAGE25_NEW_GEOMETRY_READY
    ;;
finish-p4)
    [ "${2:-}" = discard-test-media ] || fail "explicit p4 test media disposition required"
    verify_new_table
    receipt
    check_p10_uuid
    [ "$(/usr/bin/dumpe2fs -h "$p10" 2>/dev/null | awk '$1 == "Block" && $2 == "count:" {print $3}')" = 2621440 ] ||
        fail "p10 growth incomplete"
    /usr/bin/e2fsck -f -n "$p10"
    if blkid "$p4" | grep -q 'UUID='; then
        fail "new p4 already has a filesystem"
    fi
    create_p4
    echo STORAGE25_NEW_GEOMETRY_READY
    ;;
stage)
    verify_new_table
    check_p10_uuid
    check_p4_uuid
    mount -t ext4 -o ro,noload,nosuid,nodev /dev/mmcblk2p10 /persist
    mounted=/persist
    [ "$(cat /persist/radio4g-layout)" = radio4g-u28a-v2-2gib ] || fail "old geometry marker required"
    [ "$(df -k /persist | awk 'END {print $4}')" -ge "$STAGING_MIN_KIB" ] ||
        fail "insufficient p10 space for the slot pair and next update"
    prepare_caches
    for slot in "$FALLBACK_SLOT" "$VIDEO_SLOT"; do
        [ ! -e "/persist/bundles/$slot" ] && [ ! -L "/persist/bundles/$slot" ] ||
            fail "slot already present: $slot"
    done
    for name in fallback.tar.gz video.tar.gz video-runtime.squashfs; do artifact "$name"; done
    close_mount
    mount -t ext4 -o rw,nosuid,nodev /dev/mmcblk2p10 /persist
    mounted=/persist
    dir=/persist/bundles
    [ -d "$dir" ] && [ ! -L "$dir" ] || fail "invalid bundles directory"
    stage=$(mktemp -d "$dir/.storage25.XXXXXXXX")
    for role in fallback video; do
        case "$role" in
            fallback)
                slot=$FALLBACK_SLOT app=$FALLBACK_APP_SHA kernel=$FALLBACK_KERNEL_SHA \
                    dtb=$FALLBACK_DTB_SHA init=$FALLBACK_INIT_SHA runtime=$FALLBACK_RUNTIME_SHA ;;
            video)
                slot=$VIDEO_SLOT app=$VIDEO_APP_SHA kernel=$VIDEO_KERNEL_SHA \
                    dtb=$VIDEO_DTB_SHA init=$VIDEO_INIT_SHA runtime=$VIDEO_RUNTIME_SHA ;;
        esac
        unpack="$work/$role"
        mkdir "$unpack"
        gzip -dc "$work/$role.tar.gz" | tar -xf - -C "$unpack"
        (cd "$unpack" && sha256sum -c SHA256SUMS)
        matches "$app" "$unpack/app/radio4g-ui"
        matches "$kernel" "$unpack/boot/zImage"
        matches "$dtb" "$unpack/boot/board.dtb"
        matches "$init" "$unpack/boot/initramfs.cpio.gz"
        new="$stage/$slot"
        mkdir -p "$new/boot" "$new/browser" "$new/app/releases/$app"
        for name in zImage board.dtb; do
            cmp "$unpack/boot/$name" "$dir/$OLD_SLOT/boot/$name"
            ln "$dir/$OLD_SLOT/boot/$name" "$new/boot/$name"
        done
        cp "$unpack/release-manifest.json" "$new/"
        cp "$unpack/boot/initramfs.cpio.gz" "$new/boot/"
        cp "$unpack/app/radio4g-ui" "$new/app/releases/$app/"
        chmod 755 "$new/app/releases/$app/radio4g-ui"
        printf '%s  radio4g-ui\n' "$app" > "$new/app/releases/$app/SHA256SUMS"
        ln -s "releases/$app" "$new/app/current"
        ln -s "releases/$app" "$new/app/previous"
        if [ "$role" = fallback ]; then
            matches "$runtime" "$dir/$OLD_SLOT/browser/runtime.squashfs"
            ln "$dir/$OLD_SLOT/browser/runtime.squashfs" "$new/browser/runtime.squashfs"
        else
            cp "$work/video-runtime.squashfs" "$new/browser/runtime.squashfs"
        fi
        matches "$runtime" "$new/browser/runtime.squashfs"
        matches "$app" "$new/app/current/radio4g-ui"
        matches "$init" "$new/boot/initramfs.cpio.gz"
    done
    sync
    mv -T "$stage/$FALLBACK_SLOT" "$dir/$FALLBACK_SLOT"
    mv -T "$stage/$VIDEO_SLOT" "$dir/$VIDEO_SLOT"
    rmdir "$stage"
    stage=
    publish_caches
    sync
    marker_tmp=$(mktemp /persist/.radio4g-layout.XXXXXXXX)
    printf '%s\n' "$LAYOUT_MARKER" > "$marker_tmp"
    chmod 644 "$marker_tmp"
    mv -Tf "$marker_tmp" /persist/radio4g-layout
    sync
    df -k /persist
    close_mount
    echo "STORAGE25_PAIR_READY video=$VIDEO_SLOT fallback=$FALLBACK_SLOT"
    ;;
restore)
    [ "${2:-}" = restore-original-p10 ] || fail "explicit original p10 restore required"
    receipt
    for lba in $table_positions; do
        name=$(sector_name "$lba")
        get "backup/$name" "$work/table-before-$lba.bin"
        hash=$(awk -v file="$name" '$2 == file { print $1 }' "$work/receipt")
        matches "$hash" "$work/table-before-$lba.bin"
        if ! cmp -s "$work/captured-$lba" "$work/table-before-$lba.bin"; then
            case " $changed " in *" $lba "*) ;; *) fail "unrelated sector changed" ;; esac
            artifact "table-after-$lba.bin"
            cmp "$work/captured-$lba" "$work/table-after-$lba.bin"
        fi
    done
    write_table table-before
    matches "$OLD_TABLE" "$work/observed-table"
    check_geometry 4194304 7475200 7405568
    for n in $(seq 0 31); do
        name=$(printf 'p10-%02d.bin' "$n")
        get "backup/$name" "$work/$name"
        hash=$(awk -v file="$name" '$2 == file { print $1 }' "$work/receipt")
        [ "$(wc -c < "$work/$name")" -eq 67108864 ] || fail "restore part length mismatch"
        matches "$hash" "$work/$name"
        dd if="$work/$name" of="$p10" bs=1048576 seek="$((n * 64))" conv=notrunc
        rm "$work/$name"
        echo "STORAGE25_RESTORED_PART $name"
    done
    sync
    matches "$p10_hash" "$p10" && check_p10_uuid || fail "p10 restore readback mismatch"
    /usr/bin/e2fsck -f -n "$p10"
    create_p4
    echo STORAGE25_ORIGINAL_LAYOUT_RESTORED
    ;;
esac
