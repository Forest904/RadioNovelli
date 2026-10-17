#!/usr/bin/env bash
# Host-only privileged mount/PID-namespace test. Run under unshare --mount;
# no host block device, target connection or radio installation is involved.
set -euo pipefail
SOURCE=$(cd -- "$(dirname -- "$0")" && pwd)
WORK=${RADIONOVELLI_BUILD_ROOT:?Explicit host build root required}
case "${RADIO_BROWSER_HOST_VARIANT:-chrome}" in
  chrome)
    ROOT=$WORK/firmware/ui-prototype/browser-r8-isolation-host
    CHROME=$WORK/firmware/ui-prototype/browser-r8-work/host-browser/chrome-linux64
    BINARY=chrome
    ;;
  headless)
    ROOT=$WORK/firmware/ui-prototype/browser-r8-isolation-headless-host
    CHROME=$WORK/firmware/ui-prototype/browser-r8-work/host-browser/chrome-headless-shell-linux64
    BINARY=chrome-headless-shell
    ;;
  *) exit 2;;
esac
test "$(id -u)" = 0
if [ "${1:-}" != inside ]; then
    if [ ! -e "$ROOT" ]; then
    mkdir -p "$ROOT/opt/chromium" "$ROOT/opt/bridge" "$ROOT/etc" "$ROOT/proc" "$ROOT/run" "$ROOT/dev/shm" "$ROOT/usr"
    cp -a "$CHROME/." "$ROOT/opt/chromium/"
    if [ "$BINARY" != chrome ]; then cp "$CHROME/$BINARY" "$ROOT/opt/chromium/chrome"; fi
    chown root:root "$ROOT/opt/chromium/chrome"
    cp "$SOURCE/bridge.py" "$SOURCE/cdp.py" "$SOURCE/url.py" "$ROOT/opt/bridge/"
    cp -a /etc/fonts "$ROOT/etc/"
    ln -s usr/lib "$ROOT/lib"
    ln -s usr/lib64 "$ROOT/lib64"
    ln -s /run/tmp "$ROOT/tmp"
    touch "$ROOT/etc/resolv.conf" "$ROOT/dev/null" "$ROOT/dev/zero" "$ROOT/dev/random" "$ROOT/dev/urandom"
    printf 'browser:x:490:490:Browser:/run/browser:/usr/sbin/nologin\n' > "$ROOT/etc/passwd"
    printf 'browser:x:490:\n' > "$ROOT/etc/group"
    printf 'hosts: files dns\n' > "$ROOT/etc/nsswitch.conf"
    printf '127.0.0.1 localhost\n' > "$ROOT/etc/hosts"
    fi
    cmp "$CHROME/$BINARY" "$ROOT/opt/chromium/chrome"
    if [ ! -d "$ROOT/etc/fonts" ]; then cp -a /etc/fonts "$ROOT/etc/"; fi
    cp "$SOURCE/bridge.py" "$SOURCE/cdp.py" "$SOURCE/url.py" "$ROOT/opt/bridge/"
    gcc -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror -DBROWSER_TESTING "-DROOT=\"$ROOT\"" "$SOURCE/launcher.c" -o "$ROOT/../radio4g-browser-launch-host"
    exec unshare --mount -- "$0" inside
fi
mount --make-rprivate /
mount --bind "$ROOT" "$ROOT"
mount -o remount,bind,ro "$ROOT"
mount --bind /usr "$ROOT/usr"
mount -o remount,bind,ro "$ROOT/usr"
python3 "$SOURCE/test_bridge.py" --executable unused --launcher "$ROOT/../radio4g-browser-launch-host" --url http://127.0.0.1:8769/fixture.html 2> "$ROOT/../browser-r8-isolation.stderr"
RADIO_BROWSER_TEST_EMPTY_RESOLVER=1 python3 "$SOURCE/test_bridge.py" --executable unused --launcher "$ROOT/../radio4g-browser-launch-host"
python3 "$SOURCE/test_cleanup.py" --launcher "$ROOT/../radio4g-browser-launch-host"
