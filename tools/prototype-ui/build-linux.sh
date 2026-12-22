#!/bin/sh
exec bash "$(dirname -- "$0")/../../app/scripts/build/build-linux.sh" "$@"
