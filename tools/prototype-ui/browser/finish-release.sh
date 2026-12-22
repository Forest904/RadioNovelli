#!/bin/sh
exec bash "$(dirname -- "$0")/../../../app/components/browser/finish-release.sh" "$@"
