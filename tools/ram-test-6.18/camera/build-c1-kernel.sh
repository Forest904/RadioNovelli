#!/bin/bash
# Offline kernel/module build only. No eMMC, U-Boot or serial operations.
set -euo pipefail
HERE=$(cd -- "$(dirname -- "$0")" && pwd)
REPO=$(cd -- "$HERE/../../.." && pwd)
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
SRC=${C1_SOURCE:-$WORK/linux-c1}
OUT=${C1_BUILD:-$WORK/build-c1}
BASE=$REPO/firmware/ui-prototype/evidence-u27/bundle-r16/system
CAMERA=$REPO/firmware/ram-test-6.18/artifacts-ram24-camera-href
test -d "$WORK/linux-u28a-rtc"
test -f "$BASE/kernel.config"
test -f "$CAMERA/kernel.config"
test ! -e "$SRC"
test ! -e "$OUT"
cp -a --reflink=auto "$WORK/linux-u28a-rtc" "$SRC"
python3 "$HERE/patch-ov5640.py" "$SRC"
python3 "$HERE/patch-camera-audit.py" "$SRC"
python3 "$HERE/patch-csi-href-fixed.py" "$SRC"
mkdir -p "$OUT"
python3 "$HERE/merge-c1-config.py" --camera "$CAMERA/kernel.config" \
    --rtc "$BASE/kernel.config" --output "$OUT/.config"
export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-
export KBUILD_BUILD_USER=research KBUILD_BUILD_HOST=radionovelli
export KBUILD_BUILD_TIMESTAMP='2026-09-16 00:00:00 +0000' KBUILD_BUILD_VERSION=1
make -C "$SRC" O="$OUT" olddefconfig
python3 "$HERE/verify-c1-config.py" "$CAMERA/kernel.config" \
    "$BASE/kernel.config" "$OUT/.config"
make -C "$SRC" O="$OUT" -j"${JOBS:-12}" zImage modules
grep -a -q 'CSI_HREF_FIXED expected=' "$OUT/vmlinux"
test -s "$OUT/drivers/media/i2c/ov5640.ko"
sha256sum "$OUT/arch/arm/boot/zImage" \
    "$OUT/drivers/media/i2c/ov5640.ko" "$OUT/.config"
