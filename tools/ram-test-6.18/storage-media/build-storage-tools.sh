#!/bin/sh
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
OUT=${1:?usage: build-storage-tools.sh OUTPUT-DIR}
CC=${CROSS_COMPILE:-arm-linux-gnueabihf-}gcc
mkdir -p "$OUT/usr/bin"
"$CC" -Os -static -s -Wall -Wextra -Werror \
    -o "$OUT/usr/bin/cd-audio-extract" "$HERE/cd-audio-extract.c"
"$CC" -Os -static -s -Wall -Wextra -Werror \
    -o "$OUT/usr/bin/optical-control" "$HERE/optical-control.c"
"$CC" -Os -static -s -Wall -Wextra -Werror \
    -o "$OUT/usr/bin/block-readonly" "$HERE/block-readonly.c"
TINYALSA=${TINYALSA_ROOT:-${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}/tinyalsa}
"$CC" -Os -static -s -Wall -Wextra -Werror -I"$TINYALSA/include" \
    -o "$OUT/usr/bin/cd-audio-pcm" "$HERE/cd-audio-pcm.c" \
    "$TINYALSA/src/libtinyalsa.a"
