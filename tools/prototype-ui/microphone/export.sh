#!/bin/sh
# Read-only export over the one already-captured serial session.
set -eu
name=${1:?record basename from radio4g-microphone list}
case "$name" in m*-s[0-3]-g[01]-f[01].wav) ;; *) exit 2;; esac
case "$name" in *[!a-z0-9.-]*) exit 2;; esac
root=/tmp/radio4g-microphone
file=$root/$name
[ -f "$file" ] && [ ! -L "$file" ]
[ -f "$file.sha256" ] && [ ! -L "$file.sha256" ]
expected=$(cat "$file.sha256")
[ "${#expected}" -eq 64 ]
case "$expected" in *[!0-9a-f]*) exit 2;; esac
printf '%s  %s\n' "$expected" "$file" | sha256sum -c -
radio4g-microphone inspect "$file"
[ ! -r "$file.txt" ] || cat "$file.txt"
bytes=$(wc -c < "$file" | tr -d ' ')
printf '\nMIC_EXPORT_BEGIN %s %s %s\n' "$name" "$expected" "$bytes"
gzip -c "$file" | base64
printf '\nMIC_EXPORT_END %s\n' "$name"
