#!/bin/bash
set -euo pipefail

BT=$(cd -- "$(dirname -- "$0")" && pwd)
COMMON=$(cd -- "$BT/../common" && pwd)
WIFI=$(cd -- "$BT/../wifi-network" && pwd)
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
BASE_EXTRAS=${RADIONOVELLI_BASE_EXTRAS_ROOT:-$WORK/extras-module4}
EXTRAS=${RADIONOVELLI_BLUETOOTH_EXTRAS_ROOT:-$WORK/extras-bluetooth}
DOWNLOADS=$WORK/downloads/bluetooth
APKS=$DOWNLOADS/apks
ROOT=$WORK/alpine-bluetooth-root
MAIN=https://dl-cdn.alpinelinux.org/alpine/v3.23/main/armv7
COMMUNITY=https://dl-cdn.alpinelinux.org/alpine/v3.23/community/armv7
TI_COMMIT=3aa1d75f3c2ae77f6e4d36194e3d281b899ab149
TI_SHA256=3e5fd8e12f2665914b9da8d70e4cad3dcd8a9cf09eb130218405dc5c6bbbc563

[[ -d "$BASE_EXTRAS" ]] || { echo "Missing module 4 extras: $BASE_EXTRAS" >&2; exit 1; }
[[ ! -e "$EXTRAS" ]] || { echo "Refusing to reuse Bluetooth extras: $EXTRAS" >&2; exit 1; }
mkdir -p "$APKS" "$EXTRAS"
cp -a "$BASE_EXTRAS/." "$EXTRAS/"

while read -r expected name; do
	file=$APKS/$name
	if [[ ! -f "$file" ]]; then
		if ! curl -fL --retry 3 -o "$file.tmp" "$MAIN/$name"; then
			curl -fL --retry 3 -o "$file.tmp" "$COMMUNITY/$name"
		fi
		mv "$file.tmp" "$file"
	fi
	echo "$expected  $file" | sha256sum -c -
done < "$BT/apk-packages.sha256"

rm -rf "$ROOT"
mkdir -p "$ROOT"
for file in "$APKS"/*.apk; do
	case $(basename "$file") in busybox-*.apk|busybox-binsh-*.apk) continue ;; esac
	gzip -dc "$file" | tar --warning=no-unknown-keyword -xi -C "$ROOT"
done

mkdir -p "$EXTRAS/lib" "$EXTRAS/usr/lib" "$EXTRAS/usr/bin" \
	"$EXTRAS/usr/share" "$EXTRAS/etc/dbus-1" \
	"$EXTRAS/lib/firmware/ti-connectivity"
cp -a "$ROOT/lib/." "$EXTRAS/lib/"
# The audited rescue BusyBox and kexec request libc.so, while Alpine armv7
# programs request libc.musl-armv7.so.1.  Point both names at the single musl
# interpreter shipped by the pinned Alpine package; do not mix libc versions.
ln -sfn ld-musl-armhf.so.1 "$EXTRAS/lib/libc.so"
cp -a "$ROOT/usr/lib/." "$EXTRAS/usr/lib/"
cp -a "$ROOT/usr/share/." "$EXTRAS/usr/share/"
[[ ! -d "$ROOT/etc/alsa" ]] || cp -a "$ROOT/etc/alsa" "$EXTRAS/etc/"

for program in bluetoothctl btmgmt dbus-daemon dbus-uuidgen bluealsa \
	bluealsa-cli aplay speaker-test; do
	source=$(find "$ROOT" -type f -name "$program" -perm -0100 | head -n 1)
	[[ -n "$source" ]] || { echo "Missing runtime program: $program" >&2; exit 1; }
	install -m 0755 "$source" "$EXTRAS/usr/bin/$program"
done
install -m 0755 "$ROOT/usr/lib/bluetooth/bluetoothd" "$EXTRAS/usr/bin/bluetoothd"

firmware=$DOWNLOADS/TIInit_11.8.32.bts
if [[ ! -f "$firmware" ]]; then
	curl -fL --retry 3 -o "$firmware" \
		"https://git.ti.com/cgit/ti-bt/service-packs/plain/initscripts/TIInit_11.8.32.bts?id=$TI_COMMIT"
fi
echo "$TI_SHA256  $firmware" | sha256sum -c -
install -m 0644 "$firmware" \
	"$EXTRAS/lib/firmware/ti-connectivity/TIInit_11.8.32.bts"
install -m 0644 "$BT/dbus-radio4g.conf" "$EXTRAS/etc/dbus-1/"
install -m 0644 "$BT/passwd" "$EXTRAS/etc/passwd"
install -m 0644 "$BT/group" "$EXTRAS/etc/group"
for script in bluetooth-start.sh bluetooth-scan.sh bluetooth-pair.sh \
	bluetooth-reconnect.sh bluetooth-audio-test.sh bluetooth-coexistence-test.sh \
	bluetooth-regression-test.sh bluetooth-cleanup.sh; do
	install -m 0755 "$BT/$script" "$EXTRAS/usr/bin/$script"
done
# Coexistence calls the Wi-Fi harness directly.  Refresh it from source instead
# of relying on the possibly older copy inherited from the module-4 extras.
install -m 0755 "$WIFI/wifi-probe.sh" "$EXTRAS/usr/bin/wifi-probe.sh"
install -m 0755 "$WIFI/wifi-cleanup.sh" "$EXTRAS/usr/bin/wifi-cleanup.sh"

arm-linux-gnueabihf-gcc -O2 -Wall -Wextra -Werror -static \
	-o "$EXTRAS/usr/bin/t4b-fm-smoke" "$BT/t4b-fm-smoke.c"
arm-linux-gnueabihf-strip "$EXTRAS/usr/bin/t4b-fm-smoke"

arm-linux-gnueabihf-gcc -O2 -Wall -Wextra -Werror -static \
	-o "$EXTRAS/usr/bin/boardctl" "$COMMON/boardctl.c"
arm-linux-gnueabihf-strip "$EXTRAS/usr/bin/boardctl"

file "$EXTRAS/usr/bin/bluetoothd" "$EXTRAS/usr/bin/bluetoothctl" \
	"$EXTRAS/usr/bin/bluealsa" "$EXTRAS/usr/bin/speaker-test" \
	"$EXTRAS/usr/bin/t4b-fm-smoke"
sha256sum "$EXTRAS/lib/firmware/ti-connectivity/TIInit_11.8.32.bts"
