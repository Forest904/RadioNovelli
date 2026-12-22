#!/usr/bin/env bash
# Offline ARM execution of the same backend/adapter, over a private host bus.
set -euo pipefail
SOURCE=$(cd -- "$(dirname -- "$0")/../.." && pwd)
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}/firmware/ui-prototype
OUT=$SOURCE/../firmware/ui-prototype/evidence-u21
mkdir -p "$OUT"
arm-linux-gnueabihf-gcc -std=c11 -O2 -Wall -Wextra -Werror -UNDEBUG -static -pthread \
    -I"$SOURCE" -I"$WORK/dbus-1.14.10" -I"$WORK/dbus-arm" \
    "$SOURCE/tests/unit/bluetooth_dbus_test.c" "$SOURCE/src/platform/connectivity/linux_bluetooth.c" \
    "$SOURCE/src/platform/connectivity/bluetooth_worker.c" "$WORK/dbus-arm/lib/libdbus-1.a" -o "$OUT/bluetooth-dbus-arm"
arm-linux-gnueabihf-gcc -std=c11 -O2 -Wall -Wextra -Werror -UNDEBUG -static -pthread \
    -I"$SOURCE" "$SOURCE/tests/unit/bluetooth_test.c" "$SOURCE/src/platform/connectivity/bluetooth_worker.c" -o "$OUT/bluetooth-core-arm"
printf '#!/bin/sh\nexec qemu-arm "%s/bluetooth-dbus-arm" "$@"\n' "$OUT" > "$OUT/bluetooth-qemu"
chmod +x "$OUT/bluetooth-qemu"
qemu-arm "$OUT/bluetooth-core-arm"
/usr/bin/python3 "$SOURCE/tests/integration/bluetooth_dbus_test.py" "$OUT/bluetooth-qemu"
qemu-arm "$WORK/build-u05-arm/radio4g-ui" --version
qemu-arm "$WORK/build-u05-arm/radio4g-ui" --bt-run 1 /bin/true
if qemu-arm "$WORK/build-u05-arm/radio4g-ui" --bt-run 1 /bin/sleep 5; then
    echo 'ARM command deadline was not enforced' >&2; exit 1
else
    [ "$?" -eq 124 ]
fi
echo 'ARM bounded service command: PASS'
python3 - "$SOURCE" "$OUT" <<'PY'
import hashlib, importlib.util, sys
from pathlib import Path
source,out=map(Path,sys.argv[1:])
spec=importlib.util.spec_from_file_location('pack',source/'packaging/package-persistent.py')
pack=importlib.util.module_from_spec(spec); spec.loader.exec_module(pack)
image=source.parent/'firmware/ram-test-6.18/artifacts-u28a-development-r4/system/initramfs.cpio.gz'
assert hashlib.sha256(image.read_bytes()).hexdigest()=='7817a7486963187497a97ce3be08aaf1b200069c7073247922fd553001a3ec31'
entries=pack.entries(image)
for name,dest in [('bin/busybox','baseline-busybox'),('lib/ld-musl-armhf.so.1','runtime/lib/ld-musl-armhf.so.1')]:
    path=out/dest; path.parent.mkdir(parents=True,exist_ok=True)
    path.write_bytes(entries[name][1]); path.chmod(0o755)
PY
qemu-arm -0 busybox -L "$OUT/runtime" "$OUT/baseline-busybox" \
    sh -n "$SOURCE/packaging/persistent/bluetooth-services.sh"
