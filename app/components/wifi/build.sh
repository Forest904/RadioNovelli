#!/usr/bin/env bash
# New static userspace only. Never alter the qualified RAM Wi-Fi build.
set -euo pipefail
SOURCE=$(cd -- "$(dirname -- "$0")" && pwd)
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
ROOT=$WORK/firmware/ui-prototype/wifi-r7
CACHE=$WORK/downloads/wifi-r7
PREFIX=$ROOT/install
export SOURCE_DATE_EPOCH=1750000000
mkdir -p "$ROOT" "$CACHE" "$PREFIX/bin" "$PREFIX/licenses"
fetch() {
  local name=$1 url=$2 hash=$3
  [[ -f "$CACHE/$name" ]] || curl -fL --retry 3 "$url" -o "$CACHE/$name"
  echo "$hash  $CACHE/$name" | sha256sum -c -
}
fetch wpa_supplicant-2.12.tar.gz https://w1.fi/releases/wpa_supplicant-2.12.tar.gz 08e23937e16d0155e55cab2b51f51fbe10d80a1aa91c4e15442645059b737ef6
fetch openssl-3.5.8.tar.gz https://github.com/openssl/openssl/releases/download/openssl-3.5.8/openssl-3.5.8.tar.gz a8f84a39918ec6415ce765d9b429d313ba97b8143169c172e734b9514464f5b2
has_pthread_locks() {
  arm-linux-gnueabihf-nm -A "$PREFIX/lib/libcrypto.a" 2>/dev/null |
    grep 'threads_pthread.o:.* T CRYPTO_THREAD_lock_new$' >/dev/null
}
is_static_arm() {
  local headers dynamic
  headers=$(arm-linux-gnueabihf-readelf -lW "$1") || return
  dynamic=$(arm-linux-gnueabihf-readelf -dW "$1") || return
  [[ "$headers" != *INTERP* && "$dynamic" != *NEEDED* ]]
}
if [[ ! -f "$PREFIX/lib/libssl.a" || ! -x "$PREFIX/bin/openssl" ]] ||
   ! has_pthread_locks || ! is_static_arm "$PREFIX/bin/openssl"; then
  tar -xf "$CACHE/openssl-3.5.8.tar.gz" -C "$ROOT"
  (
    cd "$ROOT/openssl-3.5.8"
    ./Configure linux-armv4 --cross-compile-prefix=arm-linux-gnueabihf- \
      --prefix="$PREFIX" --libdir=lib threads no-shared no-tests no-module \
      -ffile-prefix-map="$ROOT"=/radio4g/wifi
    # Apply -static at link time. Configure interprets it as no-threads.
    make -j"${JOBS:-8}" LDFLAGS=-static
    make install_sw
  )
fi
has_pthread_locks
echo '2a56e1edefa3e68a7c00879496736fdbf62fc94ed3232c0baba127ecfa76874d'"  $WORK/downloads/wifi/libnl-3.11.0.tar.gz" | sha256sum -c -
if [[ ! -f "$PREFIX/lib/libnl-genl-3.a" ]]; then
  tar -xf "$WORK/downloads/wifi/libnl-3.11.0.tar.gz" -C "$ROOT"
  (
    cd "$ROOT/libnl-3.11.0"
    ./configure --host=arm-linux-gnueabihf --prefix="$PREFIX" --enable-static --disable-shared --disable-cli
    make -j"${JOBS:-8}"
    make install
  )
fi
tar -xf "$CACHE/wpa_supplicant-2.12.tar.gz" -C "$ROOT"
cp "$SOURCE/wpa_supplicant.config" "$ROOT/wpa_supplicant-2.12/wpa_supplicant/.config"
(
  cd "$ROOT/wpa_supplicant-2.12/wpa_supplicant"
  export PKG_CONFIG_LIBDIR="$PREFIX/lib/pkgconfig"
  make clean
  make -j"${JOBS:-8}" CC=arm-linux-gnueabihf-gcc \
    EXTRA_CFLAGS="-O2 -I$PREFIX/include -I$PREFIX/include/libnl3 -ffile-prefix-map=$ROOT=/radio4g/wifi" \
    LDFLAGS="-static -L$PREFIX/lib" wpa_supplicant wpa_cli
  install -m 0755 wpa_supplicant wpa_cli "$PREFIX/bin/"
)
for binary in wpa_supplicant wpa_cli openssl; do
  is_static_arm "$PREFIX/bin/$binary"
  arm-linux-gnueabihf-strip "$PREFIX/bin/$binary"
done
cp "$ROOT/wpa_supplicant-2.12/COPYING" "$PREFIX/licenses/wpa_supplicant.txt"
cp "$ROOT/openssl-3.5.8/LICENSE.txt" "$PREFIX/licenses/OpenSSL.txt"
cp "$ROOT/libnl-3.11.0/COPYING" "$PREFIX/licenses/libnl.txt"
cp "$SOURCE/wpa_supplicant.config" "$PREFIX/"
qemu-arm "$PREFIX/bin/wpa_supplicant" -v
qemu-arm "$PREFIX/bin/wpa_cli" -v
qemu-arm "$PREFIX/bin/openssl" version
(cd "$PREFIX"; sha256sum bin/wpa_supplicant bin/wpa_cli bin/openssl wpa_supplicant.config licenses/* > SHA256SUMS)
