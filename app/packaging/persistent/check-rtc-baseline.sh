#!/bin/bash
# Rebuild the original config from the current source before accepting RTC build.
set -euo pipefail
HERE=$(cd -- "$(dirname -- "$0")" && pwd)
REPO=$(cd "$HERE/../../.." && pwd)
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
OUT=$WORK/build-u28a-rtc-control
mkdir -p "$OUT"
cp "$REPO/firmware/ram-test-6.18/artifacts-ram13q-bluetooth-bondable/kernel.config" "$OUT/.config"
export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-
export KBUILD_BUILD_USER=research KBUILD_BUILD_HOST=radionovelli
export KBUILD_BUILD_TIMESTAMP='2026-09-16 00:00:00 +0000' KBUILD_BUILD_VERSION=1
make -C "$WORK/linux-u28a-rtc" O="$OUT" olddefconfig
make -C "$WORK/linux-u28a-rtc" O="$OUT" -j"${JOBS:-8}" zImage modules
echo '766b72f1b7d2858c7fcbe483205ef3ad40524f7e1ee05b6ba39dd4c939d4ea0d  '"$OUT/arch/arm/boot/zImage" | sha256sum -c -
