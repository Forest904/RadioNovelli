#!/bin/bash
# Offline only. Fresh source/output; the installed R07 kernel must stay identical.
set -euo pipefail
HERE=$(cd -- "$(dirname -- "$0")" && pwd)
REPO=$(cd -- "$HERE/../../.." && pwd)
WORK=${RADIONOVELLI_BUILD_ROOT:?required}
OUT=${1:?new output directory}
case "$OUT" in "$WORK"/*) ;; *) exit 2;; esac
test ! -e "$OUT"
mkdir -p "$OUT"
cp -a --reflink=auto "$WORK/linux-microphone-r4" "$OUT/source"
python3 "$HERE/patch-runtime-pm.py" "$OUT/source"
python3 "$HERE/test-runtime-pm.py" "$WORK/linux-microphone-r4" > "$OUT/pm-contract.log"
for variant in a b; do
    RADIONOVELLI_BUILD_ROOT="$WORK" RADIO_BROWSER_KERNEL_SOURCE="$OUT/source" \
      RADIO_BROWSER_KERNEL_BUILD="$OUT/build-$variant" \
      bash "$REPO/tools/prototype-ui/browser/configure-kernel.sh" > "$OUT/configure-$variant.log" 2>&1
    RADIONOVELLI_BUILD_ROOT="$WORK" RADIO_BROWSER_KERNEL_SOURCE="$OUT/source" \
      RADIO_BROWSER_KERNEL_BUILD="$OUT/build-$variant" JOBS=6 \
      bash "$REPO/tools/prototype-ui/browser/build-kernel.sh"
done
for name in arch/arm/boot/zImage drivers/media/i2c/ov5640.ko .config; do
    cmp "$OUT/build-a/$name" "$OUT/build-b/$name"
done
cmp "$OUT/build-a/arch/arm/boot/zImage" \
    "$WORK/firmware/ui-prototype/r07-gate-20261023-03/payload-a/system/zImage"
sha256sum "$OUT/build-a/arch/arm/boot/zImage" \
    "$OUT/build-a/drivers/media/i2c/ov5640.ko" > "$OUT/SHA256SUMS"
echo 'PASS: two identical kernel/module builds; R07 zImage unchanged'
