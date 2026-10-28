#!/usr/bin/env bash
# Reproduce R01 in a fresh local-only work directory. Run from repository root.
set -euo pipefail
repo=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../../.." && pwd)
cd "$repo"
output=${1:?Usage: verify.sh NEW_OUTPUT_DIRECTORY}
if test -e "$output"; then echo "Output already exists: $output" >&2; exit 2; fi
mkdir -p "$output"
output=$(cd "$output" && pwd)
base=$repo/firmware/ui-prototype/v1-browser-r8-consolidation9-final-2gib-reviewed
export RADIONOVELLI_BUILD_ROOT=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
catalog=$repo/firmware/ui-prototype/catalog-web/radio-browser-it.json
runtime=$repo/firmware/ui-prototype/v1-browser-r8/browser/runtime.squashfs
expected_runtime=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["sha256"])' "$base/browser/runtime-reference.json")
actual_runtime=$(sha256sum "$runtime" | cut -d ' ' -f1)
if test "$actual_runtime" != "$expected_runtime"; then
  echo "Browser runtime hash mismatch" >&2; exit 1
fi
{
  git rev-parse HEAD
  git status --short -- tools/prototype-ui docs/research
  cmake --version | head -1
  ninja --version
  arm-linux-gnueabihf-gcc --version | head -1
  qemu-arm --version | head -1
  python3 --version
  sha256sum "$base/app/radio4g-ui" "$base/system/zImage" "$base/system/board.dtb" "$base/system/initramfs.cpio.gz" "$base/browser/runtime-reference.json" "$base/sources.tar.gz" "$catalog"
  sha256sum "$runtime"
} > "$output/provenance.txt"
python3 tools/prototype-ui/r01/check-boundaries.py > "$output/boundaries.txt"
host=$output/host
RADIO_UI_BUILD_DIR="$host" bash tools/prototype-ui/build.sh -DRADIO_WEB_SOURCE="$catalog" > "$output/host.log" 2>&1
ctest --test-dir "$host" -N > "$output/ctest-inventory.txt"
for variant in a b; do
  RADIO_UI_BUILD_DIR="$output/arm-$variant" bash tools/prototype-ui/build-linux.sh \
    -DRADIO_DEVICE_CID=150100384753443452137d1358903400 \
    -DRADIO_MEDIA_UUID=436b6660-170a-4ad0-b345-cf950b83b59f \
    -DRADIO_STORAGE_LAYOUT=proposed-2gib \
    -DRADIO_WEB_SOURCE="$catalog" > "$output/arm-$variant.log" 2>&1
done
cmp "$output/arm-a/radio4g-ui" "$output/arm-b/radio4g-ui"
sha256sum "$output/arm-a/radio4g-ui" "$output/arm-b/radio4g-ui" "$base/app/radio4g-ui" > "$output/arm-sha256.txt"
media=$RADIONOVELLI_BUILD_ROOT/firmware/ui-prototype/media-arm/install
arm-linux-gnueabihf-gcc -static -std=c11 -Wall -Wextra -Werror -Itools/prototype-ui \
  tools/prototype-ui/tests/fm_scan_cancel_test.c tools/prototype-ui/services/fm_rds.c \
  -pthread -o "$output/scanner-arm-test"
qemu-arm "$output/scanner-arm-test" > "$output/scanner-arm.log" 2>&1
arm-linux-gnueabihf-gcc -static -std=c11 -Wall -Wextra -Werror -Itools/prototype-ui \
  tools/prototype-ui/tests/preferences_writer_test.c tools/prototype-ui/platform/preferences_writer.c \
  -Wl,--wrap=pthread_create -pthread -o "$output/preferences-arm-test"
qemu-arm "$output/preferences-arm-test" > "$output/preferences-arm.log" 2>&1
arm-linux-gnueabihf-gcc -static -std=c11 -Wall -Wextra -Werror -DSTATION_CACHE_TEST \
  -Itools/prototype-ui -I"$output/arm-a/generated" -I"$media/include" \
  tools/prototype-ui/tests/station_cache_test.c tools/prototype-ui/platform/station_cache.c \
  "$media/lib/libmbedcrypto.a" -Wl,--wrap=fstatvfs,--wrap=fstatvfs64,--wrap=fsync \
  -o "$output/cache-arm-test"
qemu-arm "$output/cache-arm-test" > "$output/cache-arm.log" 2>&1
python3 tools/prototype-ui/browser/package-triage8.py --build "$output/arm-a" --repro "$output/arm-b" --output "$output/payload-a" > "$output/package-a.log" 2>&1
python3 tools/prototype-ui/browser/package-triage8.py --build "$output/arm-a" --repro "$output/arm-b" --output "$output/payload-b" > "$output/package-b.log" 2>&1
cmp "$output/payload-a/payload.tar.gz" "$output/payload-b/payload.tar.gz"
sha256sum "$output/payload-a/payload.tar.gz" "$output/payload-b/payload.tar.gz" "$base/payload.tar.gz" > "$output/payload-sha256.txt"
python3 tools/prototype-ui/browser/verify-triage8.py "$output/payload-a" > "$output/verify.log" 2>&1
python3 tools/prototype-ui/browser/test_triage8_bundle.py "$output/payload-a" > "$output/transactions.log" 2>&1
echo "R01_VERIFY_PASS output=$output"
