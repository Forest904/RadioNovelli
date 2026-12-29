#!/usr/bin/env bash
# Host-only source preparation. Chromium is not installed or executed here.
set -euo pipefail
SOURCE=$(cd -- "$(dirname -- "$0")" && pwd)
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}/firmware/ui-prototype/browser-r8-work
VERSION=155.0.8059.84
HASH=e2073b7171d9b8b05f4d024ad84f8ae65c568e7514b3cb7a5e80fb824d761104
mkdir -p "$WORK/downloads"
archive=$WORK/downloads/chromium-$VERSION.tar.xz
if ! echo "$HASH  $archive" | sha256sum -c - >/dev/null 2>&1; then
    curl --fail --location --retry 3 --continue-at - -o "$archive" \
        "https://commondatastorage.googleapis.com/chromium-browser-official/chromium-$VERSION.tar.xz"
fi
echo "$HASH  $archive" | sha256sum -c -
if [ ! -f "$WORK/chromium-$VERSION/.radio4g-extracted" ]; then
    test ! -e "$WORK/chromium-$VERSION" || { echo 'Incomplete extraction: inspect before retry' >&2; exit 1; }
    tar -xJf "$archive" -C "$WORK"
    touch "$WORK/chromium-$VERSION/.radio4g-extracted"
fi
fix="$SOURCE/chromium-service-worker-recovery.patch"
tree="$WORK/chromium-$VERSION"
# Never let patch prompt or guess the direction on a repeat build.
if ! patch --force --dry-run --silent --reverse -d "$tree" -p1 < "$fix" >/dev/null; then
    if ! patch --force --dry-run --silent -d "$tree" -p1 < "$fix"; then
        echo 'Chromium recovery patch conflicts with the source tree' >&2
        exit 1
    fi
    patch --force --silent -d "$tree" -p1 < "$fix"
fi
printf '%s\n' "$tree"
