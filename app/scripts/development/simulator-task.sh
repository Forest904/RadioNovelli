#!/usr/bin/env bash
set -euo pipefail
REPO=$1
ACTION=$2
case "$ACTION" in Run|Test) ;; *) echo 'Expected Run or Test' >&2; exit 2;; esac
cd "$REPO"
# Keep extraction on the Linux filesystem and isolate different checkouts.
KEY=$(printf '%s' "$REPO" | sha256sum | cut -c1-12)
WORK=${RADIONOVELLI_BUILD_ROOT:-$HOME/radionovelli-6.18}
export RADIO_UI_BUILD_DIR="$WORK/firmware/ui-prototype/build-vscode-$KEY"
mkdir -p "$RADIO_UI_BUILD_DIR"
exec 9>"$RADIO_UI_BUILD_DIR/task.lock"
flock -n 9 || { echo 'Una Task del simulatore e gia attiva per questo workspace.' >&2; exit 1; }
if [[ "$ACTION" == Run && -z "${DISPLAY:-}" ]]; then
    echo 'Display WSLg non disponibile. Verificare WSL prima di avviare la GUI.' >&2
    exit 1
fi
echo "Radio4G simulatore: $RADIO_UI_BUILD_DIR"
bash app/scripts/build/build.sh -DRADIO_UI_LINUX=OFF
if [[ "$ACTION" == Run ]]; then
    echo 'Mouse: touch; frecce sinistra/destra: navigazione; su/giu: volume; M: mute; spazio: power.'
    echo 'Chiudere la finestra per terminare il simulatore.'
    bash app/scripts/development/run.sh
fi
