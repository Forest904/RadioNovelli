#!/bin/sh
exec bash "$(dirname -- "$0")/../../../app/verification/boundaries/verify.sh" "$@"
