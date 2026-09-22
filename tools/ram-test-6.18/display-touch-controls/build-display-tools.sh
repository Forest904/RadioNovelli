#!/bin/bash
set -euo pipefail

INPUTS=$(cd -- "$(dirname -- "$0")" && pwd)
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
BASE_EXTRAS=${RADIONOVELLI_BASE_EXTRAS_ROOT:-$WORK/extras-wifi}
EXTRAS=${RADIONOVELLI_DISPLAY_EXTRAS_ROOT:-$WORK/extras-display}

[[ -d "$BASE_EXTRAS" ]] || {
	echo "Missing validated baseline extras: $BASE_EXTRAS" >&2
	exit 1
}
[[ ! -e "$EXTRAS" ]] || {
	echo "Refusing to reuse display extras directory: $EXTRAS" >&2
	exit 1
}

mkdir -p "$EXTRAS"
cp -a "$BASE_EXTRAS/." "$EXTRAS/"
mkdir -p "$EXTRAS/usr/bin"
arm-linux-gnueabihf-gcc -O2 -Wall -Wextra -Werror -static \
	-o "$EXTRAS/usr/bin/fb-test-pattern" "$INPUTS/fb-test-pattern.c"
arm-linux-gnueabihf-strip "$EXTRAS/usr/bin/fb-test-pattern"
install -m 0755 "$INPUTS/display-probe.sh" "$EXTRAS/usr/bin/display-probe.sh"
file "$EXTRAS/usr/bin/fb-test-pattern"
