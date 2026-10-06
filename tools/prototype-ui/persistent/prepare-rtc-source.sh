#!/bin/bash
# Copy shared sources before removing the later ram23 CSI diagnostic.
set -euo pipefail
HERE=$(cd -- "$(dirname -- "$0")" && pwd)
REPO=$(cd "$HERE/../../.." && pwd)
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
test ! -e "$WORK/linux-u28a-rtc"
cp -a --reflink=auto "$WORK/linux-6.18.52" "$WORK/linux-u28a-rtc"
# The ram13q CSI source predates both the camera register audit and testgen.
tar -xOf "$WORK/downloads/linux-6.18.52.tar.xz" \
    linux-6.18.52/drivers/gpu/ipu-v3/ipu-csi.c \
    > "$WORK/linux-u28a-rtc/drivers/gpu/ipu-v3/ipu-csi.c"
# check-rtc-baseline.sh must reproduce the original zImage before deployment.
