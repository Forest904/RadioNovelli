#!/bin/bash
# Replace the OV5640 pixel source with CSI0's documented internal testgen.
set -euo pipefail
CAMERA=$(cd -- "$(dirname -- "$0")" && pwd)
REPO=$(cd -- "$CAMERA/../../.." && pwd)
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
SRC=$WORK/linux-6.18.52
OUT=$WORK/build
BASE=$REPO/firmware/ram-test-6.18/artifacts-ram20-camera-register-audit
DEST=${1:-$REPO/firmware/ram-test-6.18/artifacts-ram23-camera-csi-internal-testgen}
PAYLOAD=$(mktemp -d "$WORK/ram23-payload.XXXXXX")
export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-
export KBUILD_BUILD_USER=research KBUILD_BUILD_HOST=radionovelli
export KBUILD_BUILD_TIMESTAMP='2026-09-16 00:00:00 +0000' KBUILD_BUILD_VERSION=1
cp "$BASE/kernel.config" "$OUT/.config"
python3 "$CAMERA/restore-dvp-diagnostic.py" "$SRC"
python3 "$CAMERA/restore-csi-normal.py" "$SRC"
python3 "$CAMERA/patch-csi-testgen.py" "$SRC"
make -C "$SRC" O="$OUT" olddefconfig
cmp "$BASE/kernel.config" "$OUT/.config"
make -C "$SRC" O="$OUT" -j"${JOBS:-12}" zImage
grep -a -q 'CSI_TESTGEN pass=%u rgb=%06x div=%u reg=%08x' "$OUT/vmlinux"
python3 "$CAMERA/../common/repack-initramfs.py" \
    --base "$BASE/initramfs.cpio.gz" --payload-dir "$PAYLOAD" \
    --kernel-build "$OUT" --board-dtb "$BASE/board.dtb" --output "$DEST"
python3 "$CAMERA/verify-artifacts.py" "$DEST" --audit
sha256sum "$SRC/drivers/gpu/ipu-v3/ipu-csi.c" > "$DEST/csi-source.sha256"
