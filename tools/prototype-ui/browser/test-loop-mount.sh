#!/bin/sh
exec bash "$(dirname -- "$0")/../../../app/components/browser/test-loop-mount.sh" "$@"
