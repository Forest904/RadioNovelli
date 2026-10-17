#!/usr/bin/env bash
set -euo pipefail
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}/firmware/ui-prototype/browser-r8-work
cd "$WORK/chromium-155.0.8059.84"
test -f out/radio4g-arm/build.ninja
export SOURCE_DATE_EPOCH=1792022400
third_party/ninja/ninja -C out/radio4g-arm -j"${JOBS:-4}" headless_shell > "$WORK/chromium-build.log" 2>&1
