#!/usr/bin/env bash
set -euo pipefail
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
BUILD=${RADIO_UI_BUILD_DIR:-$WORK/firmware/ui-prototype/build-u04}
export SDL_VIDEODRIVER=${SDL_VIDEODRIVER:-x11}
export SDL_RENDER_DRIVER=software
exec "$BUILD/radio4g-sim" "$@"
