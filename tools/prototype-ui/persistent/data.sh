#!/bin/sh
# U27 BlueZ store. Save runs only inside the app's locked p10 rw transaction.
set -eu
umask 077
root=/persist/radio4g-data/v1
valid_address() {
    case "$1" in
        [0-9A-F][0-9A-F]:[0-9A-F][0-9A-F]:[0-9A-F][0-9A-F]:[0-9A-F][0-9A-F]:[0-9A-F][0-9A-F]:[0-9A-F][0-9A-F]) return 0;;
        *) return 1;;
    esac
}
valid_slot() {
    [ -f "$root/$1/bond.tar" ] && [ -f "$root/$1/bond.sha256" ] || return 1
    (cd "$root/$1" && sha256sum -c bond.sha256 >/dev/null) || return 1
    [ "$(du -k "$root/$1/bond.tar" | awk '{print $1}')" -le 1024 ] || return 1
    return 0
}
active_slot() {
    [ -L "$root/bt-current" ] || return 1
    target=$(readlink "$root/bt-current")
    case "$target" in bt-a|bt-b) valid_slot "$target" && { echo "$target"; return 0; };; esac
    return 1
}
best_slot() {
    chosen=$(active_slot || true)
    if [ -z "$chosen" ]; then
        for fallback in bt-a bt-b; do
            if valid_slot "$fallback"; then chosen=$fallback; break; fi
        done
    fi
    printf '%s\n' "$chosen"
}
case "${1:-}" in
restore)
    [ -d /var/lib/bluetooth ] || mkdir -p /var/lib/bluetooth
    [ -z "$(find /var/lib/bluetooth -mindepth 1 | head -1)" ] || { echo 'U27_BONDS RAM store retained'; exit 0; }
    slot=$(best_slot)
    [ -n "$slot" ] || { echo 'U27_BONDS default=empty'; exit 0; }
    tar -tf "$root/$slot/bond.tar" > /run/radio4g-bond-list
    while IFS= read -r path; do
        case "$path" in /*|../*|*/../*|*/..) exit 1;; esac
    done < /run/radio4g-bond-list
    rm -f /run/radio4g-bond-list
    tar -xf "$root/$slot/bond.tar" -C /var/lib/bluetooth
    chmod -R go-rwx /var/lib/bluetooth
    echo "U27_BONDS restored=$slot"
    ;;
preferred)
    slot=$(best_slot)
    [ -n "$slot" ] && [ -r "$root/$slot/preferred" ] || exit 0
    address=$(cat "$root/$slot/preferred")
    if valid_address "$address"; then printf '%s\n' "$address"; fi
    ;;
save)
    address=${2:-}
    [ -z "$address" ] || valid_address "$address"
    mode=${3:-select}
    case "$mode" in select|remove) ;; *) exit 2;; esac
    [ -d /var/lib/bluetooth ] && [ -z "$(find /var/lib/bluetooth -type l -print -quit)" ]
    [ "$(du -sk /var/lib/bluetooth | awk '{print $1}')" -le 1024 ]
    mkdir -p "$root"
    chmod 700 "$root"
    active=$(best_slot)
    if [ "$mode" = remove ]; then
        old=
        [ -z "$active" ] || old=$(cat "$root/$active/preferred")
        [ -z "$old" ] || valid_address "$old"
        if [ "$old" = "$address" ]; then address=; else address=$old; fi
    fi
    if [ "$active" = bt-a ]; then target=bt-b; else target=bt-a; fi
    case "$target" in
        bt-a) rm -rf -- "$root/bt-a";;
        bt-b) rm -rf -- "$root/bt-b";;
    esac
    mkdir "$root/$target"
    tar -cf "$root/$target/bond.tar" -C /var/lib/bluetooth .
    (cd "$root/$target" && sha256sum bond.tar > bond.sha256)
    printf '%s\n' "$address" > "$root/$target/preferred"
    chmod 600 "$root/$target"/*
    sync
    valid_slot "$target"
    rm -f "$root/bt-current.new"
    ln -s "$target" "$root/bt-current.new"
    mv -Tf "$root/bt-current.new" "$root/bt-current"
    sync
    echo "U27_BONDS committed=$target"
    ;;
*) echo 'Usage: radio4g-data restore|preferred|save [MAC] [select|remove]' >&2; exit 2;;
esac
