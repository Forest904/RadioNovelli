#!/usr/bin/env bash
set -euo pipefail
SOURCE=$(cd -- "$(dirname -- "$0")/../.." && pwd)
REPO=$(cd -- "$SOURCE/.." && pwd)
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
BUILD=${RADIO_UI_BUILD_DIR:-$WORK/firmware/ui-prototype/build-u05-arm}
export SOURCE_DATE_EPOCH=1750000000
cmake -S "$SOURCE" -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$SOURCE/cmake/arm-linux.cmake" \
    -DRADIO_UI_LINUX=ON -DBUILD_TESTING=OFF \
    -DRADIO_DEPS_DIR="$REPO/firmware/ui-prototype/deps" "$@"
cmake --build "$BUILD" --parallel "${JOBS:-8}"
file "$BUILD/radio4g-ui"
