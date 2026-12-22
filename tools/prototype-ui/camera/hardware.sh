#!/bin/sh
exec sh "$(dirname -- "$0")/../../../app/components/camera/hardware.sh" "$@"
