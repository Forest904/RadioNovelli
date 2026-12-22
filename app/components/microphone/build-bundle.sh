#!/usr/bin/env bash
# Offline build only. No serial access, flashing, mount or target selection.
set -euo pipefail
SOURCE=$(cd -- "$(dirname -- "$0")" && pwd)
REPO=$(cd -- "$SOURCE/../../.." && pwd)
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
OUTPUT=${1:?new absolute output directory}
mkdir "$OUTPUT"
ARM=${RADIO_MIC_ARM_BUILD:-$WORK/firmware/ui-prototype/build-u05-arm}
REPRO=${RADIO_MIC_REPRO_BUILD:-$WORK/firmware/ui-prototype/build-microphone-repro-arm}
HOST=${RADIO_MIC_HOST_BUILD:-$WORK/firmware/ui-prototype/build-camera-final-host}
RADIO_UI_BUILD_DIR="$ARM" bash "$SOURCE/../../scripts/build/build-linux.sh" >"$OUTPUT/build-arm.log" 2>&1
RADIO_UI_BUILD_DIR="$REPRO" bash "$SOURCE/../../scripts/build/build-linux.sh" >"$OUTPUT/build-repro-arm.log" 2>&1
for name in radio4g-ui radio4g-microphone; do cmp "$ARM/$name" "$REPRO/$name"; done
RADIO_UI_BUILD_DIR="$HOST" bash "$SOURCE/../../scripts/build/build.sh" >"$OUTPUT/build-host-tests.log" 2>&1
qemu-arm "$ARM/radio4g-ui" --microphone-api
qemu-arm "$ARM/radio4g-microphone" --api
qemu-arm "$ARM/radio4g-microphone" inspect "$REPO/firmware/evidence/serial/2026-09-22T-microphone-bringup/microphone.wav" >"$OUTPUT/historical-arm-inspect.txt"
mkdir "$OUTPUT/render"
SDL_VIDEODRIVER=dummy "$HOST/radio4g-sim" --microphone-test "$OUTPUT/render" >"$OUTPUT/ui-test.log"
python3 "$SOURCE/package.py" --app-build "$ARM" --output "$OUTPUT/bundle"
python3 "$SOURCE/package.py" --app-build "$REPRO" --output "$OUTPUT/repro"
python3 "$SOURCE/verify.py" "$OUTPUT/bundle" "$OUTPUT/repro" >"$OUTPUT/verification.log"
printf 'Offline microphone candidate verified: %s/bundle\n' "$OUTPUT"
