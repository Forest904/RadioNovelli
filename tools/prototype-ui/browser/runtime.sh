#!/bin/sh
# Optional browser runtime only. Does not remount or write application storage.
set -eu
root=/opt/radio4g-browser
case "${1:-}" in
start)
    if grep -q " $root squashfs ro," /proc/mounts; then exit 0; fi
    radio4g-browser-launch --idle
    image=$(cat /run/radio4g-browser-image)
    case "$image" in /persist/bundles/p4-*/browser/runtime.squashfs|/tmp/radio4g-browser/runtime.squashfs) ;; *) exit 1;; esac
    case "$image" in *..*|*' '*|*'\'* ) exit 1;; esac
    [ -f "$image" ] && [ ! -L "$image" ]
    hash=$(cat /etc/radio4g-browser.sha256)
    [ "${#hash}" -eq 64 ]
    case "$hash" in *[!a-f0-9]*) exit 1;; esac
    echo "$hash  $image" | sha256sum -c -
    mkdir -p "$root"
    radio4g-browser-loop "$image"
    grep -q " $root squashfs ro," /proc/mounts
    ;;
stop)
    radio4g-browser-launch --idle
    device=$(awk -v root="$root" '$2 == root { print $1 }' /proc/mounts)
    if [ -n "$device" ]; then
        case "$device" in /dev/loop[0-9]*) ;; *) exit 1;; esac
        number=${device#/dev/loop}
        case "$number" in ''|*[!0-9]*) exit 1;; esac
        umount "$root"
        # AUTOCLEAR is set by the loop helper. A remaining backing file means
        # another reference still owns it; do not claim storage release.
        [ ! -e "/sys/class/block/loop$number/loop/backing_file" ] || exit 1
    fi
    ! grep -q " $root " /proc/mounts
    echo 'BROWSER_RUNTIME_RELEASE confirmed=1'
    ;;
*) exit 2;;
esac
