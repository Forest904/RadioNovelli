#!/bin/sh
# RAM-only catalog and finite UI test. The tuner database is read, never rebuilt.
set -eu
duration=${1:-180}
case "$duration" in ''|*[!0-9]*) exit 2;; esac
[ "$duration" -ge 1 ] && [ "$duration" -le 600 ] || exit 2
[ ! -e /run/dab-catalog.tsv ] || rm /run/dab-catalog.tsv
dab-test.sh --catalog
[ -s /run/dab-catalog.tsv ] || { echo 'DAB catalog missing' >&2; exit 1; }
echo "DAB_UI_CATALOG count=$(wc -l < /run/dab-catalog.tsv)"
radio4g-ui-run "$duration" --fm-real
