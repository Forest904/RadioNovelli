#!/bin/sh
exec sh "$(dirname -- "$0")/../../../app/packaging/persistent/export-p4-camera.sh" "$@"
