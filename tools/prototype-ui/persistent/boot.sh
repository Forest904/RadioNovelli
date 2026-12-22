#!/bin/sh
exec sh "$(dirname -- "$0")/../../../app/packaging/persistent/boot.sh" "$@"
