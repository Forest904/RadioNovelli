#!/bin/sh
exec sh "$(dirname -- "$0")/../../../app/components/microphone/check.sh" "$@"
