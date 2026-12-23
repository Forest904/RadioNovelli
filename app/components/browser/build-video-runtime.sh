#!/usr/bin/env bash
# Prepare a new offline system-candidate component in the WSL build root.
set -euo pipefail
source_dir=$(cd -- "$(dirname -- "$0")" && pwd)
work=$(realpath "${RADIONOVELLI_BUILD_ROOT:?}")
baseline=${1:?baseline runtime.squashfs}
packages=${2:?directory with debs and SHA256SUMS.debs}
resolver=${3:?verified yt-dlp backport archive}
output=$(realpath -m "${4:?new output directory}")
case "$output/" in "$work"/*/) ;; *) exit 2 ;; esac
echo "7687a1f2906e2cd5d638703323d70b24db733d302b8ebb6a5a511d5bbf5d9f56  $baseline" | sha256sum -c -
test "$(dpkg-deb -f "$resolver" Package)" = yt-dlp
test "$(dpkg-deb -f "$resolver" Version)" = '2026.10.26-1~bpo13+1'
echo "b21684bfcdba1b26a5a6183166e07f4d05e26d7c1fd18cd470ba165fe670806c  $resolver" | sha256sum -c -
mkdir "$output"
root=$output/root
player=$root/opt/player
sha256sum -c "$packages/SHA256SUMS.debs" > "$output/package-check.log"
unsquashfs -no-progress -processors 4 -d "$root" "$baseline" > "$output/baseline.log"
mkdir -p "$player"/{dev,run,proc,opt/bridge,etc/ssl/certs}
while read -r digest archive; do
    case "$archive" in "$packages"/debs/yt-dlp_*.deb) continue ;;
        "$packages"/debs/*.deb) ;;
        *) exit 2 ;;
    esac
    dpkg-deb -x "$archive" "$player"
done < "$packages/SHA256SUMS.debs"
dpkg-deb -x "$resolver" "$player"
sha256sum "$resolver" > "$output/resolver.sha256"
ln -s usr/lib "$player/lib"
ln -s usr/bin "$player/bin"
for name in blas lapack; do
    lib=$player/usr/lib/arm-linux-gnueabihf
    test -f "$lib/$name/lib$name.so.3"
    ln -s "$name/lib$name.so.3" "$lib/lib$name.so.3"
done
touch "$player/etc/resolv.conf"
cp "$root/etc/ssl/certs/ca-certificates.crt" "$player/etc/ssl/certs/ca-certificates.crt"
cp "$source_dir/asound.conf" "$player/etc/asound-radio.conf"
cp "$source_dir/../../config/mpv-output.json" "$source_dir/video_player.py" "$player/opt/bridge/"
cp "$source_dir"/{video_player,bridge,cdp}.py "$root/opt/bridge/"
find "$player" -type f -perm /6000 -exec chmod a-s {} +
mksquashfs "$root" "$output/runtime.squashfs" -noappend -all-root -comp xz \
    -b 131072 -no-xattrs -mkfs-time 1792022400 -all-time 1792022400 \
    -processors 4 -no-progress > "$output/squashfs.log"
(cd "$output" && sha256sum runtime.squashfs > SHA256SUMS)
