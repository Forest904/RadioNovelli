#!/usr/bin/env bash
# Offline packaging only. Requires completed builds; never contacts the radio.
set -euo pipefail
SOURCE=$(cd -- "$(dirname -- "$0")" && pwd)
REPO=$(cd -- "$SOURCE/../../.." && pwd)
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}/firmware/ui-prototype
CHROMIUM=$WORK/browser-r8-work/chromium-155.0.8059.84
ROOT=${RADIO_BROWSER_RUNTIME_ROOT:?Path to a freshly assembled locked runtime required}
OUTPUT=${RADIO_BROWSER_RELEASE_DIR:-$REPO/firmware/ui-prototype/v1-browser-r8}
REPRO=${RADIO_BROWSER_RELEASE_REPRO:-$WORK/browser-r8-release-repro}
IMAGE=$WORK/browser-r8-runtime-final.squashfs
REPRO_IMAGE=$WORK/browser-r8-runtime-repro.squashfs
KERNEL=${RADIO_BROWSER_KERNEL_BUILD:-$WORK/browser-r8-kernel-runtime-v2}
KERNEL_REPRO=${RADIO_BROWSER_KERNEL_REPRO:-$WORK/browser-r8-kernel-repro}
APP=${RADIO_UI_BUILD_DIR:-$WORK/browser-r8-arm}
APP_REPRO=${RADIO_UI_BUILD_REPRO:-$WORK/browser-r8-arm-repro}
test -x "$CHROMIUM/out/radio4g-arm/headless_shell"
test ! -e "$OUTPUT" && test ! -e "$REPRO"
test ! -e "$IMAGE" && test ! -e "$REPRO_IMAGE"
python3 "$SOURCE/verify-build-reproduction.py" --kernel "$KERNEL" --kernel-repro "$KERNEL_REPRO" \
    --app "$APP" --app-repro "$APP_REPRO" --output "$WORK/browser-r8-build-reproduction.json"
python3 "$SOURCE/finish-runtime.py" --chromium "$CHROMIUM" --root "$ROOT" --output "$IMAGE"
python3 "$SOURCE/finish-runtime.py" --chromium "$CHROMIUM" --root "$ROOT" --output "$REPRO_IMAGE"
cmp "$IMAGE" "$REPRO_IMAGE"
cmp "${IMAGE%.squashfs}.json" "${REPRO_IMAGE%.squashfs}.json"
for destination in "$OUTPUT" "$REPRO"; do
    python3 "$SOURCE/package-r8.py" --app-build "$APP" --kernel-build "$KERNEL" \
        --runtime "$IMAGE" --runtime-report "${IMAGE%.squashfs}.json" \
        --launcher "$APP/radio4g-browser-launch" --loop-helper "$APP/radio4g-browser-loop" \
        --output "$destination"
    python3 "$SOURCE/verify-r8.py" "$destination" --baseline "$REPO/firmware/ui-prototype/v1-wifi-r7"
done
cmp "$OUTPUT/SHA256SUMS" "$REPRO/SHA256SUMS"
cmp "$OUTPUT/payload.tar.gz" "$REPRO/payload.tar.gz"
python3 "$SOURCE/../persistent/verify-v1.py" "$OUTPUT" "$REPRO" "$WORK/browser-r8-target-verification"
printf 'PASS: r8 packaged twice byte-identically; no target execution: %s\n' "$OUTPUT"
