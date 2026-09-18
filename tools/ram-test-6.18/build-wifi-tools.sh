#!/bin/bash
set -euo pipefail

INPUTS=$(cd -- "$(dirname -- "$0")" && pwd)
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
DOWNLOADS=$WORK/downloads/wifi
PREFIX=$WORK/wifi-toolchain
EXTRAS=${RADIONOVELLI_WIFI_EXTRAS_ROOT:-$WORK/extras-wifi}
BASE_EXTRAS=${RADIONOVELLI_BASE_EXTRAS_ROOT:-$WORK/extras-ram4}

LIBNL_VERSION=3.11.0
LIBNL_SHA256=2a56e1edefa3e68a7c00879496736fdbf62fc94ed3232c0baba127ecfa76874d
WPA_VERSION=2.11
WPA_SHA256=912ea06f74e30a8e36fbb68064d6cdff218d8d591db0fc5d75dee6c81ac7fc0a
WL18XX_FW_COMMIT=02ba63ab065141ade1c7b9bd88264a6eb4bb6b7f
WL18XX_FW_SHA256=42e7f060c0731e59c7ad5fb6bca7ccceae61e706e7e2bcec15b43cffe135e8d6
TI_UTILS_COMMIT=7325bf0b7b2d462e334437d2c7f9198d0ac55ce2

mkdir -p "$DOWNLOADS" "$PREFIX" "$EXTRAS/usr/bin" "$EXTRAS/lib/firmware/ti-connectivity"
[[ -d "$BASE_EXTRAS" ]] || { echo "Missing validated baseline extras: $BASE_EXTRAS" >&2; exit 1; }
cp -a "$BASE_EXTRAS/." "$EXTRAS/"

fetch_checked() {
	local url=$1 output=$2 expected=$3
	if [[ ! -f "$output" ]]; then
		curl -fL --retry 3 -o "$output" "$url"
	fi
	echo "$expected  $output" | sha256sum -c -
}

fetch_checked \
	"https://github.com/thom311/libnl/releases/download/libnl3_11_0/libnl-${LIBNL_VERSION}.tar.gz" \
	"$DOWNLOADS/libnl-${LIBNL_VERSION}.tar.gz" "$LIBNL_SHA256"
fetch_checked \
	"https://w1.fi/releases/wpa_supplicant-${WPA_VERSION}.tar.gz" \
	"$DOWNLOADS/wpa_supplicant-${WPA_VERSION}.tar.gz" "$WPA_SHA256"
fetch_checked \
	"https://git.ti.com/cgit/wilink8-wlan/wl18xx_fw/plain/wl18xx-fw-4.bin?id=${WL18XX_FW_COMMIT}" \
	"$DOWNLOADS/wl18xx-fw-4.bin" "$WL18XX_FW_SHA256"

LIBNL_SRC=$WORK/libnl-${LIBNL_VERSION}
if [[ ! -d "$LIBNL_SRC" ]]; then
	tar -xzf "$DOWNLOADS/libnl-${LIBNL_VERSION}.tar.gz" -C "$WORK"
fi
if [[ ! -f "$PREFIX/lib/libnl-genl-3.a" ]]; then
	(
		cd "$LIBNL_SRC"
		./configure --host=arm-linux-gnueabihf --prefix="$PREFIX" \
			--enable-static --disable-shared --disable-cli
		make -j"${JOBS:-8}"
		make install
	)
fi

WPA_SRC=$WORK/wpa_supplicant-${WPA_VERSION}
if [[ ! -d "$WPA_SRC" ]]; then
	tar -xzf "$DOWNLOADS/wpa_supplicant-${WPA_VERSION}.tar.gz" -C "$WORK"
fi
cp "$INPUTS/wpa_supplicant.config" "$WPA_SRC/wpa_supplicant/.config"
(
	cd "$WPA_SRC/wpa_supplicant"
	export PKG_CONFIG_PATH="$PREFIX/lib/pkgconfig"
	make clean
	make -j"${JOBS:-8}" CC=arm-linux-gnueabihf-gcc \
		EXTRA_CFLAGS="-O2 -I$PREFIX/include/libnl3" \
		LDFLAGS="-static -L$PREFIX/lib" wpa_supplicant wpa_cli
	arm-linux-gnueabihf-strip wpa_supplicant wpa_cli
	cp wpa_supplicant wpa_cli "$EXTRAS/usr/bin/"
)

TI_UTILS=$WORK/18xx-ti-utils
if [[ ! -d "$TI_UTILS/.git" ]]; then
	git clone https://git.ti.com/git/wilink8-wlan/18xx-ti-utils.git "$TI_UTILS"
fi
[[ $(git -C "$TI_UTILS" rev-parse HEAD) == "$TI_UTILS_COMMIT" ]] || {
	echo "18xx-ti-utils must be at $TI_UTILS_COMMIT" >&2
	exit 1
}
make -C "$TI_UTILS/wlconf"
(
	cd "$TI_UTILS/wlconf"
	./wlconf \
		-i wl18xx-conf-default.bin \
		-o "$EXTRAS/lib/firmware/ti-connectivity/wl18xx-conf.bin" \
		-I official_inis/WL1837MOD_INI_FCC_CE.ini || \
		[[ -s "$EXTRAS/lib/firmware/ti-connectivity/wl18xx-conf.bin" ]]
)

cp "$DOWNLOADS/wl18xx-fw-4.bin" "$EXTRAS/lib/firmware/ti-connectivity/"
cp "$INPUTS/wifi-probe.sh" "$INPUTS/wifi-cleanup.sh" \
	"$INPUTS/udhcpc-radio4g.sh" "$EXTRAS/usr/bin/"
chmod 0755 "$EXTRAS/usr/bin/"*

file "$EXTRAS/usr/bin/wpa_supplicant" "$EXTRAS/usr/bin/wpa_cli"
sha256sum \
	"$EXTRAS/usr/bin/wpa_supplicant" \
	"$EXTRAS/usr/bin/wpa_cli" \
	"$EXTRAS/lib/firmware/ti-connectivity/wl18xx-fw-4.bin" \
	"$EXTRAS/lib/firmware/ti-connectivity/wl18xx-conf.bin"
