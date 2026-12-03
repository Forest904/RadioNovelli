#!/usr/bin/env bash
set -euo pipefail
umask 077
src=${1:?Backup directory}
state=${RADIONOVELLI_BUILD_ROOT:?}/server
(cd "$src" && sha256sum --quiet -c SHA256SUMS)
[[ ! -e "$state" ]]
[[ $(psql -XAt --set ON_ERROR_STOP=1 -d "${PGDATABASE:?}" -c "SELECT count(*) FROM pg_catalog.pg_tables WHERE schemaname NOT IN ('pg_catalog','information_schema')") == 0 ]]
mkdir -p "$state"
cp -a "$src/bundles" "$state/"
if [[ -d "$src/agcom" ]]; then cp -a "$src/agcom" "$state/"; fi
if [[ -e "$src/music.sqlite3" ]]; then
    cp --reflink=auto "$src/music.sqlite3" "$state/music.sqlite3"
    cp --reflink=auto "$src/music.sqlite3" "$state/working.sqlite3"
fi
pg_restore --single-transaction --no-owner --no-acl --exit-on-error -d "$PGDATABASE" "$src/database.dump"
