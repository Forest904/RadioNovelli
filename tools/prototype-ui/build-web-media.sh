#!/bin/sh
exec bash "$(dirname -- "$0")/../../app/scripts/build-web-media.sh" "$@"
