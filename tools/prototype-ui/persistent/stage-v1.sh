#!/bin/sh
exec sh "$(dirname -- "$0")/../../../app/packaging/persistent/stage-v1.sh" "$@"
