#!/bin/bash
set -euo pipefail

MEDIA=$(cd -- "$(dirname -- "$0")" && pwd)
COMMON=$(cd -- "$MEDIA/../common" && pwd)
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
BASE_EXTRAS=${RADIONOVELLI_BASE_EXTRAS_ROOT:-$WORK/extras-module3}
EXTRAS=${RADIONOVELLI_MODULE4_EXTRAS_ROOT:-$WORK/extras-module4}

[[ -d "$BASE_EXTRAS" ]] || { echo "Missing module 3 extras: $BASE_EXTRAS" >&2; exit 1; }
[[ ! -e "$EXTRAS" ]] || { echo "Refusing to reuse module 4 extras: $EXTRAS" >&2; exit 1; }
mkdir -p "$EXTRAS"
cp -a "$BASE_EXTRAS/." "$EXTRAS/"
arm-linux-gnueabihf-gcc -O2 -Wall -Wextra -Werror -static \
	-o "$EXTRAS/usr/bin/boardctl" "$COMMON/boardctl.c"
arm-linux-gnueabihf-strip "$EXTRAS/usr/bin/boardctl"
"$MEDIA/build-storage-tools.sh" "$EXTRAS"
for script in optical-probe.sh optical-cleanup.sh cd-audio-export.sh \
    cd-audio-approve.sh cd-audio-dry-run.sh cd-audio-play.sh dvd-read-test.sh \
    microsd-probe.sh microsd-read-test.sh microsd-cleanup.sh; do
	install -m 0755 "$MEDIA/$script" "$EXTRAS/usr/bin/$script"
done
file "$EXTRAS/usr/bin/boardctl" "$EXTRAS/usr/bin/cd-audio-extract" \
    "$EXTRAS/usr/bin/optical-control" "$EXTRAS/usr/bin/cd-audio-pcm" \
    "$EXTRAS/usr/bin/block-readonly"
