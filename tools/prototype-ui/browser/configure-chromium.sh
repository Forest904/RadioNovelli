#!/usr/bin/env bash
set -euo pipefail
SOURCE=$(cd -- "$(dirname -- "$0")" && pwd)
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}/firmware/ui-prototype/browser-r8-work
cd "$WORK/chromium-155.0.8059.84"
test -f .radio4g-extracted
case "${RADIO_BROWSER_VARIANT:-headless}" in
    headless)
        out=out/radio4g-arm
        mkdir -p "$out"
        cp "$SOURCE/args.gn" "$out/args.gn"
        ;;
    wayland)
        out=out/radio4g-arm-wayland
        mkdir -p "$out"
        sed 's/^ozone_platform_wayland = false$/ozone_platform_wayland = true/' \
            "$SOURCE/args.gn" > "$out/args.gn"
        ;;
    *) exit 2 ;;
esac
buildtools/linux64/gn gen "$out" --fail-on-unused-args > "$WORK/gn-${out##*/}.log" 2>&1
