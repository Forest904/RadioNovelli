#!/usr/bin/env bash
set -euo pipefail
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}/firmware/ui-prototype/browser-r8-work
cd "$WORK/chromium-155.0.8059.84"
case "${RADIO_BROWSER_VARIANT:-headless}" in
    headless) out=out/radio4g-arm; target=headless_shell; log=chromium-build.log ;;
    wayland) out=out/radio4g-arm-wayland; target=chrome; log=chromium-wayland-build.log ;;
    *) exit 2 ;;
esac
test -f "$out/build.ninja"

# Chromium generates the ARM V8 snapshot with a 32-bit x86 host helper.
# Fail before Ninja's final link steps if its host runtime is incomplete.
if test -x "$out/clang_x86_v8_arm/v8_context_snapshot_generator"; then
    missing=$(ldd "$out/clang_x86_v8_arm/v8_context_snapshot_generator" | grep 'not found' || true)
    if test -n "$missing"; then
        printf 'Missing 32-bit host libraries for V8 snapshot generator:\n%s\n' "$missing" >&2
        exit 1
    fi
fi
export SOURCE_DATE_EPOCH=1792022400
third_party/ninja/ninja -C "$out" -j"${JOBS:-4}" "$target" > "$WORK/$log" 2>&1
