#!/usr/bin/env bash
# Build the YouTube candidate in a new directory from the verified ARM baseline.
set -euo pipefail
work=${RADIONOVELLI_BUILD_ROOT:?}
base=$work/firmware/ui-prototype
reference=$base/l01-l04-delivery-20261106-01/bundle-a/system
previous=$base/repair5-kernel-a
src=$(readlink -f "$previous/source")
out=${1:?supply a new output directory under RADIONOVELLI_BUILD_ROOT}
case "$(realpath -m "$out")/" in "$(realpath "$work")"/*/) ;; *) exit 2 ;; esac
cmp "$previous/.config" "$reference/kernel.config"
cmp "$previous/arch/arm/boot/zImage" "$reference/zImage"
mkdir "$out"
mkdir "$out/firmware"
debugfs -R "dump /lib/firmware/vpu/vpu_fw_imx6d.bin $out/firmware/vpu_fw_imx6d.bin" "$work/system_raw-2018.img"
(cd "$out/firmware" && echo 'a035e5a278695f9a0f287af98d1bd1697db909a1dbd0670a3bec3aa1ef5b52a2  vpu_fw_imx6d.bin' | sha256sum -c -)
cp "$previous/.config" "$out/.config"
export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-
export KBUILD_BUILD_USER=research KBUILD_BUILD_HOST=radionovelli KBUILD_BUILD_VERSION=1
export KBUILD_BUILD_TIMESTAMP='2026-09-16 00:00:00 +0000'
"$src/scripts/config" --file "$out/.config" -e V4L_MEM2MEM_DRIVERS -e VIDEO_CODA -e DRM_ETNAVIV
make -s -C "$src" O="$out" olddefconfig
for option in VIDEO_CODA DRM_ETNAVIV COMPAT_32BIT_TIME; do
    grep -Fxq "CONFIG_$option=y" "$out/.config"
done
"$src/scripts/diffconfig" "$previous/.config" "$out/.config" > "$out/config-diff.txt"
make -s -C "$src" O="$out" -j"${JOBS:-8}" zImage modules > "$out/build.log" 2>&1
(cd "$out" && sha256sum .config arch/arm/boot/zImage firmware/vpu_fw_imx6d.bin > SHA256SUMS)
