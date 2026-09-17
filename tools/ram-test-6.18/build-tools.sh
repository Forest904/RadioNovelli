#!/bin/bash
set -euo pipefail
INPUTS=$(cd -- "$(dirname -- "$0")" && pwd)
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
TINYALSA=${TINYALSA_ROOT:-$WORK/tinyalsa}
EXTRAS=${RADIONOVELLI_EXTRAS_ROOT:-$WORK/extras-ram3}
python3 "$INPUTS/patch-tinyalsa.py" "$TINYALSA"
cd "$TINYALSA"
make -C src -j8 CROSS_COMPILE=arm-linux-gnueabihf- CFLAGS='-O2 -Wno-error=stringop-truncation' TINYALSA_VERSION_MAJOR=2 TINYALSA_VERSION=2.0.0 libtinyalsa.a
make -C utils -j8 CROSS_COMPILE=arm-linux-gnueabihf- LDFLAGS='-static -L ../src' tinyplay tinycap tinymix tinypcminfo
mkdir -p "$EXTRAS/usr/bin"
for t in tinyplay tinycap tinymix tinypcminfo; do
 arm-linux-gnueabihf-strip utils/$t
 cp utils/$t "$EXTRAS/usr/bin/"
done
file "$EXTRAS/usr/bin/"*
