#!/usr/bin/env bash
# Offline, static audio-only dependency build. Outputs stay outside Git.
set -euo pipefail
SOURCE=$(cd -- "$(dirname -- "$0")" && pwd)
REPO=$(cd -- "$SOURCE/../.." && pwd)
DEPS=$REPO/firmware/ui-prototype/deps
TARGET=${1:?host or arm}
case "$TARGET" in host) CC=gcc; CROSS=(--disable-x86asm);; arm) CC=arm-linux-gnueabihf-gcc; CROSS=(--enable-cross-compile --cross-prefix=arm-linux-gnueabihf- --arch=arm --cpu=cortex-a9 --target-os=linux);; *) exit 2;; esac
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}/firmware/ui-prototype/media-$TARGET
export SOURCE_DATE_EPOCH=1750000000
mkdir -p "$WORK"
cd "$DEPS"
echo '6136812ea6d4e68bdba27e33c2a94382711cdf4f8602ffef056ff792bd6f9818  ffmpeg-8.0.3.tar.xz' | sha256sum -c -
echo 'a7e8bcbec0e6f761b4af24f25677626b35f762f68eef79c08677a363212d11f6  mbedtls-3.6.7.tar.bz2' | sha256sum -c -
tar -xf ffmpeg-8.0.3.tar.xz -C "$WORK"
tar -xf mbedtls-3.6.7.tar.bz2 -C "$WORK"
PREFIX=$WORK/install
cmake -S "$WORK/mbedtls-3.6.7" -B "$WORK/tls-build" -G Ninja \
  -DCMAKE_C_COMPILER="$CC" -DCMAKE_BUILD_TYPE=MinSizeRel -DCMAKE_INSTALL_PREFIX="$PREFIX" \
  -DENABLE_PROGRAMS=OFF -DENABLE_TESTING=OFF -DUSE_SHARED_MBEDTLS_LIBRARY=OFF \
  -DCMAKE_C_FLAGS="-ffile-prefix-map=$WORK=/radio4g/media"
cmake --build "$WORK/tls-build" --parallel "${JOBS:-8}"
cmake --install "$WORK/tls-build"
# Enforce certificate/hostname verification for *every* nested HLS/redirect TLS open.
# The callback gates trust in wall time; it is supplied by the isolated decoder.
python3 "$SOURCE/patch-web-ffmpeg.py" "$WORK/ffmpeg-8.0.3"
mkdir -p "$WORK/ff-build"
cd "$WORK/ff-build"
PKG_CONFIG_LIBDIR="$PREFIX/lib/pkgconfig" "$WORK/ffmpeg-8.0.3/configure" \
  --prefix="$PREFIX" "${CROSS[@]}" --cc="$CC" --disable-autodetect \
  --disable-everything --disable-programs --disable-doc --disable-debug \
  --disable-avdevice --enable-avfilter --enable-filter=abuffer,abuffersink,aformat,aresample,equalizer,volume --disable-swscale \
  --enable-network --enable-static --disable-shared \
  --enable-small --enable-mbedtls --enable-version3 --enable-pthreads \
  --enable-avformat --enable-avcodec --enable-swresample \
  --enable-decoder=mp3float,aac,aac_latm,pcm_u8,pcm_s16le,pcm_s24le,pcm_s32le,pcm_f32le \
  --enable-parser=mpegaudio,aac,aac_latm \
  --enable-demuxer=mp3,aac,mov,mpegts,hls,wav \
  --enable-protocol=http,https,tcp,tls \
  --extra-cflags="-I$PREFIX/include -ffile-prefix-map=$WORK=/radio4g/media" \
  --extra-ldflags="-L$PREFIX/lib" --extra-libs='-lpthread -lm' \
  --pkg-config-flags=--static
make -j"${JOBS:-8}"
make install
cp config.h config_components.h "$PREFIX/"
mkdir -p "$PREFIX/licenses"
cp "$WORK/ffmpeg-8.0.3/COPYING.LGPLv3" "$PREFIX/licenses/FFmpeg-LGPLv3.txt"
cp "$WORK/mbedtls-3.6.7/LICENSE" "$PREFIX/licenses/mbedTLS-LICENSE.txt"
python3 "$SOURCE/web-media-manifest.py" create "$PREFIX"
printf '%s\n' "$PREFIX"
