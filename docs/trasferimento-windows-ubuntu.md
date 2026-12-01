# Trasferire RadioNovelli da Windows/WSL a Ubuntu

Usa un clone sul filesystem Linux di Ubuntu, ad esempio in `~/dev/RadioNovelli`.
Per compilare il simulatore servono due cartelle fuori Git del checkout
Windows, `firmware/ui-prototype/deps/` e `firmware/ui-prototype/catalog-web/`.
Per CTest porta anche lo snapshot R01 e i campioni microSD. Per la build ARM
servono TinyALSA patchata e il prefisso Wi-Fi statico da WSL.
Il primo passaggio copre sviluppo app, simulatore, CTest e build ARM offline.

## Prima di riavviare Windows

Il pacchetto preparato il 1 dicembre 2026 si trova in
`C:\Users\lucap\Documents\RadioNovelli-transfer-2026-12-01`. Contiene:

| File | Contenuto |
| --- | --- |
| `RadioNovelli.bundle` | Ramo `main` al commit indicato in `HEAD.txt`, disponibile anche su GitHub |
| `working-tree.patch` | Eventuali modifiche ai file tracciati rispetto a HEAD. Vuoto nello snapshot pubblicato |
| `trasferimento-windows-ubuntu.md` | Copia consultabile dal disco Windows prima del clone |
| `app-inputs.tar.gz` | Dipendenze app e snapshot del catalogo, nei percorsi attesi dal clone |
| `test-inputs.tar.gz` | Snapshot sorgenti per il controllo R01 e campioni per i test microSD |
| `arm-inputs.tar.gz` | Albero TinyALSA validato e prefisso Wi-Fi sotto il workspace Linux |
| `HEAD.txt`, `status.txt`, `origin.txt` | Riferimenti per verificare il ripristino |
| `SHA256SUMS`, `sizes.txt` | Hash e dimensioni in byte |

Se il checkout cambia prima del riavvio, aggiorna il pacchetto in una nuova
cartella. Da PowerShell, nella root della repo:

```powershell
$transfer = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'RadioNovelli-transfer-nuovo'
New-Item -ItemType Directory -Path $transfer -ErrorAction Stop
git bundle create "$transfer/RadioNovelli.bundle" main
git diff --binary --output="$transfer/working-tree.patch" HEAD
git rev-parse HEAD | Set-Content -Encoding ascii "$transfer/HEAD.txt"
git status --short --branch | Set-Content -Encoding ascii "$transfer/status.txt"
git remote get-url origin | Set-Content -Encoding ascii "$transfer/origin.txt"
Copy-Item docs/trasferimento-windows-ubuntu.md $transfer
wsl -d Ubuntu-24.04 -- wslpath -a ($transfer -replace '\\', '/')
```

Il bundle segue il ramo `main` e la patch conserva le modifiche a file già
tracciati. Verifica di essere su `main` e controlla
`git ls-files --others --exclude-standard` per eventuali file nuovi da portare.
Ripeti i comandi di archivio da WSL usando il percorso stampato da `wslpath`.

```bash
# Terminale WSL, nella root del checkout Windows
T=/mnt/c/Users/lucap/Documents/RadioNovelli-transfer-nuovo
W=${RADIONOVELLI_BUILD_ROOT:-"$HOME/radionovelli-6.18"}
test -f firmware/ui-prototype/catalog-web/radio-browser-it.json &&
test -f "$W/tinyalsa/src/libtinyalsa.a" &&
test -f "$W/firmware/ui-prototype/wifi-r7/install/lib/libcrypto.a" &&
tar -czf "$T/app-inputs.tar.gz" firmware/ui-prototype/deps firmware/ui-prototype/catalog-web &&
tar -czf "$T/test-inputs.tar.gz" \
  firmware/ui-prototype/v1-browser-r8-consolidation9-final-2gib-reviewed/sources.tar.gz \
  firmware/ui-prototype/evidence-u18-u20/Radio4G-U18-U20 &&
tar -czf "$T/arm-inputs.tar.gz" -C "$W" tinyalsa firmware/ui-prototype/wifi-r7/install
```

Solo dopo il successo dei tre archivi, genera `SHA256SUMS` e `sizes.txt` in
WSL. Il pacchetto va tenuto in locale.

```bash
cd "$T"
files=(RadioNovelli.bundle working-tree.patch trasferimento-windows-ubuntu.md
       app-inputs.tar.gz test-inputs.tar.gz arm-inputs.tar.gz HEAD.txt status.txt origin.txt)
stat -c '%s %n' "${files[@]}" > sizes.txt
sha256sum "${files[@]}" sizes.txt > SHA256SUMS
sha256sum -c SHA256SUMS
```

Gli originali, i bundle storici e le catture rimangono nel checkout Windows
sotto `firmware/`. Le build e le altre risorse esterne di WSL restano nella
distribuzione Ubuntu-24.04. Per recuperarle in futuro, riavvia Windows e
archivia solo il percorso richiesto dal documento del modulo. I database
CMake e IntelliSense si rigenerano nel nuovo ambiente.

Da Windows scegli **Riavvia**, poi seleziona Ubuntu nel menu di avvio.

## Primo avvio su Ubuntu

1. Verifica la versione con `cat /etc/os-release` (riferimento Ubuntu 24.04).
   Usa `lsblk -f` per identificare il volume Windows e `df -h "$HOME"` per
   verificare lo spazio libero effettivo. Monta il volume Windows in sola
   lettura. Per un volume NTFS accessibile puoi usare
   `sudo mount -o ro /dev/<partizione-Windows> /mnt/windows`, dopo aver
   sostituito il dispositivo e creato la directory con
   `sudo mkdir -p /mnt/windows`. Se il volume è
   bloccato o cifrato, usa un supporto intermedio per il pacchetto.
2. Installa VS Code nativo e l'estensione C/C++. Per la prima build installa
   gli strumenti host e il cross-compilatore ARM:

   ```bash
   sudo apt update
   sudo apt install git build-essential cmake ninja-build pkg-config python3 \
     xz-utils bzip2 file ffmpeg openssl libssl-dev dbus-daemon libx11-dev libxext-dev \
     libxrandr-dev libxcursor-dev libxi-dev libxfixes-dev libxss-dev \
     libgl-dev libasound2-dev gcc-arm-linux-gnueabihf libc6-dev-armhf-cross
   ```

3. Ripristina il progetto. Esegui i blocchi seguenti dalla stessa shell Bash
   e fermati al primo errore. Scegli destinazioni nuove per clone e workspace.

```bash
set -e
T=/mnt/windows/Users/lucap/Documents/RadioNovelli-transfer-2026-12-01
(cd "$T" && sha256sum -c SHA256SUMS)
export RADIONOVELLI_BUILD_ROOT="$HOME/radionovelli-6.18"
test ! -e "$HOME/dev/RadioNovelli"
test ! -e "$RADIONOVELLI_BUILD_ROOT"
mkdir -p "$HOME/dev" "$RADIONOVELLI_BUILD_ROOT"
git -c core.autocrlf=false clone --branch main "$T/RadioNovelli.bundle" "$HOME/dev/RadioNovelli"
cd "$HOME/dev/RadioNovelli"
git remote set-url origin "$(tr -d '\r\n' < "$T/origin.txt")"
test "$(git rev-parse HEAD)" = "$(tr -d '\r\n' < "$T/HEAD.txt")"
if [ -s "$T/working-tree.patch" ]; then
    git apply --check "$T/working-tree.patch"
    git apply "$T/working-tree.patch"
fi
tar -xzf "$T/app-inputs.tar.gz"
tar -xzf "$T/test-inputs.tar.gz"
tar -xzf "$T/arm-inputs.tar.gz" -C "$RADIONOVELLI_BUILD_ROOT"
git check-ignore firmware/ui-prototype/deps firmware/ui-prototype/catalog-web
git status --short --branch
git diff --check
```

Confronta il diff e le modifiche elencate in `status.txt`. Il conteggio
rispetto al remoto dipende dai riferimenti disponibili nel nuovo clone.
Apri il checkout con `code .`. Prima del primo commit, verifica
`git config user.name` e `git config user.email` e configura in Ubuntu
l'accesso a GitHub quando ti serve sincronizzare il ramo.

## Verifiche offline

Esegui dalla root del clone, con la radio scollegata:

```bash
for arch in host arm; do
    bash tools/prototype-ui/build-web-media.sh "$arch"
    bash tools/prototype-ui/build-bluetooth-client.sh "$arch"
done
bash tools/prototype-ui/build.sh
bash tools/prototype-ui/run.sh
# Chiudi la finestra, poi continua con ARM e IntelliSense.
bash tools/prototype-ui/build-linux.sh
file "$RADIONOVELLI_BUILD_ROOT/firmware/ui-prototype/build-u05-arm/radio4g-ui"
python3 tools/prototype-ui/prepare-editor.py --check
```

`build.sh` include CTest. Il risultato atteso è CTest verde, simulatore
visibile e binario ELF ARM. `run.sh` usa SDL con X11 per impostazione
predefinita. Eseguilo da un terminale della sessione grafica. Le task del
simulatore in VS Code hanno già una variante Linux. I profili IntelliSense
portano ancora il nome «WSL» anche quando sono usati da Ubuntu nativo.

Se i controlli passano, usa il clone Ubuntu come checkout di lavoro e
conserva Windows/WSL per il recupero. Se un controllo fallisce, riparti dal
primo errore e dal builder corrispondente. Questo passaggio verifica il
flusso di sviluppo offline. Per kernel, bundle e hardware segui le
procedure dei rispettivi moduli.

- [Comandi canonici dell'app e configurazione editor](../tools/prototype-ui/README.md)
- [Inventario e documentazione di ricerca](research/README.md)
