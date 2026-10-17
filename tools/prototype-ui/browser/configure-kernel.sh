#!/usr/bin/env bash
# Offline, separate output; does not build/install or contact the radio.
set -euo pipefail
SOURCE=$(cd -- "$(dirname -- "$0")" && pwd)
REPO=$(cd -- "$SOURCE/../../.." && pwd)
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
KERNEL=${RADIO_BROWSER_KERNEL_SOURCE:-$WORK/linux-microphone-r4}
OUT=${RADIO_BROWSER_KERNEL_BUILD:-$WORK/firmware/ui-prototype/browser-r8-kernel}
BASE=$REPO/firmware/ui-prototype/v1-wifi-r7/system
test -f "$KERNEL/Makefile"
test ! -e "$OUT/.config" || { echo 'Refusing to overwrite an existing configuration' >&2; exit 1; }
mkdir -p "$OUT"
cp "$BASE/kernel.config" "$OUT/.config.baseline"
cp "$SOURCE/kernel.fragment" "$OUT/browser.fragment"
export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-
"$KERNEL/scripts/kconfig/merge_config.sh" -m -O "$OUT" "$OUT/.config.baseline" "$OUT/browser.fragment"
make -C "$KERNEL" O="$OUT" olddefconfig
while IFS= read -r setting; do
    if [[ "$setting" == *=n ]]; then setting="# ${setting%=n} is not set"; fi
    grep -Fxq "$setting" "$OUT/.config" || { echo "Missing $setting" >&2; exit 1; }
done < <(grep '^CONFIG_' "$SOURCE/kernel.fragment")
grep -Fxq 'CONFIG_COMPAT_32BIT_TIME=y' "$OUT/.config"
"$KERNEL/scripts/diffconfig" "$BASE/kernel.config" "$OUT/.config" > "$OUT/config-diff.txt"
cat "$OUT/config-diff.txt"
