#!/bin/bash
set -euo pipefail
INPUTS=$(cd -- "$(dirname -- "$0")" && pwd)
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
SRC=$WORK/linux-6.18.52
OUT=$WORK/build
export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-
export KBUILD_BUILD_USER=research KBUILD_BUILD_HOST=radionovelli
export KBUILD_BUILD_TIMESTAMP='2026-09-16 00:00:00 +0000' KBUILD_BUILD_VERSION=1
python3 "$INPUTS/patch-audio.py" "$SRC"
cp "$INPUTS/imx6dl-radionovelli-ram.dts" "$SRC/arch/arm/boot/dts/nxp/imx/"
make -C "$SRC" O="$OUT" KCONFIG_ALLCONFIG="$INPUTS/kernel.fragment" allnoconfig
# allnoconfig can disable SoC driver defaults: verify every requested y/m.
while IFS= read -r setting; do
    grep -Fxq "$setting" "$OUT/.config" || { echo "Missing required setting $setting" >&2; exit 1; }
done < <(grep -E '^CONFIG_[A-Z0-9_]+=[ym]$' "$INPUTS/kernel.fragment")
make -C "$SRC" O="$OUT" -j"${JOBS:-12}" zImage nxp/imx/imx6dl-radionovelli-ram.dtb modules
