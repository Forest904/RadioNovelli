#!/bin/bash
set -euo pipefail

CELLULAR=$(cd -- "$(dirname -- "$0")" && pwd)
COMMON=$(cd -- "$CELLULAR/../common" && pwd)
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
BASE_EXTRAS=${RADIONOVELLI_BASE_EXTRAS_ROOT:-$WORK/extras-bluetooth}
EXTRAS=${RADIONOVELLI_CELLULAR_EXTRAS_ROOT:-$WORK/extras-cellular}
DOWNLOADS=$WORK/downloads/cellular
APKS=$DOWNLOADS/apks
ROOT=$WORK/alpine-cellular-root
ALPINE=https://dl-cdn.alpinelinux.org/alpine/v3.23/main/armv7

[[ -d "$BASE_EXTRAS" ]] || { echo "Missing integrated baseline extras: $BASE_EXTRAS" >&2; exit 1; }
[[ ! -e "$EXTRAS" ]] || { echo "Refusing to reuse cellular extras: $EXTRAS" >&2; exit 1; }
mkdir -p "$APKS" "$EXTRAS"
cp -a "$BASE_EXTRAS/." "$EXTRAS/"

while read -r expected name; do
	file=$APKS/$name
	if [[ ! -f "$file" ]]; then
		curl -fL --retry 3 -o "$file.tmp" "$ALPINE/$name"
		mv "$file.tmp" "$file"
	fi
	echo "$expected  $file" | sha256sum -c -
done < "$CELLULAR/apk-packages.sha256"

rm -rf "$ROOT"
mkdir -p "$ROOT"
for file in "$APKS"/*.apk; do
	gzip -dc "$file" | tar --warning=no-unknown-keyword -xi -C "$ROOT"
done

mkdir -p "$EXTRAS/usr/bin" "$EXTRAS/usr/sbin" "$EXTRAS/usr/lib" "$EXTRAS/etc/ppp"
install -m 0755 "$ROOT/usr/sbin/pppd" "$EXTRAS/usr/sbin/pppd"
install -m 0755 "$ROOT/usr/sbin/chat" "$EXTRAS/usr/sbin/chat"
for library in libcrypto.so.3 libssl.so.3 libpcap.so.1 libpcap.so.1.10.7; do
	[[ ! -e "$ROOT/usr/lib/$library" ]] || cp -a "$ROOT/usr/lib/$library" "$EXTRAS/usr/lib/"
done

for script in cellular-common.sh cellular-power.sh cellular-probe.sh \
	cellular-pin.sh cellular-apn.sh cellular-chat.sh cellular-connect.sh \
	cellular-cleanup.sh; do
	install -m 0755 "$CELLULAR/$script" "$EXTRAS/usr/bin/$script"
done
install -m 0600 "$CELLULAR/cellular-options" "$EXTRAS/etc/ppp/options"
install -m 0600 "$CELLULAR/cellular.chat" "$EXTRAS/etc/ppp/cellular.chat"

arm-linux-gnueabihf-gcc -O2 -Wall -Wextra -Werror -static \
	-o "$EXTRAS/usr/bin/cellular-at" "$CELLULAR/cellular-at.c"
arm-linux-gnueabihf-gcc -O2 -Wall -Wextra -Werror -static \
	-o "$EXTRAS/usr/bin/cellular-status" "$CELLULAR/cellular-status.c"
arm-linux-gnueabihf-gcc -O2 -Wall -Wextra -Werror -static \
	-o "$EXTRAS/usr/bin/boardctl" "$COMMON/boardctl.c"
arm-linux-gnueabihf-strip "$EXTRAS/usr/bin/cellular-at" \
	"$EXTRAS/usr/bin/cellular-status" "$EXTRAS/usr/bin/boardctl"

file "$EXTRAS/usr/bin/cellular-at" "$EXTRAS/usr/bin/cellular-status" \
	"$EXTRAS/usr/sbin/pppd" "$EXTRAS/usr/sbin/chat"
arm-linux-gnueabihf-readelf -d "$EXTRAS/usr/sbin/pppd" | grep NEEDED
sha256sum "$EXTRAS/usr/bin/cellular-at" "$EXTRAS/usr/bin/cellular-status" \
	"$EXTRAS/usr/sbin/pppd" "$EXTRAS/usr/sbin/chat"
