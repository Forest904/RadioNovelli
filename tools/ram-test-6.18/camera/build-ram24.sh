#!/bin/bash
# Controlled HREF A/B/A against ram20's original CSI path.
set -euo pipefail
CAMERA=$(cd -- "$(dirname -- "$0")" && pwd)
REPO=$(cd -- "$CAMERA/../../.." && pwd)
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
SRC=$WORK/linux-6.18.52
OUT=$WORK/build
BASE=$REPO/firmware/ram-test-6.18/artifacts-ram20-camera-register-audit
DEST=${1:-$REPO/firmware/ram-test-6.18/artifacts-ram24-camera-href}
PAYLOAD=$(mktemp -d "$WORK/ram24-payload.XXXXXX")
export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-
export KBUILD_BUILD_USER=research KBUILD_BUILD_HOST=radionovelli
export KBUILD_BUILD_TIMESTAMP='2026-09-16 00:00:00 +0000' KBUILD_BUILD_VERSION=1
cp "$BASE/kernel.config" "$OUT/.config"
python3 "$CAMERA/restore-csi-href.py" "$SRC"
python3 "$CAMERA/restore-csi-testgen.py" "$SRC"
python3 "$CAMERA/restore-dvp-diagnostic.py" "$SRC"
python3 "$CAMERA/restore-csi-normal.py" "$SRC"
python3 "$CAMERA/patch-csi-href.py" "$SRC"
make -C "$SRC" O="$OUT" olddefconfig
cmp "$BASE/kernel.config" "$OUT/.config"
make -C "$SRC" O="$OUT" -j"${JOBS:-12}" zImage
grep -a -q 'CSI_HREF_TEST invert=' "$OUT/vmlinux"
mkdir -p "$PAYLOAD/usr/bin"
cp "$CAMERA/href-capture.sh" "$PAYLOAD/usr/bin/camera-capture.sh"
cp "$CAMERA/href-export.sh" "$PAYLOAD/usr/bin/"
chmod 755 "$PAYLOAD/usr/bin/"*
python3 "$CAMERA/../common/repack-initramfs.py" \
    --base "$BASE/initramfs.cpio.gz" --payload-dir "$PAYLOAD" \
    --kernel-build "$OUT" --board-dtb "$BASE/board.dtb" --output "$DEST"
python3 "$CAMERA/verify-artifacts.py" "$DEST" --audit --href
cp "$SRC/drivers/gpu/ipu-v3/ipu-csi.c" "$DEST/ipu-csi.c"
sha256sum "$DEST/ipu-csi.c" "$CAMERA/patch-csi-href.py" > "$DEST/csi-source.sha256"
# Leave the shared kernel source usable by the historical builders.
python3 "$CAMERA/restore-csi-href.py" "$SRC"
