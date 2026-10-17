#!/usr/bin/env bash
# Uses versions and hashes fixed by the pinned Chromium source release.
set -euo pipefail
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}/firmware/ui-prototype/browser-r8-work
test -e /lib/ld-linux.so.2 || { echo 'Host prerequisite: libc6-i386' >&2; exit 1; }
test -e /usr/lib32/libgcc_s.so.1 || { echo 'Host prerequisite: lib32gcc-s1' >&2; exit 1; }
cd "$WORK/chromium-155.0.8059.84"
test -f .radio4g-extracted
exec > "$WORK/tools.log" 2>&1
python3 tools/clang/scripts/update.py
python3 tools/rust/update_rust.py
python3 build/linux/sysroot_scripts/install-sysroot.py --arch=arm
python3 build/linux/sysroot_scripts/install-sysroot.py --arch=amd64
python3 build/linux/sysroot_scripts/install-sysroot.py --arch=i386
