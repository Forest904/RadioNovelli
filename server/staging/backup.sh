#!/usr/bin/env bash
set -euo pipefail
umask 077
dest=${1:?New backup directory}
state=${RADIONOVELLI_BUILD_ROOT:?}/server
mkdir "$dest"
pg_dump -Fc -f "$dest/database.dump" "${PGDATABASE:?}"
mkdir -p "$dest/bundles" "$dest/agcom/originals"
if [[ -d "$state/agcom/originals" ]]; then
    find "$state/agcom/originals" -maxdepth 1 -type f -name '*.xls' -exec cp -a -t "$dest/agcom/originals" -- '{}' +
fi
if [[ -d "$state/bundles" ]]; then cp -a "$state/bundles/." "$dest/bundles/"; fi
# Opening the immutable published inode pins that generation during the copy.
if [[ -e "$state/music.sqlite3" ]]; then
    cp --reflink=auto "$state/music.sqlite3" "$dest/music.sqlite3"
fi
(cd "$dest" && find database.dump bundles agcom -type f -exec sha256sum '{}' + > checksums.tmp
 if [[ -e music.sqlite3 ]]; then sha256sum music.sqlite3 >> checksums.tmp; fi
 mv checksums.tmp SHA256SUMS)
