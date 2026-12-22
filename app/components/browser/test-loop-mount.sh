#!/usr/bin/env bash
# PC-only loop/squashfs smoke in a private mount namespace. Never uses the radio.
set -euo pipefail
SOURCE=$(cd -- "$(dirname -- "$0")" && pwd)
ROOT=/tmp/radio4g-browser
test "$(id -u)" = 0
test ! -e "$ROOT"
mkdir -p "$ROOT/source" "$ROOT/target"
trap 'umount "$ROOT/target" 2>/dev/null || :; rm -rf -- "$ROOT"' EXIT
printf 'browser loop fixture\n' > "$ROOT/source/payload"
mksquashfs "$ROOT/source" "$ROOT/runtime.squashfs" -noappend -quiet >/dev/null
cc -Wall -Wextra -Wpedantic -Werror -DROOT='"/tmp/radio4g-browser/target"' \
   "$SOURCE/loop-mount.c" -o "$ROOT/loop-helper"
unshare --mount --fork bash -c '
    set -euo pipefail
    mount --make-rprivate /
    /tmp/radio4g-browser/loop-helper /tmp/radio4g-browser/runtime.squashfs
    grep -q " /tmp/radio4g-browser/target squashfs ro," /proc/mounts
    test "$(cat /tmp/radio4g-browser/target/payload)" = "browser loop fixture"
    ! touch /tmp/radio4g-browser/target/should-not-write 2>/dev/null
    umount /tmp/radio4g-browser/target
    ! grep -q " /tmp/radio4g-browser/target " /proc/mounts
'
if losetup -j "$ROOT/runtime.squashfs" | grep -q .; then
    echo 'Loop device still attached after unmount' >&2
    exit 1
fi
echo 'PASS: verified-image loop helper mount is RO and autoclears on unmount (PC only)'
