#!/usr/bin/env bash
# Build the development DVD runtime entirely from pinned local inputs.
set -euo pipefail
inputs=$(realpath "${1:?CSS inputs directory}")
baseline=$(realpath "${2:?verified video runtime}")
out=$(realpath -m "${3:?new output directory}")
case "$out/" in "$(realpath "${RADIONOVELLI_BUILD_ROOT:?}")"/*/) ;; *) exit 2;; esac
mkdir "$out"
src=libdvdcss-1.6.0.tar.xz
echo "7ea556c846b7bfc32d47b41cae56d1863a6b6d5f706bb162778d6f298490977c  $inputs/$src" | sha256sum -c -
echo "fdfc5576e3907255afba5b527909f56af0a7e49aae1445cea001f24849ea92fa  $baseline" | sha256sum -c -
gpgv --status-fd 1 --keyring "$inputs/release-key.gpg" "$inputs/$src.asc" "$inputs/$src" > "$out/signature.log"
grep -q '^\[GNUPG:\] VALIDSIG 65F7C6B4206BD057A7EB73787180713BE58D1ADC ' "$out/signature.log"
tar -xf "$inputs/$src" -C "$out"
cd "$out/libdvdcss-1.6.0"
export SOURCE_DATE_EPOCH=1792022400 LC_ALL=C
cat > "$out/arm.ini" <<'CROSS'
[binaries]
c = 'arm-linux-gnueabihf-gcc'
ar = 'arm-linux-gnueabihf-ar'
strip = 'arm-linux-gnueabihf-strip'
[host_machine]
system = 'linux'
cpu_family = 'arm'
cpu = 'armv7'
endian = 'little'
CROSS
meson setup "$out/build" --cross-file "$out/arm.ini" --buildtype release --default-library shared --prefix=/usr --libdir=lib > "$out/configure.log"
meson compile -C "$out/build" > "$out/build.log"
meson install -C "$out/build" --destdir "$out/install" >> "$out/build.log"
arm-linux-gnueabihf-strip --strip-unneeded "$out"/install/usr/lib/libdvdcss.so.2.*
readelf -A "$out/install/usr/lib/libdvdcss.so.2" | grep -q 'Tag_ABI_VFP_args: VFP registers'
unsquashfs -processors 4 -no-progress -d "$out/root" "$baseline" > "$out/unsquash.log"
player="$out/root/opt/player"
cp -a "$out"/install/usr/lib/libdvdcss.so.2* "$player/usr/lib/arm-linux-gnueabihf/"
mkdir -p "$player/usr/share/doc/libdvdcss"
cp COPYING "$player/usr/share/doc/libdvdcss/copyright"
unset SOURCE_DATE_EPOCH
mksquashfs "$out/root" "$out/runtime.squashfs" -noappend -all-time 1792022400 -mkfs-time 1792022400 -processors 4 -all-root -no-xattrs -comp xz -b 131072 -no-progress > "$out/squashfs.log"
(cd "$out" && sha256sum runtime.squashfs > SHA256SUMS)
