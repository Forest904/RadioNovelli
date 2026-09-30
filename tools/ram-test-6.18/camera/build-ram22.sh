#!/bin/bash
# Six single-variable DVP experiments using the ram20 CSI path.
set -euo pipefail
CAMERA=$(cd -- "$(dirname -- "$0")" && pwd)
REPO=$(cd -- "$CAMERA/../../.." && pwd)
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
SRC=$WORK/linux-6.18.52
OUT=$WORK/build
BASE=$REPO/firmware/ram-test-6.18/artifacts-ram20-camera-register-audit
DEST=${1:-$REPO/firmware/ram-test-6.18/artifacts-ram22-camera-dvp-diagnostic}
PAYLOAD=$(mktemp -d "$WORK/ram22-payload.XXXXXX")
export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-
export KBUILD_BUILD_USER=research KBUILD_BUILD_HOST=radionovelli
export KBUILD_BUILD_TIMESTAMP='2026-09-16 00:00:00 +0000' KBUILD_BUILD_VERSION=1
cp "$BASE/kernel.config" "$OUT/.config"
python3 "$CAMERA/restore-csi-testgen.py" "$SRC"
python3 "$CAMERA/patch-ov5640.py" "$SRC"
python3 "$CAMERA/patch-camera-audit.py" "$SRC"
python3 "$CAMERA/restore-csi-normal.py" "$SRC"
python3 "$CAMERA/patch-dvp-diagnostic.py" "$SRC"
make -C "$SRC" O="$OUT" olddefconfig
cmp "$BASE/kernel.config" "$OUT/.config"
make -C "$SRC" O="$OUT" -j"${JOBS:-12}" zImage modules
mkdir -p "$PAYLOAD/usr/bin" "$PAYLOAD/modules"
cp "$OUT/drivers/media/i2c/ov5640.ko" "$PAYLOAD/modules/ov5640.ko"
cp "$CAMERA/camera-capture-dvp-diagnostic.sh" "$PAYLOAD/usr/bin/camera-capture.sh"
cp "$CAMERA/camera-photo-diagnostic-export.sh" "$PAYLOAD/usr/bin/"
python3 "$CAMERA/../common/repack-initramfs.py" \
    --base "$BASE/initramfs.cpio.gz" --payload-dir "$PAYLOAD" \
    --kernel-build "$OUT" --board-dtb "$BASE/board.dtb" --output "$DEST"
python3 "$CAMERA/verify-artifacts.py" "$DEST" --audit --dvp-diagnostic
sha256sum "$SRC/drivers/media/i2c/ov5640.c" > "$DEST/ov5640-source.sha256"
sha256sum "$SRC/drivers/staging/media/imx/imx-media-csi.c" > "$DEST/csi-source.sha256"
