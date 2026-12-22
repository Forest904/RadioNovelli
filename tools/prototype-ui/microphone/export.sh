#!/bin/sh
exec sh "$(dirname -- "$0")/../../../app/components/microphone/export.sh" "$@"
