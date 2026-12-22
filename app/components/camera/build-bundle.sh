#!/usr/bin/env bash
# Offline only. Existing pinned dependencies and r8/U27/ram24 artifacts required.
set -euo pipefail
SOURCE=$(cd -- "$(dirname -- "$0")" && pwd)
REPO=$(cd -- "$SOURCE/../../.." && pwd)
OUTPUT=${1:?new absolute output directory}
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
ARM=${RADIO_CAMERA_ARM_BUILD:-$WORK/firmware/ui-prototype/build-camera-final-arm}
HOST=${RADIO_CAMERA_HOST_BUILD:-$WORK/firmware/ui-prototype/build-camera-final-host}
mkdir -p "$OUTPUT"
RADIO_UI_BUILD_DIR="$ARM" bash "$SOURCE/../../scripts/build/build-linux.sh" > "$OUTPUT/build-arm.log" 2>&1
RADIO_UI_BUILD_DIR="$HOST" bash "$SOURCE/../../scripts/build/build.sh" > "$OUTPUT/build-host-tests.log" 2>&1
qemu-arm "$ARM/radio4g-ui" --camera-api
python3 "$SOURCE/prepare-inputs.py" --app-build "$ARM" --output "$OUTPUT/inputs"
python3 "$SOURCE/package.py" --kernel-build "$OUTPUT/inputs/kernel" --app-build "$OUTPUT/inputs/app" --output "$OUTPUT/bundle"
python3 "$SOURCE/package.py" --kernel-build "$OUTPUT/inputs/kernel" --app-build "$OUTPUT/inputs/app" --output "$OUTPUT/repro"
python3 "$SOURCE/verify-bundle.py" "$OUTPUT/bundle" "$OUTPUT/repro"
