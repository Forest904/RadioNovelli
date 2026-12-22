#!/bin/sh
exec bash "$(dirname -- "$0")/../../../app/components/wifi/build.sh" "$@"
