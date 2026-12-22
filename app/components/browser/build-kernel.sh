#!/usr/bin/env bash
# Build only in a separate output. No flashing, serial, mount or target access.
set -euo pipefail
SOURCE=$(cd -- "$(dirname -- "$0")" && pwd)
REPO=$(cd -- "$SOURCE/../../.." && pwd)
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
KERNEL=${RADIO_BROWSER_KERNEL_SOURCE:-$WORK/linux-microphone-r4}
OUT=${RADIO_BROWSER_KERNEL_BUILD:-$WORK/firmware/ui-prototype/browser-r8-kernel}
BASE=$REPO/firmware/ui-prototype/v1-wifi-r7/system
test -f "$OUT/.config"
exec > "$OUT/build.log" 2>&1
python3 "$SOURCE/audit-baseline.py" --kernel-config "$OUT/.config" --output "$OUT/baseline-audit.json"
export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-
export KBUILD_BUILD_USER=research KBUILD_BUILD_HOST=radionovelli
export KBUILD_BUILD_TIMESTAMP='2026-09-16 00:00:00 +0000' KBUILD_BUILD_VERSION=1
make -C "$KERNEL" O="$OUT" -j"${JOBS:-8}" zImage modules
python3 "$SOURCE/audit-baseline.py" --kernel-config "$OUT/.config" --output "$OUT/baseline-audit.json"
sha256sum "$OUT/arch/arm/boot/zImage" "$OUT/.config" > "$OUT/SHA256SUMS"
# Modules must be packaged from this build, never copied merely by vermagic.
find "$OUT" -type f -name '*.ko' -print0 | sort -z | xargs -0 sha256sum > "$OUT/modules.sha256"
