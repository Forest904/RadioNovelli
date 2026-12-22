#!/bin/sh
exec bash "$(dirname -- "$0")/../../../app/components/microphone/build-codec-kernel.sh" "$@"
