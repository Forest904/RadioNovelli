#!/bin/bash
set -euo pipefail

MODULE3=$(cd -- "$(dirname -- "$0")" && pwd)
TOOLS=$(cd -- "$MODULE3/.." && pwd)
COMMON=$TOOLS/common
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
BASE_EXTRAS=${RADIONOVELLI_BASE_EXTRAS_ROOT:-$WORK/extras-display}
EXTRAS=${RADIONOVELLI_MODULE3_EXTRAS_ROOT:-$WORK/extras-module3}

[[ -d "$BASE_EXTRAS" ]] || { echo "Missing display extras: $BASE_EXTRAS" >&2; exit 1; }
[[ ! -e "$EXTRAS" ]] || { echo "Refusing to reuse module 3 extras: $EXTRAS" >&2; exit 1; }
mkdir -p "$EXTRAS"
cp -a "$BASE_EXTRAS/." "$EXTRAS/"
install -m 0755 "$COMMON/init" "$EXTRAS/init"
mkdir -p "$EXTRAS/usr/bin"
arm-linux-gnueabihf-gcc -Os -Wall -Wextra -Werror -fno-builtin \
	-fno-stack-protector -nostdlib -static -Wl,-e,_start -Wl,--build-id=none \
	-o "$EXTRAS/usr/bin/backlight-gpio-low" \
	"$MODULE3/backlight-gpio-low.c"
arm-linux-gnueabihf-strip "$EXTRAS/usr/bin/backlight-gpio-low"
arm-linux-gnueabihf-gcc -O2 -Wall -Wextra -Werror -static \
	-o "$EXTRAS/usr/bin/boardctl" "$COMMON/boardctl.c"
arm-linux-gnueabihf-strip "$EXTRAS/usr/bin/boardctl"
for source in input-event-dump touch-event-dump pca9685-safe; do
	arm-linux-gnueabihf-gcc -O2 -Wall -Wextra -Werror -static \
		-o "$EXTRAS/usr/bin/$source" "$MODULE3/$source.c"
	arm-linux-gnueabihf-strip "$EXTRAS/usr/bin/$source"
done
for script in backlight-test.sh module3-probe.sh module3-cleanup.sh; do
	install -m 0755 "$MODULE3/$script" "$EXTRAS/usr/bin/$script"
done
file "$EXTRAS/usr/bin/boardctl" "$EXTRAS/usr/bin/backlight-gpio-low" \
	"$EXTRAS/usr/bin/input-event-dump" \
	"$EXTRAS/usr/bin/touch-event-dump" "$EXTRAS/usr/bin/pca9685-safe"
