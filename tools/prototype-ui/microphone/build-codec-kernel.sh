#!/usr/bin/env bash
# Offline derivative of the validated C1 kernel. Never writes target storage.
set -euo pipefail
SOURCE=$(cd -- "$(dirname -- "$0")" && pwd)
REPO=$(cd -- "$SOURCE/../../.." && pwd)
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
SRC=${RADIO_MIC_KERNEL_SOURCE:-$WORK/linux-microphone-r4}
OUT=${RADIO_MIC_KERNEL_BUILD:-$WORK/build-microphone-r4}
DEST=${1:?new output directory}
test ! -e "$SRC" && test ! -e "$OUT" && test ! -e "$DEST"
cmp "$WORK/build-c1/.config" "$REPO/firmware/ui-prototype/camera-r16-complete/bundle/c1/kernel.config"
cp -a --reflink=auto "$WORK/linux-c1" "$SRC"
python3 "$SOURCE/patch-codec.py" "$SRC"
mkdir -p "$OUT" "$DEST"
cp "$WORK/build-c1/.config" "$OUT/.config"
export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-
export KBUILD_BUILD_USER=research KBUILD_BUILD_HOST=radionovelli
export KBUILD_BUILD_TIMESTAMP='2026-09-16 00:00:00 +0000' KBUILD_BUILD_VERSION=1
make -C "$SRC" O="$OUT" olddefconfig >"$DEST/configure.log" 2>&1
cmp "$WORK/build-c1/.config" "$OUT/.config"
make -C "$SRC" O="$OUT" -j"${JOBS:-12}" zImage >"$DEST/build.log" 2>&1
cp "$OUT/arch/arm/boot/zImage" "$DEST/zImage"
cp "$OUT/.config" "$DEST/kernel.config"
sha256sum "$DEST/zImage" "$DEST/kernel.config" "$SRC/sound/soc/codecs/max98088.c" >"$DEST/SHA256SUMS"
printf 'Derivative kernel built: %s\n' "$DEST/zImage"
