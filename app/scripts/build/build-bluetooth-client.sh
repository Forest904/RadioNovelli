#!/usr/bin/env bash
set -euo pipefail
SOURCE=$(cd -- "$(dirname -- "$0")/../.." && pwd)
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}/firmware/ui-prototype
ARCH=${1:?host or arm}
case $ARCH in host|arm) ;; *) exit 2;; esac
ARCHIVE=$SOURCE/../firmware/ui-prototype/deps/dbus-1.14.10.tar.xz
echo "ba1f21d2bd9d339da2d4aa8780c09df32fea87998b73da24f49ab9df1e36a50f  $ARCHIVE" | sha256sum -c -
tar -xf "$ARCHIVE" -C "$WORK"
python3 - "$WORK/dbus-1.14.10" <<'PY'
from pathlib import Path
import sys
p=Path(sys.argv[1])
f=p/'dbus/CMakeLists.txt'
s=f.read_text(); assert 'add_library(dbus-1 SHARED' in s
f.write_text(s.replace('add_library(dbus-1 SHARED','add_library(dbus-1 STATIC'))
f=p/'CMakeLists.txt'; s=f.read_text()
# Only build the client library: Expat is a daemon dependency.
s=s.replace('if(NOT EXPAT_FOUND)\n    message(FATAL_ERROR "expat not found!")\nendif()', '')
for directory in ('bus','tools','doc'):
    s=s.replace(f'add_subdirectory( {directory} )','')
f.write_text(s)
PY
args=()
if [ "$ARCH" = arm ]; then args+=(-DCMAKE_TOOLCHAIN_FILE="$SOURCE/cmake/arm-linux.cmake"); fi
cmake -S "$WORK/dbus-1.14.10" -B "$WORK/dbus-$ARCH" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DDBUS_BUILD_TESTS=OFF -DDBUS_BUILD_DAEMON=OFF \
  -DDBUS_BUILD_TOOLS=OFF -DDBUS_ENABLE_XML_DOCS=OFF -DDBUS_ENABLE_DOXYGEN_DOCS=OFF \
  -DDBUS_WITH_GLIB=OFF -DENABLE_SYSTEMD=OFF -DDBUS_BUILD_X11=OFF \
  -DDBUS_SESSION_SOCKET_DIR=/tmp \
  -DDBUS_ENABLE_VERBOSE_MODE=OFF -DBUILD_SHARED_LIBS=OFF "${args[@]}"
cmake --build "$WORK/dbus-$ARCH" --target dbus-1 --parallel 8
