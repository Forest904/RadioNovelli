#!/bin/sh
exec bash "$(dirname -- "$0")/../../../app/components/camera/build-bundle.sh" "$@"
