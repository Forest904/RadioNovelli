#!/bin/bash
# Reuse ram19 userspace/DT/config; change only camera audit and host-independent scripts.
set -euo pipefail
CAMERA=$(cd -- "$(dirname -- "$0")" && pwd)
REPO=$(cd -- "$CAMERA/../../.." && pwd)
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
SRC=$WORK/linux-6.18.52
OUT=$WORK/build
BASE=$REPO/firmware/ram-test-6.18/artifacts-ram19-camera-photo-pattern-final
DEST=${1:-$REPO/firmware/ram-test-6.18/artifacts-ram20-camera-register-audit}
PAYLOAD=$(mktemp -d "$WORK/ram20-payload.XXXXXX")
export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-
export KBUILD_BUILD_USER=research KBUILD_BUILD_HOST=radionovelli
export KBUILD_BUILD_TIMESTAMP='2026-09-16 00:00:00 +0000' KBUILD_BUILD_VERSION=1
cp "$BASE/kernel.config" "$OUT/.config"
python3 "$CAMERA/restore-csi-testgen.py" "$SRC"
python3 "$CAMERA/restore-dvp-diagnostic.py" "$SRC"
python3 "$CAMERA/patch-ov5640.py" "$SRC"
python3 "$CAMERA/patch-camera-audit.py" "$SRC"
make -C "$SRC" O="$OUT" olddefconfig
cmp "$BASE/kernel.config" "$OUT/.config"
make -C "$SRC" O="$OUT" -j"${JOBS:-12}" zImage modules
mkdir -p "$PAYLOAD/modules" "$PAYLOAD/usr/bin"
cp "$OUT/drivers/media/i2c/ov5640.ko" "$PAYLOAD/modules/"
for name in camera-safe-check camera-preflight camera-start camera-capture camera-cleanup camera-photo-export; do
    cp "$CAMERA/$name.sh" "$PAYLOAD/usr/bin/"
done
python3 "$CAMERA/../common/repack-initramfs.py" \
    --base "$BASE/initramfs.cpio.gz" --payload-dir "$PAYLOAD" \
    --kernel-build "$OUT" --board-dtb "$BASE/board.dtb" --output "$DEST"
python3 "$CAMERA/verify-artifacts.py" "$DEST" --audit
sha256sum "$SRC/drivers/media/i2c/ov5640.c" "$SRC/drivers/gpu/ipu-v3/ipu-csi.c" > "$DEST/camera-source.sha256"
