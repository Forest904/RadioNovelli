#!/bin/bash
set -euo pipefail

CAMERA=$(cd -- "$(dirname -- "$0")" && pwd)
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
BASE_EXTRAS=${RADIONOVELLI_BASE_EXTRAS_ROOT:-$WORK/extras-cellular}
EXTRAS=${RADIONOVELLI_CAMERA_EXTRAS_ROOT:-$WORK/extras-camera}
DOWNLOADS=$WORK/downloads/camera
APKS=$DOWNLOADS/apks
ROOT=$(mktemp -d "$WORK/alpine-camera-root.XXXXXX")
MAIN=https://dl-cdn.alpinelinux.org/alpine/v3.23/main/armv7
COMMUNITY=https://dl-cdn.alpinelinux.org/alpine/v3.23/community/armv7

[[ -d "$BASE_EXTRAS" ]] || { echo "Missing integrated baseline extras: $BASE_EXTRAS" >&2; exit 1; }
[[ ! -e "$EXTRAS" ]] || { echo "Refusing to reuse camera extras: $EXTRAS" >&2; exit 1; }
mkdir -p "$APKS" "$EXTRAS"
cp -a "$BASE_EXTRAS/." "$EXTRAS/"

while read -r expected name; do
	file=$APKS/$name
	if [[ ! -f "$file" ]]; then
		case $name in
		libstdc++-*) base=$MAIN ;;
		*) base=$COMMUNITY ;;
		esac
		curl -fL --retry 3 -o "$file.tmp" "$base/$name"
		mv "$file.tmp" "$file"
	fi
	echo "$expected  $file" | sha256sum -c -
done < "$CAMERA/apk-packages.sha256"

while read -r expected name; do
	file=$APKS/$name
	gzip -dc "$file" | tar --warning=no-unknown-keyword -xi -C "$ROOT"
done < "$CAMERA/apk-packages.sha256"

mkdir -p "$EXTRAS/usr/bin" "$EXTRAS/usr/lib"
cp -a "$ROOT/usr/lib/." "$EXTRAS/usr/lib/"
for program in media-ctl v4l2-ctl; do
	source=$(find "$ROOT" -type f -name "$program" -perm -0100 | head -n 1)
	[[ -n "$source" ]] || { echo "Missing runtime program: $program" >&2; exit 1; }
	install -m 0755 "$source" "$EXTRAS/usr/bin/$program"
done
for script in camera-safe-check.sh camera-preflight.sh camera-start.sh camera-capture.sh camera-cleanup.sh camera-photo-export.sh; do
	install -m 0755 "$CAMERA/$script" "$EXTRAS/usr/bin/$script"
done

file "$EXTRAS/usr/bin/media-ctl" "$EXTRAS/usr/bin/v4l2-ctl"
arm-linux-gnueabihf-readelf -d "$EXTRAS/usr/bin/v4l2-ctl" | grep NEEDED
sha256sum "$EXTRAS/usr/bin/media-ctl" "$EXTRAS/usr/bin/v4l2-ctl"
