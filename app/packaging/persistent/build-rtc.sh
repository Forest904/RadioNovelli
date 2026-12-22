#!/bin/bash
# Build only; never writes the radio. Preserve the installed U28a userspace.
set -euo pipefail
HERE=$(cd -- "$(dirname -- "$0")" && pwd)
REPO=$(cd "$HERE/../../.." && pwd)
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
SRC=$WORK/linux-u28a-rtc
OUT=$WORK/build-u28a-rtc
BASE=$REPO/firmware/ram-test-6.18/artifacts-ram13q-bluetooth-bondable
SYSTEM=$REPO/firmware/ram-test-6.18/artifacts-u28a-development-r4/system
DEST=${1:?output directory required (must not exist)}
test ! -e "$DEST"
test -d "$SRC"
if grep -q 'RadioNovelli CSI internal A/B generator' "$SRC/drivers/gpu/ipu-v3/ipu-csi.c"; then
    echo 'Refusing camera diagnostic source' >&2; exit 1
fi
bash "$HERE/check-rtc-baseline.sh"
echo '766b72f1b7d2858c7fcbe483205ef3ad40524f7e1ee05b6ba39dd4c939d4ea0d  '"$WORK/ram13p-min-clean/build/arch/arm/boot/zImage" | sha256sum -c -
echo 'e1ea4320cef1de874eb40ea98672258ce0bd935e6d2ff74fe6e713115704657c  '"$BASE/kernel.config" | sha256sum -c -
mkdir -p "$OUT"
cp "$BASE/kernel.config" "$OUT/.config"
"$SRC/scripts/config" --file "$OUT/.config" \
    -e RTC_CLASS -e RTC_HCTOSYS --set-str RTC_HCTOSYS_DEVICE rtc0 \
    -d RTC_SYSTOHC -e RTC_INTF_SYSFS -e RTC_INTF_PROC -e RTC_INTF_DEV \
    -e RTC_DRV_PCF85063
export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-
export KBUILD_BUILD_USER=research KBUILD_BUILD_HOST=radionovelli
export KBUILD_BUILD_TIMESTAMP='2026-09-16 00:00:00 +0000' KBUILD_BUILD_VERSION=1
make -C "$SRC" O="$OUT" olddefconfig
python3 - "$BASE/kernel.config" "$OUT/.config" <<'PY'
import re, sys
def config(p):
    result = {}
    for line in open(p):
        m = re.fullmatch(r'(CONFIG_\w+)=(.*)\n', line)
        n = re.fullmatch(r'# (CONFIG_\w+) is not set\n', line)
        if m: result[m[1]] = m[2]
        elif n: result[n[1]] = 'n'
    return result
a, b = map(config, sys.argv[1:])
changes = {k: [a.get(k, 'n'), b.get(k, 'n')] for k in a.keys() | b.keys()
           if a.get(k, 'n') != b.get(k, 'n')}
for k, v in sorted(changes.items()):
    print(k, *v)
    assert k.startswith('CONFIG_RTC_'), (k, v)
for k in ('RTC_CLASS','RTC_HCTOSYS','RTC_INTF_SYSFS','RTC_INTF_PROC','RTC_INTF_DEV','RTC_DRV_PCF85063'):
    assert b['CONFIG_' + k] == 'y'
assert b['CONFIG_RTC_HCTOSYS_DEVICE'] == '"rtc0"'
assert b['CONFIG_RTC_SYSTOHC'] == 'n'
PY
make -C "$SRC" O="$OUT" -j"${JOBS:-12}" zImage modules
while IFS= read -r module; do
    relative=${module#"$OUT/"}
    cmp "$module" "$WORK/ram13p-min-clean/build/$relative"
done < <(find "$OUT" -name '*.ko' -type f)
mkdir -p "$DEST"
cp "$OUT/arch/arm/boot/zImage" "$DEST/zImage"
cp "$OUT/.config" "$DEST/kernel.config"
cp "$SYSTEM/initramfs.cpio.gz" "$DEST/initramfs.cpio.gz"
cp "$BASE/board.dtb" "$DEST/board.dtb"
RTC=/soc/bus@2100000/i2c@21a0000/rtc@51
fdtput -c "$DEST/board.dtb" "$RTC"
fdtput -t s "$DEST/board.dtb" "$RTC" compatible nxp,pcf85063
fdtput -t x "$DEST/board.dtb" "$RTC" reg 51
fdtput -t s "$DEST/board.dtb" /aliases rtc0 "$RTC"
python3 "$HERE/verify-rtc.py" "$BASE" "$SYSTEM" "$DEST"
