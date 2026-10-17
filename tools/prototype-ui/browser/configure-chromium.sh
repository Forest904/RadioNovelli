#!/usr/bin/env bash
set -euo pipefail
SOURCE=$(cd -- "$(dirname -- "$0")" && pwd)
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}/firmware/ui-prototype/browser-r8-work
cd "$WORK/chromium-155.0.8059.84"
test -f .radio4g-extracted
mkdir -p out/radio4g-arm
cp "$SOURCE/args.gn" out/radio4g-arm/args.gn
buildtools/linux64/gn gen out/radio4g-arm --fail-on-unused-args > "$WORK/gn.log" 2>&1
