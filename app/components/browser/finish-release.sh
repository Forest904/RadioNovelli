#!/usr/bin/env bash
# Offline packaging only. Requires completed builds; never contacts the radio.
set -euo pipefail
SOURCE=$(cd -- "$(dirname -- "$0")" && pwd)
REPO=$(cd -- "$SOURCE/../../.." && pwd)
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}/firmware/ui-prototype
CHROMIUM=$WORK/browser-r8-work/chromium-155.0.8059.84
ROOT=${RADIO_BROWSER_RUNTIME_ROOT:-}
OUTPUT=${RADIO_BROWSER_RELEASE_DIR:-$REPO/firmware/ui-prototype/v1-browser-r8}
REPRO=${RADIO_BROWSER_RELEASE_REPRO:-$WORK/browser-r8-release-repro}
IMAGE=$WORK/browser-r8-runtime-final.squashfs
REPRO_IMAGE=$WORK/browser-r8-runtime-repro.squashfs
KERNEL=${RADIO_BROWSER_KERNEL_BUILD:-$WORK/browser-r8-kernel-runtime-v2}
KERNEL_REPRO=${RADIO_BROWSER_KERNEL_REPRO:-$WORK/browser-r8-kernel-repro}
APP=${RADIO_UI_BUILD_DIR:-$WORK/browser-r8-arm}
APP_REPRO=${RADIO_UI_BUILD_REPRO:-$WORK/browser-r8-arm-repro}
test ! -e "$OUTPUT" && test ! -e "$REPRO"
PACKAGE_OPTIONS=()
VERIFY_OPTIONS=()
if [ -n "${RADIO_BROWSER_REUSE_RUNTIME:-}" ]; then
    IMAGE=$RADIO_BROWSER_REUSE_RUNTIME
    REPORT=${RADIO_BROWSER_REUSE_REPORT:?Verified runtime report required}
    test -f "$IMAGE" && test -f "$REPORT"
    PACKAGE_OPTIONS=(--external-runtime)
    VERIFY_OPTIONS=(--runtime "$IMAGE")
else
    test -n "$ROOT"
    test -x "$CHROMIUM/out/radio4g-arm/headless_shell"
    test ! -e "$IMAGE" && test ! -e "$REPRO_IMAGE"
    REPORT=${IMAGE%.squashfs}.json
fi
python3 "$SOURCE/verify-build-reproduction.py" --kernel "$KERNEL" --kernel-repro "$KERNEL_REPRO" \
    --app "$APP" --app-repro "$APP_REPRO" --output "$WORK/browser-r8-build-reproduction.json"
if [ -z "${RADIO_BROWSER_REUSE_RUNTIME:-}" ]; then
    python3 "$SOURCE/finish-runtime.py" --chromium "$CHROMIUM" --root "$ROOT" --output "$IMAGE"
    python3 "$SOURCE/finish-runtime.py" --chromium "$CHROMIUM" --root "$ROOT" --output "$REPRO_IMAGE"
    cmp "$IMAGE" "$REPRO_IMAGE"
    cmp "${IMAGE%.squashfs}.json" "${REPRO_IMAGE%.squashfs}.json"
fi
for destination in "$OUTPUT" "$REPRO"; do
    package_app=$APP; package_kernel=$KERNEL
    if [ "$destination" = "$REPRO" ]; then package_app=$APP_REPRO; package_kernel=$KERNEL_REPRO; fi
    python3 "$SOURCE/package-r8.py" --app-build "$package_app" --kernel-build "$package_kernel" \
        --runtime "$IMAGE" --runtime-report "$REPORT" "${PACKAGE_OPTIONS[@]}" \
        --launcher "$package_app/radio4g-browser-launch" --loop-helper "$package_app/radio4g-browser-loop" \
        --output "$destination"
    python3 "$SOURCE/verify-r8.py" "$destination" --baseline "$REPO/firmware/ui-prototype/v1-wifi-r7" "${VERIFY_OPTIONS[@]}"
done
cmp "$OUTPUT/SHA256SUMS" "$REPRO/SHA256SUMS"
cmp "$OUTPUT/payload.tar.gz" "$REPRO/payload.tar.gz"
python3 "$SOURCE/../../packaging/persistent/verify-v1.py" "$OUTPUT" "$REPRO" "${RADIO_BROWSER_VERIFICATION_DIR:-$WORK/browser-r8-target-verification}"
printf 'PASS: r8 packaged twice byte-identically; no target execution: %s\n' "$OUTPUT"
