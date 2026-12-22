#!/bin/sh
exec bash "$(dirname -- "$0")/../../../app/components/microphone/build-bundle.sh" "$@"
