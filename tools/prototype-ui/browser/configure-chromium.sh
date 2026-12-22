#!/bin/sh
exec bash "$(dirname -- "$0")/../../../app/components/browser/configure-chromium.sh" "$@"
