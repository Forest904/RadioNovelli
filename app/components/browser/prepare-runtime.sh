#!/usr/bin/env bash
# Download-only, isolated APT state. Never installs packages on the radio.
set -euo pipefail
SOURCE=$(cd -- "$(dirname -- "$0")" && pwd)
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
OUT=$WORK/firmware/ui-prototype/browser-r8-runtime
mkdir -p "$OUT/apt/lists/partial" "$OUT/debs/partial"
test -f /usr/share/keyrings/debian-archive-keyring.gpg
test -f "$OUT/apt/status" || touch "$OUT/apt/status"
cat > "$OUT/apt/sources.list" <<'EOF'
deb [arch=armhf signed-by=/usr/share/keyrings/debian-archive-keyring.gpg check-valid-until=no] https://snapshot.debian.org/archive/debian/20261017T120000Z/ trixie main
deb [arch=armhf signed-by=/usr/share/keyrings/debian-archive-keyring.gpg check-valid-until=no] https://snapshot.debian.org/archive/debian/20261017T120000Z/ trixie-updates main
deb [arch=armhf signed-by=/usr/share/keyrings/debian-archive-keyring.gpg check-valid-until=no] https://snapshot.debian.org/archive/debian-security/20261017T120000Z/ trixie-security main
EOF
options=(-o APT::Architecture=armhf -o APT::Architectures=armhf
  -o "Dir::Etc::sourcelist=$OUT/apt/sources.list" -o Dir::Etc::sourceparts=-
  -o "Dir::State::lists=$OUT/apt/lists" -o "Dir::State::status=$OUT/apt/status"
  -o "Dir::Cache::archives=$OUT/debs" -o Debug::NoLocking=1
  -o APT::Get::List-Cleanup=0 -o Acquire::Languages=none -o Acquire::Retries=6)
exec > "$OUT/prepare.log" 2>&1
if ! python3 "$SOURCE/runtime-lock.py" --archives "$OUT/debs"; then
    apt-get "${options[@]}" update
    mapfile -t packages < <(python3 "$SOURCE/runtime-lock.py" --specs)
    apt-get "${options[@]}" --download-only --no-install-recommends --yes install "${packages[@]}"
fi
python3 "$SOURCE/runtime-lock.py" --archives "$OUT/debs"
cd "$OUT/debs"
sha256sum ./*.deb > "$OUT/SHA256SUMS.debs"
for package in ./*.deb; do dpkg-deb -f "$package" Package Version Architecture; done > "$OUT/packages.txt"
python3 "$SOURCE/prepare-trust.py" "$OUT"
echo 'Verified locked ARM runtime packages; no target installation.'
