#!/usr/bin/env bash
set -euo pipefail
app=$(cd -- "$(dirname -- "$0")/.." && pwd)
root=${RADIONOVELLI_BUILD_ROOT:?Set RADIONOVELLI_BUILD_ROOT}
profile=${1:?Use host or arm}
archive=$(realpath -- "${2:?Provide the verified libjpeg-turbo 2.1.5 source archive}")
toolchain=()
case "$profile" in
    host) ;;
    arm) toolchain=(-DCMAKE_TOOLCHAIN_FILE="$app/cmake/arm-linux.cmake") ;;
    *) exit 2 ;;
esac
sha=254f3642b04e309fee775123133c6464181addc150499561020312ec61c1bf7c
[[ $(sha256sum < "$archive") == "$sha  -" ]]
work=${root}/firmware/ui-prototype/youtube-jpeg-turbo-"$profile"
mkdir -p "$work"
if [[ ! -f "$work/source/CMakeLists.txt" ]]; then
    mkdir "$work/source"
    tar -xf "$archive" -C "$work/source" --strip-components=1
fi
cd "$work"
cmake -S "$work/source" -B "$work/build" -G Ninja "${toolchain[@]}" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$work/install" \
    -DCMAKE_INSTALL_LIBDIR="$work/install/lib" -DENABLE_SHARED=OFF -DENABLE_STATIC=ON -DWITH_TURBOJPEG=OFF
cmake --build "$work/build" --parallel "${JOBS:-8}"
cmake --install "$work/build"
