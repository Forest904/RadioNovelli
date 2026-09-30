#!/bin/bash
set -euo pipefail
COMMON=$(cd -- "$(dirname -- "$0")" && pwd)
TOOLS=$(cd -- "$COMMON/.." && pwd)
AUDIO=$TOOLS/audio-fm
MODULE3=$TOOLS/display-touch-controls
CAMERA=$TOOLS/camera
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
SRC=$WORK/linux-6.18.52
OUT=$WORK/build
export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-
export KBUILD_BUILD_USER=research KBUILD_BUILD_HOST=radionovelli
export KBUILD_BUILD_TIMESTAMP='2026-09-16 00:00:00 +0000' KBUILD_BUILD_VERSION=1
python3 "$AUDIO/patch-audio.py" "$SRC"
python3 "$MODULE3/patch-display.py" "$SRC"
python3 "$MODULE3/patch-touch.py" "$SRC"
python3 "$CAMERA/patch-ov5640.py" "$SRC"
python3 "$CAMERA/patch-camera-audit.py" "$SRC"
# A reused build tree may contain an ov5640 object produced before the local
# identity gate.  Force the packaged module to be compiled from audited source.
touch "$SRC/drivers/media/i2c/ov5640.c"
# hci_ll.c may have been restored from the release tarball after a diagnostic
# build.  Its archived timestamp can then be older than a stale patched object.
# Reject the diagnostic source and force this driver to be rebuilt every time.
if grep -Fq 'RadioNovelli diagnostic' "$SRC/drivers/bluetooth/hci_ll.c"; then
	echo 'Refusing diagnostic hci_ll.c' >&2
	exit 1
fi
touch "$SRC/drivers/bluetooth/hci_ll.c"
cp "$COMMON/imx6dl-radionovelli-ram.dts" "$SRC/arch/arm/boot/dts/nxp/imx/"
if [[ -n ${RADIONOVELLI_BASE_CONFIG:-} ]]; then
    # Preserve the qualified configuration while still applying and checking
    # explicit requirements added by the current module.
    cp "$RADIONOVELLI_BASE_CONFIG" "$OUT/.config.radio4g-base"
    "$SRC/scripts/kconfig/merge_config.sh" -m -O "$OUT" \
        "$OUT/.config.radio4g-base" "$COMMON/kernel.fragment"
    make -C "$SRC" O="$OUT" olddefconfig
else
    make -C "$SRC" O="$OUT" KCONFIG_ALLCONFIG="$COMMON/kernel.fragment" allnoconfig
fi
# Kconfig dependencies can disable requested symbols in either build path.
while IFS= read -r setting; do
    grep -Fxq "$setting" "$OUT/.config" || { echo "Missing required setting $setting" >&2; exit 1; }
done < <(grep -E '^CONFIG_[A-Z0-9_]+=[ym]$' "$COMMON/kernel.fragment")
make -C "$SRC" O="$OUT" -j"${JOBS:-12}" zImage nxp/imx/imx6dl-radionovelli-ram.dtb modules
