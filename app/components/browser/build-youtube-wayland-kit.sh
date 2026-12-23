#!/usr/bin/env bash
set -euo pipefail

if [[ $# != 2 ]]; then
    echo "Usage: $0 WESTON_13_DEVELOPMENT_SYSROOT NEW_OUTPUT" >&2
    exit 2
fi

source_dir=$(cd -- "$(dirname -- "$0")" && pwd)
sysroot=$(realpath -- "$1")
output=$(realpath -m -- "$2")
compiler=${CC:-arm-linux-gnueabihf-gcc}
scanner=${WAYLAND_SCANNER:-wayland-scanner}
triplet=$("$compiler" -dumpmachine)
export PKG_CONFIG_LIBDIR="$sysroot/usr/lib/$triplet/pkgconfig:$sysroot/usr/share/pkgconfig"
export PKG_CONFIG_SYSROOT_DIR="$sysroot"
unset PKG_CONFIG_PATH
pkg-config --exact-version=13.0.0 libweston-13
protocol="$sysroot/usr/share/wayland-protocols/stable/xdg-shell/xdg-shell.xml"
test -r "$protocol"
mkdir -- "$output"
"$scanner" client-header "$protocol" "$output/xdg-shell-client.h"
"$scanner" private-code "$protocol" "$output/xdg-shell.c"

shell_options=$(pkg-config --cflags --libs libweston-13 wayland-server)
client_options=$(pkg-config --cflags --libs wayland-client)
kms_options=$(pkg-config --cflags --libs libdrm)
read -r -a shell_flags <<< "$shell_options"
read -r -a client_flags <<< "$client_options"
read -r -a kms_flags <<< "$kms_options"
build_flags=(-O2 -Wall -Wextra -Werror -fno-common
    "-ffile-prefix-map=$source_dir=/radio4g/browser" "-ffile-prefix-map=$output=/radio4g/kit"
    "-Wl,-rpath-link,$sysroot/usr/lib/$triplet" "-Wl,-rpath-link,$sysroot/lib/$triplet")
"$compiler" "${build_flags[@]}" -fPIC -shared -Wl,-z,defs "$source_dir/youtube_shell.c" \
    "${shell_flags[@]}" -o "$output/radio4g-youtube-shell.so"
"$compiler" "${build_flags[@]}" -I"$output" "$source_dir/youtube_controls.c" "$output/xdg-shell.c" \
    "${client_flags[@]}" -o "$output/radio4g-youtube-controls"
"$compiler" "${build_flags[@]}" "$source_dir/youtube_kms.c" \
    "${kms_flags[@]}" -o "$output/radio4g-youtube-kms"
