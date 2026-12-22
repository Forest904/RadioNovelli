#!/usr/bin/env bash
set -euo pipefail
SOURCE=$(cd -- "$(dirname -- "$0")/../.." && pwd)
REPO=$(cd -- "$SOURCE/.." && pwd)
DEPS=$REPO/firmware/ui-prototype/deps
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
BUILD=${RADIO_UI_BUILD_DIR:-$WORK/firmware/ui-prototype/build-u04}
export SOURCE_DATE_EPOCH=1750000000
cmake -S "$SOURCE" -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DRADIO_DEPS_DIR="$DEPS" "$@"
cmake --build "$BUILD" --parallel "${JOBS:-8}"
ctest --test-dir "$BUILD" --output-on-failure
printf 'Simulator: %s/radio4g-sim\n' "$BUILD"
