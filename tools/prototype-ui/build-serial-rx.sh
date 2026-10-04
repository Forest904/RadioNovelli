#!/usr/bin/env bash
# Build an isolated, static BusyBox XMODEM receiver from the retained source archive.
set -euo pipefail
archive=${1:?BusyBox source archive}
work=${2:?new build directory}
mkdir -p "$work"
tar -xf "$archive" -C "$work"
cd "$work/busybox-1.37.0"
make allnoconfig >/dev/null
sed -i 's/# CONFIG_RX is not set/CONFIG_RX=y/; s/# CONFIG_STATIC is not set/CONFIG_STATIC=y/; s/# CONFIG_LFS is not set/CONFIG_LFS=y/' .config
make oldconfig </dev/null >/dev/null
make -j8 CROSS_COMPILE=arm-linux-gnueabihf- >/dev/null
cp busybox "$work/radio4g-rx"
cp LICENSE "$work/BusyBox-LICENSE.txt"
sha256sum "$archive" "$work/radio4g-rx"
