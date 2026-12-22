#!/bin/sh
exec bash "$(dirname -- "$0")/../../../app/components/browser/build-video-runtime.sh" "$@"
