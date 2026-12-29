# Applicazione Radio4G

[Requisiti](../docs/product.md) · [Test per tipo di modifica](../docs/testing.md) ·
[Registro delle release](../docs/updates/releases.md) · [Banco Wayland](../docs/system/runtime.md)

## Equalizzatore

Il pilota da `equalizer-1` applica un preset a tutte le uscite. Gli slider
modificano il solo profilo selezionato. Confronta alterna la curva attiva e
Naturale durante Play senza scritture. Ripristina azzera tutte le curve.
I miei preset permette il richiamo e la rimozione confermata dei dati v1.

I test host `eq_switch` ed `eq_response` non richiedono FFmpeg. Il secondo
genera CSV e grafici SVG in `eq-report/`, `eq-report-web/` ed
`eq-report-disc/` nella build. Le tre varianti rappresentano ingresso
senza attenuazione nota, Web e CD/microSD audio. Per confrontare una
misura precedente sulla stessa griglia eseguire dalla root
`python3 app/verification/eq-report.py "$BUILD/eq_response" "$BUILD/comparison" --baseline "$OLD/response.csv"`.
Aggiungere `--input web` o `--input disc` per simulare il livello a monte.
Solo per riprodurre la verifica storica usare `--app-version equalizer-1`. Vedi [misure e limiti](../docs/research/linux-6.18/audio.md#equalizzatore-del-pilota).

## Regressione essenziale

Da root con `RADIONOVELLI_BUILD_ROOT` esterna esistente eseguire
`bash app/scripts/development/test-host-contracts.sh`. Il workflow
`app-host.yml` usa Ubuntu 24.04 per push e PR che toccano app o workflow.
Copre ciclo di vita, risorse, player, persistenza, Bluetooth e selezione OTA
senza firmware privato. Sul banco offline eseguire anche l'intera suite
host e la verifica completa offline con ARM/QEMU e prove di robustezza prima della promozione.
Per i requisiti del gestore di stabilization-1 vedere [sistema e app](../docs/research/linux-6.18/application.md).

Per iniziare leggere i [confini del sorgente](#confini-del-sorgente) e i
[comandi principali](#comandi-principali). Per scegliere i test usare la
[matrice di qualifica](../docs/qualification.md).
Le ricette per bundle specifici mantengono le dipendenze della rispettiva
versione. Prima di preparare un aggiornamento verificare il
[registro di sistema](../docs/research/linux-6.18/application.md#orientamento-e-identita-corrente).

## Video e banco Wayland

Il [modello delle sessioni](ARCHITECTURE.md#sessioni-video) separa il
controllo della superficie dalla cattura e dai protocolli dei player.
La build ARM standard riconosce l'immagine di banco indicata nel
[registro di sistema](../docs/research/linux-6.18/application.md).
Il percorso atteso è `/run/radio4g-youtube.squashfs`. Serve un file
regolare di root, con un solo link, senza scrittura per gruppo e altri.
L'app verifica dimensione e SHA-256 all'avvio e il launcher ricontrolla
il descrittore prima del mount privato. Per abbinare una diversa immagine
fidata configurare CMake con `-DRADIO_WAYLAND_IMAGE=/percorso/assoluto`
e registrare entrambi i nuovi hash. Il kit ARM è in
`components/browser/build-youtube-wayland-kit.sh`.

Per RT-01 compilare in una directory ARM esterna dedicata con
`-DRADIO_CONNECTED_RAM_BENCH=ON` e una versione di banco distinta.
L'opzione è disattivata di default. In rescue verificare prima unità,
geometria e contatori, proteggere eMMC a livello di blocco e usare p10
in sola lettura senza replay del journal per il runtime e il profilo di
rete. Lanciare da RAM `radio4g-ui /dev/fb0 /dev/input/eventN 600 --fm-real`
con il nodo touch rilevato sul dispositivo. Il banco richiede
`/sys/block/mmcblk2/ro` a 1 e abilita connessione automatica e servizi
connessi con le preferenze della sessione a tempo. La rete può risultare
connessa con `WIFI_PERSIST committed=0` perché la protezione blocca il
salvataggio del profilo. Controllare i contatori eMMC e il rilascio
confermato da TERM e wait prima di ogni nuovo avvio. Usare lo stesso ELF
per entrambi i percorsi.

Se l'immagine manca o viene rifiutata all'avvio, YouTube conserva JPEG.
Con Wayland il browser parte alla ricerca e presenta direttamente su
Weston. I controlli LVGL usano una superficie condivisa. Non si tenta
un cambio a caldo dopo un guasto KMS. Il runtime mpv ordinario resta
necessario. La prova host richiede Weston attivo su un socket privato,
Chromium completo con Ozone Wayland e il simulatore compilato.

    python3 app/components/browser/test_youtube_feed.py --direct-wayland --simulator "$SIM" --executable "$CHROME"

Il simulatore diretto richiede due ricerche dello stesso video con
Indietro, nuovo Play, Stop sul pannello simulato e ripresa volontaria FM.
La pagina fittizia segnala il blocco autoplay per verificare il tocco.
Per provare anche la decodifica senza tocco, usare un socket Weston
privato e una clip sintetica VP8/Opus. La prova richiede fotogrammi
854×480 con tempi crescenti, fine video, una sola finestra e nessuno
screencast. Non verifica l'uscita audio fisica né la shell DRM.

    ffmpeg -v error -f lavfi -i testsrc2=size=854x480:rate=24 -f lavfi -i sine=frequency=440 -t 3 -c:v libvpx -deadline realtime -c:a libopus "$BUILD/rt01.webm"
    python3 app/components/browser/test_youtube_feed.py --direct-wayland --executable "$CHROME" --autoplay-webm "$BUILD/rt01.webm"

In CTest eseguire anche `youtube-page-contract`, `linux-port-contract`
e `application-runtime-contract` per navigazione lenta, eventi obsoleti,
superficie RGB565 e timeout del display. Con `fakeroot` disponibile
alla configurazione, `wayland-image-contract` verifica il descrittore
dell'immagine e il rifiuto di FIFO, link, proprietà o permessi errati,
dimensione e hash difformi in una directory temporanea.

Con Weston 13, backend headless Pixman, libweston-13-dev, protocolli
e strumenti Wayland, eseguire anche `youtube-shell-contract` oppure
`python3 app/components/browser/test_youtube_shell.py`. Per un Weston
privato passare il percorso dell'eseguibile in `WESTON` allo script.
La prova usa la shell e i controlli della radio su un socket privato,
simula l'UID dei controlli e verifica il callback del primo frame nativo.
Il test non richiede root o accesso a DRM.

## Player locale microSD e DVD-Video

Il player usa il runtime ARM opt/player del componente youtube-video-runtime-fluid-01.
Il sistema deve aver montato il relativo squashfs verificato in /opt/radio4g-browser.
La sessione locale usa mpv in un namespace di rete isolato. Il worker
dell'app conserva il controllo delle uscite PCM. Il tocco mostra pausa/ripresa,
seek di dieci secondi, posizione, Stop e Indietro. Toccando la barra si salta
al punto desiderato del film, anche in pausa.

Per verificare i decoder dal repository in WSL eseguire

    python3 app/tests/integration/local_video_runtime.py "$RADIONOVELLI_BUILD_ROOT/firmware/ui-prototype/youtube-video-runtime-fluid-01/root/opt/player"

Il test genera clip sintetiche e usa il vero mpv ARM tramite QEMU, con SDL
fullscreen software per i controlli. Con --author-root seguito dalla directory
contenente usr/bin/dvdauthor e usr/bin/genisoimage crea anche un DVD-Video
PAL a due titoli e verifica la durata del film riprodotto. La fluidità sul pannello e la lettura dal Pioneer richiedono la radio.

## Servizi connessi

Il worker legge `/persist/radio4g-data/connected.json`, file regolare
del proprietario del processo, permessi 0600. Predisporre in provisioning
`environment` (`staging` o `production`), `origin` HTTPS senza percorso,
`token` revocabile, `release_key` Ed25519 (32 byte, esadecimale minuscolo),
`cohort` casuale 0–99 persistente e `diagnostics` booleano. Per staging
è disponibile `ca_file` assoluto. Conservare il file fuori da Git.
Il profilo di test consente HTTP solo sull'indirizzo di loopback.
Aggiornare il cache delle dipendenze offline con `prepare-web-deps.py`
prima di compilare su un host nuovo.

Durante il sync riuscito l'app invia modello, versione in esecuzione e
coorte a `/api/v1/device/status`, usando il Bearer del dispositivo.
Dopo il salvataggio del download verificato, comunica anche la versione
scaricata. Se la conferma fallisce, riprova mentre l'app resta in
esecuzione. Dopo l'installazione o un rollback, il nuovo processo
comunica la propria versione al sync. La trasmissione e' indipendente dai
contatori diagnostici e un errore di trasmissione lascia invariato
l'esito locale del download o del sync.

Il candidato iniziale usa l'archivio app-only del packager. Per provare
il passaggio successivo pubblicare in staging **l'ELF ARM** con versione
successiva, `model=Radio4G` e `from_versions=["connected-1"]`; firmare
i byte del manifesto fuori dalla radio. Fino a `connected-10`, usare Impostazioni → Diagnostica.
Da `connected-11`, usare Impostazioni → Aggiornamenti. La pagina mostra
la versione in esecuzione, quella nello slot precedente e l’offerta
firmata, se disponibile. Verifica aggiornamenti avvia un sync manuale
oltre ai controlli automatici. Prima scegliere Scarica e, dopo la
verifica del file, Installa. Il manager installato riceve
in RAM l'ELF e il suo hash. La prova di ripristino usa `radio4g-app
rollback` seguito da `radio4g-app start` con controllo finale dell'ELF
in esecuzione, link current/previous, mount RO, audio e dati.

Per il collaudo dopo autorizzazione, verificare slot LTE e hash EQ2,
recupero e spazio; avviare offline, riprodurre una stazione e ripristinare
la rete Wi-Fi. Confrontare la continuità dello stream e il catalogo dopo
Stop. Pubblicare un logo e due alias omonimi con PI distinti. Verificare
separatamente nome tuner, match e miniatura. Per CD, microSD e Web provare
un riferimento conosciuto e uno assente, poi interrompere la cattura con
Stop o cambio pagina. Dal Browser provare modulo, query, player ufficiale,
tocco, Indietro, Stop e successivo ascolto FM. Conservare nel verbale
solo esiti, tempi, hash tecnici e stato del cleanup.

Preparazione offline L01-L04: [orchestratore e contratti](../tools/ram-test-6.18/system-contract/README.md).
Include backlight con readback, fault RTC, telemetria esplicita, policy
batteria disabilitata senza calibrazione, helper LTE e manifesti separati.
Nessuna installazione o qualifica hardware implicita.


Questa directory contiene l'app C/LVGL di prodotto e il simulatore PC.
La [guida di migrazione](ARCHITECTURE.md) descrive i percorsi e i contratti interni.
Backend locale e frontend hanno responsabilita distinte senza obbligo di
processi separati o API di rete. R01–R07 sono chiusi offline. Per il pilota
verificare la copertura di ogni funzione sulla versione in esame.
Sistema Linux e server remoto sono livelli distinti: vedere la
[roadmap di prodotto](../docs/roadmap.md).
Il server pilota Django è in `server/`. L'app conserva le
funzioni locali senza account/server; gli aggiornamenti remoti ordinari
riguarderanno solo l'app, sul sistema qualificato e congelato.
Lo stato funzionale e i limiti sono nel [documento UI](../docs/research/linux-6.18/application.md).

| Directory | Responsabilita |
| --- | --- |
| `src/ui/` | Schermate, componenti, tema e touch |
| `src/core/` | Modello applicativo, player e input |
| `src/application/` | Contratto R03, coordinamento, lifecycle e porta opaca della sessione Browser |
| `src/services/` | Protocolli, cataloghi, decoder e backend simulati |
| `src/platform/` | Integrazione Linux/SDL, runner pthread, Browser e rete, audio e persistenza |
| `components/camera/`, `components/microphone/` | Acquisizione, archivi, servizi e bundle dedicati |
| `components/browser/` | Chromium ARM, kernel sandbox, pipe privata e vista LVGL; r8 originale fallita live, candidata corretta e limiti nel documento UI; stato installato e recupero nel documento UI |
| `packaging/persistent/` | Boot, aggiornamento, dati, installazione e recupero |
| `tests/` | Verifiche applicative e contratti hardware simulati |
| `cmake/`, `resources/font-tools/` | Configurazione build e strumenti font |

## Comandi principali

Passaggi di proprieta tuner, solo offline:

```sh
export RADIONOVELLI_BUILD_ROOT="$HOME/radionovelli-6.18"
python3 tools/ram-test-6.18/dab/audit-tuner-handoff.py \
  "$RADIONOVELLI_BUILD_ROOT/tuner-handoff-NUOVO"
```

Quattro scenari su host/sanitizer/ARM-QEMU: scanner con contatore pendente
verso FM, RDS pendente verso scansione DAB, Cancel/nuova ricerca, cleanup
fallito che blocca Play. Nessuna UART o GPIO della radio. Tracce player e
scanner hanno session/PID; il log applicativo collega request, generation e
token e spiega i dinieghi dell'arbitro. Otto slot player e otto scanner
separati in /run conservano i passaggi precedenti, oltre all'ultimo scanner
nel percorso storico. [Formato e limiti](../docs/research/linux-6.18/dab.md#passaggi-di-proprieta-fmdab-successore-offline-del-5-novembre).

Osservabilita DAB integrata nel worker (successore offline del 5 novembre):
ogni ricerca/rilettura conserva in RAM startup, GPIO/readback, TX/RX reali,
risposte accettate/ignorate, stati e totali. Dopo il cleanup esporta
`/run/radio4g-dab-trace.log`, sostituito dalla sessione successiva;
`DAB_TRACE_RESULT` nel log app riporta esito e record persi. I marker
`DAB_LEASE_*` distinguono il lease applicativo dalla chiusura UART.
Durante Searching viene interrogato anche `01/14`: `DAB_RF_COUNTER`
conserva valore/massimo/campioni, senza usarli come totale finale.
NAK significa indisponibile; timeout resta errore, non zero completo.
[Formato e limiti](../docs/research/linux-6.18/dab.md#osservabilita-del-worker-corrente-5-novembre-2026-solo-offline).
Il recorder non richiede la vecchia strumentazione link `--wrap` e non
introduce un secondo lettore UART. La query aggiuntiva cambia traffico e
seriali; non e una riproduzione r9 ne una qualifica RF.

Fault DAB e riesame dei guard Reset, solo offline in WSL Ubuntu 24.04:

```sh
export RADIONOVELLI_BUILD_ROOT="$HOME/radionovelli-6.18"
python3 tools/ram-test-6.18/dab/audit-worker-faults.py \
  "$RADIONOVELLI_BUILD_ROOT/firmware/ui-prototype/dab-worker-faults-NUOVO"
python3 tools/ram-test-6.18/dab/audit-reset-guards.py \
  "$RADIONOVELLI_BUILD_ROOT/firmware/ui-prototype/dab-reset-guards-NUOVO"
```

Il primo esegue 20 scenari su host/sanitizer/ARM con worker e UART reali,
peer Python indipendente, Cancel seguito da timeout, errori di enumerazione
e framing. Il secondo compila solo copie isolate con Reset 00/01/02:
01/02 devono essere respinti dai test, mai installati. Output nuovi con
log e sorgenti; nessun dispositivo radio o rete. Un PASS del caso prefisso
troncato riproduce un limite ancora aperto, non certifica recupero del frame.
[Difetti, FAIL prima/PASS dopo e limiti](../docs/research/linux-6.18/dab.md#fault-del-worker-e-riesame-dei-test-solo-offline).

Collisioni fra processi tuner, solo PTY locali in WSL Ubuntu 24.04:

```sh
export RADIONOVELLI_BUILD_ROOT="$HOME/radionovelli-6.18"
python3 tools/ram-test-6.18/dab/audit-session-ownership.py \
  "$RADIONOVELLI_BUILD_ROOT/firmware/ui-prototype/dab-session-NUOVO"
sudo env RADIONOVELLI_BUILD_ROOT="$RADIONOVELLI_BUILD_ROOT" \
  python3 tools/ram-test-6.18/dab/audit-session-ownership.py \
  "$RADIONOVELLI_BUILD_ROOT/firmware/ui-prototype/dab-session-NUOVO" --privileged
```

La prima fase deve essere non-root, la seconda root con `CAP_SYS_ADMIN`:
verifica il bypass Linux di `TIOCEXCL`, usando solo `/dev/pts`, mai la radio.
Snapshot e hash dei sorgenti devono coincidere fra le due fasi. Worker,
trasporto e player reali; GPIO/mixer simulati. Include scansioni concorrenti
fino all'enumerazione, dinieghi senza effetti hardware, cleanup, cancel prima
della configurazione, errore termios e crash. Il caso `late-session` verifica
un limite ancora presente: un vecchio ACK identico puo attraversare la nuova
sessione. PASS complessivo non significa freschezza risolta o DAB qualificata.
[Patch, schema e prove](../docs/research/linux-6.18/dab.md#isolamento-delle-sessioni-e-verifica-dello-schema).

Indagine delle risposte tardive fino al risultato DAB, solo offline in WSL:

```sh
export RADIONOVELLI_BUILD_ROOT="$HOME/radionovelli-6.18"
python3 tools/ram-test-6.18/dab/audit-scan-timeline.py \
  "$RADIONOVELLI_BUILD_ROOT/firmware/ui-prototype/dab-scan-timeline-NUOVO"
```

Worker/trasporto reali, peer Python con framing indipendente e avanzamento
temporale del DB; 18 casi host/ARM/sanitizer e sei confronti r9 host/ARM.
Conserva byte PTY, log, comandi e sorgenti in output nuovo. Include controlli
positivi/negativi e un falso zero sintetico anche dopo flush: PASS del test
non significa DAB risolta. [Risultati e limiti](../docs/research/linux-6.18/dab.md#freschezza-delle-risposte-fino-al-risultato-della-scansione).

Follow-up startup DAB, solo offline in WSL Ubuntu 24.04:

```sh
export RADIONOVELLI_BUILD_ROOT="$HOME/radionovelli-6.18"
python3 tools/ram-test-6.18/dab/audit-startup-worker.py \
  "$RADIONOVELLI_BUILD_ROOT/firmware/ui-prototype/dab-startup-worker-NUOVO"
python3 tools/ram-test-6.18/dab/audit-system.py \
  "$RADIONOVELLI_BUILD_ROOT/firmware/ui-prototype/dab-system-NUOVO"
```

Il primo compila worker/trasporto reali e fixture PTY in sei varianti
(host/ARM/sanitizer, normali e con tracing), esegue 17 scenari per variante
e verifica che le tracce contengano trasferimenti reali, GPIO e lease.
Il secondo inventaria gli archivi di sistema storici/candidati e produce
diff init/config/DTS. Output nuovi; nessun accesso radio o rete.
`trace-link.c` e uno strumento diagnostico separato, escluso dai builder
app: wrapper e comandi esatti sono registrati nel report. Non basta
impostare una variabile sull'app candidata per attivarlo.
Non costituisce una patch di ricezione o un payload installabile.
[Risultati, uso e limiti della traccia](../docs/research/linux-6.18/dab.md#follow-up-offline-catena-startup-e-diagnostica-del-worker).

Audit DAB riproducibile, senza dispositivi o rete (WSL, output nuovo):

```sh
export RADIONOVELLI_BUILD_ROOT="$HOME/radionovelli-6.18"
python3 tools/ram-test-6.18/dab/replay-evidence.py \
  "$RADIONOVELLI_BUILD_ROOT/firmware/ui-prototype/dab-replay-NUOVO"
```

Richiede catture/artefatti locali r5/r8/r9 e candidato del 4 novembre,
GCC host/ARM, QEMU e dtc. Verifica manifesti, sorgenti, riproducibilita
diagnostica, DTB/boardctl, parser su risposte decodificate e contratti PTY.
Non riproduce il segnale RF o RX mancanti e non installa nulla. Report/log
del giro finale `dab-replay-20261104-07` e gate R07 completo PASS sono nel
[dossier canonico](../docs/research/linux-6.18/application.md#audit-dab-offline-del-4-novembre-2026).
Nessuna modifica app o bundle installabile nuovo da questo audit.

Successore offline Bluetooth/writer/DAB: stesso gate canonico R07, ora con
due contratti ARM/QEMU aggiuntivi (helper BT cancellato/raccolto e transazione
WAV realmente pendente). `corrective-r07/package.py` confronta il delta con
`p4-2437d4cf858088d6`, include helper Bluetooth e CLI Microfono correnti,
preserva kernel/DTB/Camera/runtime e allega
[piano live separato](../tools/ram-test-6.18/corrective-r07/pending-live.txt).
`RADIO_MIC_WRITER_OBSERVE_MS=3000` e solo una finestra diagnostica esplicita
per il live futuro, disabilitata normalmente; non qualifica durabilita.
Piano DAB geografico descrittivo in `services/dab-plan-v1.json`: nessuna
mappatura automatica tra frequenze e indici T4B, nessuna stazione precaricata.

Il successore Browser/MMC del 3 novembre resta app+sistema: ripristina nel
gestore canonico start runtime/idle/API Browser persi nel correttivo e tratta
not-ready CD come attesa senza power-cycle. `corrective-r07/verify.py` include
confronto baseline, test discriminanti precedenti/corretti, prova del gestore
estratto dall'initramfs e loop reale con rifiuto hash errato/start/stop.
Usare il report aggiornato di `test_runtime_loop.py`; il modulo Camera puo
essere riusato dalla coppia identica verificata, con controllo patch/sorgente.
[Dossier e limiti](../docs/research/linux-6.18/application.md#correttivo-browsermmc-del-3-novembre-2026-offline).

Il correttivo successivo al live del 29 ottobre e app+sistema, non app-only.
Dopo il gate R07, usare `tools/ram-test-6.18/camera/build-r07-corrective.sh`
con output nuovo sotto `RADIONOVELLI_BUILD_ROOT`, quindi
`tools/ram-test-6.18/corrective-r07/verify.py --gate GATE --camera CAMERA
--loop-report REPORT --output NUOVO_OUTPUT` (su una riga).
Il report loop deriva da `test_runtime_loop.py --report REPORT`, eseguito
come root soltanto nel namespace WSL del test. Il verificatore confeziona
due payload identici da R07, prova staging/fault, identita/API e source-stable.
La consegna usa staging nuovo e selezione temporanea, non il triage8 del gate.
[Hash, limiti e recupero](../docs/research/linux-6.18/application.md#bundle-correttivo-successivo-al-live-del-29-ottobre-solo-offline).

R07 usa un ingresso offline obbligatorio che crea output nuovi sotto
`RADIONOVELLI_BUILD_ROOT` e registra snapshot sorgenti, revisione/stato Git,
comandi, hash ed esiti. Richiede Chromium host verificato gia presente; il
builder host e i due builder ARM sono quelli canonici. Compila i sei
contratti ARM/QEMU dal sorgente corrente, esegue ASan/UBSan sui contratti
compatibili, verifica due payload, manager e script transazionali e richiama
il gate R06 con Chromium locale e audit `strace`. Un passo assente, saltato o
fallito mantiene `report.json` in stato `OPEN`.
L'audit usa la copia locale di `strace` in
`r06-work/strace-tool/usr/bin/strace` sotto la build root; `--strace` consente
di indicare un'altra copia verificata senza installare pacchetti.

```sh
export RADIONOVELLI_BUILD_ROOT="$HOME/radionovelli-6.18"
python3 app/verification/r07/verify.py \
  "$RADIONOVELLI_BUILD_ROOT/firmware/ui-prototype/r07-NUOVA-DIRECTORY" \
  --chromium "$RADIONOVELLI_BUILD_ROOT/firmware/ui-prototype/browser-r8-isolation-headless-host/opt/chromium/chrome-headless-shell"
```

Il controllo `r01/check-boundaries.py` segue anche gli header transitivi e
controlla le viste; la revisione manuale dei percorsi e i test dinamici restano
necessari. TSan conserva il limite WSL gia documentato e non e contato come
pass. Il gate non installa nulla e non qualifica hardware o eMMC.
Per collaudare un aggiornamento dal server, passare
`--app-version VERSIONE` al gate per impostare la versione dichiarata
dal client nelle build host e ARM.

Per un aggiornamento della sola UI sul boot R07 corrente, dopo PASS:

```sh
python3 app/verification/r07/package-app-update.py \
  "$RADIONOVELLI_BUILD_ROOT/firmware/ui-prototype/r07-NUOVA-DIRECTORY" \
  --expected-installed-sha256 HASH_CORRENTE_VERIFICATO
```

Per EQ2 installata sul boot LTE specificare
`--expected-boot p4-bb4720d565220646` insieme a
`--expected-installed-sha256 4244b133cec55307ab61999fbdda1da27f5ccd326bbb3bd5152afb621960048a`.
La combinazione EQ2 con il boot storico R07 viene rifiutata.

Il packager controlla report, sorgenti app e doppio ARM; produce
`app-update.tar.gz` con ELF UI, gestore `radio4g-app` da usare in RAM,
manifesto, istruzioni e SHA-256. Non sostituire il gestore nell'initramfs.
Non trasferisce ne installa; l'hash atteso deve essere riconfermato live
insieme a identita, layout, spazio, mount e recupero. Il payload completo
triage8 del gate non e una procedura di aggiornamento del boot R07 installato.

R06 e completata solo offline. Per riprodurre i contratti delle otto funzioni
con log e misure locali, da WSL usare una directory nuova esterna al repository:

```sh
python3 app/verification/r06/verify.py \
  "$HOME/radionovelli-6.18/firmware/ui-prototype/r06-run-01"
```

Lo script esegue il builder host canonico, poi i contratti selezionati con
watchdog e inventario CTest; `report.json` registra revisione, seed, ambiente,
esiti e misure. `--build` riusa una build host gia completata; `--chromium`
aggiunge crash/bridge/frame reali sul PC e il simulatore Browser con due
aperture, Back, crash e rilascio audio; `--qemu-dir` esegue sei contratti
ARM compilati separatamente. Le coppie `--arm-a/--arm-b` e
`--payload-a/--payload-b` confrontano i due output. I limiti dell'harness
e del simulatore SDL 1024x600 sono in `r06/budgets.json`. Il contratto
`simulator-r06-app-budget` misura passo UI, accettazione, Stop, rilascio,
CPU, RSS e `write_bytes` del solo processo durante FM/Web/Browser e
standby/wake; l'orchestratore lo ripete tre volte e applica le soglie.
`--strace` usa un binario `strace` disponibile in WSL per attribuire scritture
e mutazioni ai processi/worker Camera, Microfono e Web; insieme a `--chromium`
controlla anche il profilo temporaneo del Browser e il ciclo integrato.
Per ripetere l'intero gate usare inoltre `--qemu-dir`, due build ARM e due
payload distinti con gli argomenti del verificatore. I tracciati e i rapporti
restano nella directory esterna indicata e sono soggetti ai budget locali.
`sd-audio-contract` e `cd-audio-contract` provano anche SD→Web→SD e
CD→Web→CD nello stesso player con adattatori, worker e decoder Web reali
su un server HTTP locale; resta simulato l'output hardware.
Nel test SD lo stesso processo attraversa poi Microfono e Camera reali con
lease condivisi, quindi Browser→Web→Browser con Chromium host se `--chromium`
e presente nel verificatore R06, prima di riprendere SD. L'acquisizione e sintetica.
La matrice con livelli e limiti di ciascuna transizione e nel
[sistema/UI](../docs/research/linux-6.18/application.md#r06-transizioni-e-diagnostica-completata-solo-offline).

R05 e chiusa solo offline. `platform/persist_transaction.h` descrive fase,
errore, commit e rilascio; `platform/persist_file.h` contiene le primitive di
lettura/scrittura complete. `persistent/releases/manager.py` accetta manifesti
v2 nel suo store host; il packager triage8 emette lo stesso descrittore dai
componenti reali, senza spostare il manager sulla radio. Gli esiti
di lettura U27 sono disponibili tramite `radio_preferences_load_status` e
`radio_wifi_secret_load_status`. Nessun comando di R05 installa una release.
Stage, switch e launcher sono renderizzati dai template in `browser/templates/`;
il renderer accetta solo i parametri nominati del manifesto e del profilo.

Per un residuo gia diagnosticato, `radio4g-recover discard KIND EXACT-TEMP-NAME`
richiede il nome esatto e applica identita e lock p10/p4. `KIND` e uno fra
`preferences`, `wifi`, `fm-cache`, `dab-cache`, `camera-temp`,
`camera-delete`, `mic-wav`, `mic-hash`, `mic-report`,
`preferences-backup`, `fm-cache-backup`, `dab-cache-backup`. Gli ultimi tre
coprono i link temporanei delle copie precedenti. Il comando non promuove
file e non interviene automaticamente al boot; dopo un esito incerto occorre
ispezionare il volume e ripetere il recupero in una nuova sessione controllata.

Per R01 eseguire da WSL Ubuntu 24.04, nella root del repository, dopo aver
preparato le dipendenze gia usate da consolidamento9:

```sh
bash app/verification/boundaries/verify.sh \
  "$HOME/radionovelli-6.18/firmware/ui-prototype/r01-NUOVA-DIRECTORY"
```

La directory deve essere nuova. Lo script registra provenienza e confronto
dello snapshot, compila/testa host, produce due build ARM e due payload,
esegue verifiche ARM/QEMU e transazioni isolate. Output e log restano in
`firmware/` fuori Git. `python3 app/verification/boundaries/check-boundaries.py`
puo essere eseguito separatamente e fa parte di CTest; segnala ogni
divergenza rispetto allo snapshot e fallisce per nuove dipendenze UI/LVGL
nel dominio. La procedura e soltanto offline; i suoi gate e limiti sono nel
[documento operativo](../docs/research/linux-6.18/application.md#r01-contratti-confini-e-baseline-offline).

Per modificare C/C++ usare **WSL: Reopen Folder in WSL** dalla palette
(`Ctrl+Shift+P`), scegliendo Ubuntu-24.04. I sorgenti restano nella stessa
cartella Windows; compilatori, header Linux e IntelliSense lavorano in WSL.
Installare le estensioni consigliate WSL e C/C++ (quest'ultima anche in WSL).
La sola finestra Windows non puo usare direttamente i compilatori Linux.

La Task **Radio4G: prepara IntelliSense (WSL)** configura CMake in directory
dedicate, compila SDL per i suoi header generati e verifica la sintassi di tutti i sorgenti
C/C++ sotto `tools/`. Non compila/installa un firmware e non esegue helper hardware.
Eseguirla dopo modifiche a CMake, dipendenze, aggiunta/rimozione di sorgenti o
spostamento del checkout; non serve per ogni modifica al contenuto di un file.
Richiede anche le dipendenze ARM e TinyALSA gia usate da `build-linux.sh`.

Con **C/C++: Select a Configuration** scegliere **Radio4G - Simulatore (WSL)**
oppure **Radio4G - Radio ARM (WSL)**. Include, macro e standard dei file CMake
provengono da `compile_commands.json`, non da una lista ricorsiva di tutte le
directory. Nei file condivisi vince il profilo scelto; file esclusivi hardware
conservano ARM, test e simulatore esclusivi conservano il profilo host.
Gli helper RAM esterni a CMake ricevono un profilo di analisi ARM separato,
con header Linux/TinyALSA e verifica sintattica; i loro builder restano canonici.
Sono inclusi anche `boot-exchange.c` (ARM) e il decoder precedente
`web_decode.c` (analisi host con curl/minimp3 locali), senza inserirli nei target
app correnti. Le dipendenze di quest'ultimo restano necessarie per l'indice completo.
Un nuovo sorgente dell'app fuori dai target CMake viene segnalato, non nascosto.

Database e rapporto di copertura sono in `firmware/ui-prototype/editor/`,
fuori Git; le configurazioni riproducibili VS Code sono versionate. Le build
editor usano `build-editor-*-host/arm` sul filesystem Linux e non modificano
le build del simulatore in uso. Sono configurazioni di analisi, non release
per la radio: l'identita di un bundle resta governata dalla procedura dedicata.
I sorgenti vendor/kernel sotto `firmware/` non sono indicizzati in massa:
richiedono il database della rispettiva build. Le diagnostiche reali restano attive.

Da VS Code su Windows: **Terminale -> Esegui attivita** e selezionare
**Radio4G: simulatore (compila e avvia)**. La Task compila i sorgenti correnti,
esegue CTest e apre la finestra tramite WSLg solo se i test passano.
**Radio4G: simulatore (compila e testa)** esegue gli stessi controlli senza GUI.
Chiudere la finestra per terminare. Mouse = touch, frecce sinistra/destra =
manopola navigazione, su/giu = volume, M = mute, spazio = pulsante power.

Richiede WSL Ubuntu-24.04 con WSLg, CMake/Ninja/compilatore e le dipendenze
locali predisposte (`prepare.ps1`, `build-web-media.sh host`,
`build-bluetooth-client.sh host`). La Task non installa dipendenze automaticamente.
Per un'altra distribuzione usare `simulator.ps1 -Distribution NOME`.
Le build sono isolate per percorso del workspace sotto il filesystem Linux,
in `~/radionovelli-6.18/firmware/ui-prototype/build-vscode-*` (o sotto
`RADIONOVELLI_BUILD_ROOT`); una seconda Task sullo stesso workspace viene rifiutata
finche la prima e attiva. Non usa la seriale e non distribuisce nulla sulla radio.
Il simulatore verifica UI e comportamenti modellati, non kernel/DTB o periferiche
reali; Camera/Microfono hanno copertura simulata parziale.

Da Linux/WSL con dipendenze predisposte:

```sh
bash app/scripts/build/build.sh        # simulatore e CTest
bash app/scripts/development/run.sh          # avvio simulatore
bash app/scripts/build/build-linux.sh  # binario ARM
```

`RADIO_UI_BUILD_DIR` sceglie una directory di compilazione esterna ai
sorgenti; `RADIONOVELLI_BUILD_ROOT` sceglie il workspace Linux.
Dipendenze locali in `firmware/ui-prototype/deps/`: non sono una cache
da eliminare insieme alle vecchie compilazioni.

Gli script `package-*.py` confezionano artefatti diversi: RAM, sistema
persistente, Bluetooth e dati U27. Non sono versioni intercambiabili dello
stesso comando. Prima di usarli consultare `--help` e il documento del modulo.
Gli script diagnostici non sono comandi di build e possono accedere alla radio.

## Bundle integrato v1

`build.sh` e `build-linux.sh` accettano opzioni CMake aggiuntive:
`-DRADIO_DEVICE_CID=<CID osservato> -DRADIO_MEDIA_UUID=<UUID p4 osservato>`.
Usare directory di build separate per unita. Il profilo genera un unico
header per UI, Camera e Microfono e `device-identity.json` nella build.
`--device-identity` nei tre eseguibili deve coincidere; il gestore app rifiuta
update/rollback della sola app con identita o API incompatibili.

`package-v1.py --app-build <build ARM> --target <JSON locale> --output <nuova directory firmware>`
ricompone la v15 con kernel/DTB conservati. Il JSON contiene `cid`, `p4_uuid`,
`previous_boot`, `previous_app_sha256` e `previous_system` (hash del trio
installato), da riconfermare live prima dello staging. Produce manifesti,
sorgenti, payload, staging p10 e comandi di boot temporaneo/recupero RAM.
Non seleziona il boot e non scrive p4/p6. Il rollback di sistema conserva
i dati, ma la v15 precedente della nuova radio non puo salvarli correttamente.
I test `media-identity-contract` e `tests/stage_v1_test.py` coprono rifiuto
di identita errata, volume dirty, hash errato e copia interrotta; la durabilita
e le funzioni hardware restano da collaudare sulla radio.

## Confini del sorgente

Output, catture e bundle vanno sotto `firmware/`, fuori Git. Conservare
i percorsi attuali finche builder e packager li usano; una rinomina della
directory applicativa richiede una migrazione e una build dedicate.
Le baseline hardware separate restano in [ram-test-6.18](../tools/ram-test-6.18/README.md).
I criteri U30 sono nel [documento applicativo](../docs/research/linux-6.18/application.md#interazione-e-stile-approvati);
usare tema/componenti LVGL e schermate del simulatore per la verifica visiva.

RDS/telemetria della candidata v1: PS same-tune con retry, RadioText opzionale,
refresh anche senza cambiare frequenza; strength FM e qualita DAB native
lette senza retune e mostrate solo sulla card in ascolto. Valori non
calibrati: nessuna conversione in SNR/percentuale. SNR n/d e jack automatico
bloccato dal cablaggio documentato; vedere
[gate e prove](../docs/research/linux-6.18/application.md#fm-e-rds).

Cellulare v1: pagina Dati mobili, worker asincrono, uplink esclusivo e cleanup
in standby/arresto; modem spento al boot. APN volatile, PIN una volta per boot,
roaming disabilitato. `package-v1.py` aggiunge helper e PPP pinning senza
modificare kernel/DTB. `--cellular-apks` indica la cache verificata contenente
libcrypto3 (provider legacy richiesto). Test `cellular-contract` e
`cellular-shell-contract`; qualifica hardware ancora aperta.
Volume Bluetooth: attenuazione PCM comandata dalla manopola destra,
backend SOFTVOL esplicito e guadagno locale normalizzato ad ogni apertura.

La candidata `v1-fixes-r5` aggiunge recupero Microfono dagli ID di transazioni
incomplete, selezione Wi-Fi conservata a modem gia spento, pulsanti LTE
vincolati allo stato e lanciatore PPP con pubblicazione atomica dell'ownership
prima dell'exec. `cellular-ppp-ownership` induce interruzioni reali del lanciatore
su processi fittizi; `cellular-shell-contract` esercita connect/status/off con
AT/rete simulati. Nessuno dei due test accede al modem.

Diagnostica dalla console della radio: `radio4g-debug` esporta su stdout una
selezione limitata dei log; tenerla nella cattura seriale prima di un POR.
I log sono volatili in `/run`, senza scritture eMMC automatiche. Eventi LTE:
`/run/cellular/events.log` e `events.previous.log` (rotazione a 64 KiB).
App e Camera conservano al riavvio gli ultimi 64 KiB della sessione precedente.
L'esportazione include fase, errno, PID, tempi monotoni, timeout e cleanup;
esclude risposte AT/PPP grezze, PIN, APN e password. Il log corrente completo
di app/Camera mantiene il comportamento precedente e non ha rotazione live.

## Ricette storiche per versioni specifiche

Le sezioni successive servono a riprodurre i singoli esperimenti. Per il
percorso corrente vedere [Video e banco Wayland](#video-e-banco-wayland).

## Browser r8: build e verifiche offline

Stato, architettura, risorse e limiti sono nel
[documento UI](../docs/research/linux-6.18/application.md#r8-browser-confezionato-offline).
Bundle locale prodotto: `firmware/ui-prototype/v1-browser-r8/`, ID
`p4-a32950a9df488be5`. Chromium ARM e il packaging hanno superato i gate
offline; le prove successive in RAM hanno richiesto fix loop/timeout e
mostrato limiti di rendering/YouTube. Non installare il bundle originale.
Stato corrente e distinzione fra unita nel documento UI collegato sopra.

R8 usa un packager separato e conserva `v1-wifi-r7`. Questo e un riferimento
storico di build: sulla nuova geometria la baseline documentata e scroll7;
usare il rollback compatibile e il recupero descritti nel documento UI.
Non eseguire i comandi di staging/boot durante questa fase offline. La compilazione Chromium deve terminare prima del
confezionamento: una build PC o il solo `gn gen` non sono una qualifica ARM.

In WSL Ubuntu 24.04, con toolchain ARM, dipendenze app gia preparate,
Python 3, OpenSSL, squashfs-tools, qemu-user e debian-archive-keyring:

```sh
export RADIONOVELLI_BUILD_ROOT="$HOME/radionovelli-6.18"
B="$RADIONOVELLI_BUILD_ROOT/firmware/ui-prototype"
S="$PWD/app/components/browser"
bash "$S/prepare-chromium.sh"
bash "$S/prepare-toolchain.sh"
bash "$S/configure-chromium.sh"
JOBS=3 bash "$S/build-chromium.sh"
bash "$S/prepare-runtime.sh"
python3 "$S/assemble-runtime.py" --packages "$B/browser-r8-runtime" --output "$B/browser-r8-root-release"
```

Il sorgente Chromium e fissato a 155.0.8059.84 e hash verificato. I tool
clang/rust/sysroot seguono le revisioni fissate nel sorgente; sul PC servono
anche loader/librerie i386 (`libc6-i386`, `lib32gcc-s1`, `lib32stdc++6`, `libglib2.0-0t64:i386`, `libexpat1:i386`): il generatore host dello snapshot V8 e un eseguibile a 32 bit. Verificare con `ldd out/radio4g-arm/clang_x86_v8_arm/v8_context_snapshot_generator` che non compaia `not found`.
Prevedere almeno 150 GB liberi reali sul disco che ospita WSL, non soltanto
lo spazio virtuale indicato da `df`. La build richiede ore e molta RAM;
`JOBS=3` e la configurazione usata con WSL limitato a 16 GiB. Aumentarlo
solo dopo aver misurato la memoria di picco. Non abilitare Qt/X11/Wayland
o disabilitare sandbox per superare un errore.
La build r8 produce `headless_shell` dal sorgente Chromium, con UI LVGL e
DevTools pipe privata; non e un browser di un altro motore. Il binario
desktop `chrome` completo non e richiesto dal bundle. Il test PC usa
`chrome-headless-shell` ufficiale della stessa versione. La sandbox
resta obbligatoria e TLS non ha alcun flag di bypass.
Un cambio della UI C richiede la sola build incrementale dell'app; un cambio
del bridge Python o del packager richiede solo la rigenerazione del runtime e
del bundle. Cambi kernel richiedono una build kernel separata. Versione,
configurazione o sorgenti Chromium modificati richiedono invece una nuova
compilazione del motore, con riuso degli oggetti compatibili; gli aggiornamenti
di sicurezza e del Chrome Root Store incorporato non si ottengono cambiando
soltanto il PEM Mozilla.

`runtime-packages.json` fissa 108 archivi Debian per versione, architettura
e SHA-256; `trust-assets.json` fissa CA Mozilla e licenza. La preparazione
riusa gli archivi verificati; un nuovo download usa metadata APT firmati
e fallisce se le versioni fissate non sono piu disponibili. Conservare la
cache `browser-r8-runtime`, metadata APT, sorgente Chromium e toolchain
insieme alla release. Non sostituire silenziosamente un pacchetto.

Il kernel viene configurato in un output nuovo con `configure-kernel.sh`
e compilato con `build-kernel.sh`; `RADIO_BROWSER_KERNEL_BUILD` seleziona
l'output. `audit-baseline.py` verifica r7, identita e lista delle sole
opzioni kernel consentite. Per l'app usare `build-linux.sh` con il profilo
CID/UUID della nuova radio, come per r7, in due directory indipendenti.
I target `radio4g-browser-launch` e `radio4g-browser-loop` vengono compilati
staticamente con l'app. Il secondo e necessario perche BusyBox r7 non ha
`CONFIG_FEATURE_MOUNT_LOOP`; monta il runtime verificato RO e stacca il loop
automaticamente allo smontaggio.

```sh
for name in browser-r8-kernel-runtime-v2 browser-r8-kernel-repro; do
  RADIO_BROWSER_KERNEL_BUILD="$B/$name" bash "$S/configure-kernel.sh"
  RADIO_BROWSER_KERNEL_BUILD="$B/$name" JOBS=8 bash "$S/build-kernel.sh"
done
for name in browser-r8-arm browser-r8-arm-repro; do
  RADIO_UI_BUILD_DIR="$B/$name" bash app/scripts/build/build-linux.sh \
    -DRADIO_DEVICE_CID=150100384753443452137d1358903400 \
    -DRADIO_MEDIA_UUID=436b6660-170a-4ad0-b345-cf950b83b59f
done
```

`--browser-api` dell'eseguibile r8 deve restituire
`radio4g-browser-v2` nella candidata integrated-final: richiede ACK dei frame e
proprieta esclusiva dell'audio Browser; l'aggiornamento della sola app rifiuta
UI v1 incompatibili con il nuovo bridge. Il rollback v15 usa il proprio initramfs.

```sh
# Richiede kernel/app completati e riprodotti negli output attesi dallo script.
RADIO_BROWSER_RUNTIME_ROOT="$B/browser-r8-root-release" bash "$S/finish-release.sh"
```

`finish-release.sh` verifica due build di kernel/moduli/app, chiude le
dipendenze ELF ARM hard-float incluse quelle dinamiche Python, esegue il
controllo versione Chromium con qemu Cortex-A9, include licenze e genera
due squashfs e due bundle identici. Non ricompila Chromium due volte:
la riproducibilita dell'intera compilazione Chromium resta una verifica
distinta dal confezionamento deterministico.

Le prove browser reali sul PC sono `test_chromium.py`, `test_tls.py`,
`test_bridge.py` e il simulatore `--browser-test`; richiedono un Chromium
host della stessa versione e utente non root. `test-isolation.sh` usa root
soltanto sul PC, in un mount namespace privato, per verificare il launcher
con sandbox attiva e cleanup SIGKILL. `test_runtime_python.py` usa Python
ARM sotto qemu-user. `test-loop-mount.sh` prova su Linux PC, in un namespace
mount privato, il mount squashfs RO e il distacco automatico. I normali CTest
includono URL/ricerca e pipe/errori.
Nessuna di queste prove dimostra compatibilita hardware o prestazioni live.

### Correzioni Browser con runtime esterno invariato

La nuova candidata `v1-browser-r8-integrated-final` usa screencast JPEG qualita 75
a 1024 pixel, obiettivo 200 ms, ultima immagine e ACK dopo il refresh LVGL.
Il decoder TJPGD evita la decodifica PNG del percorso precedente; il tempo
ARM effettivo resta da misurare. `test_frame_flow.py --executable <host Chromium>`
verifica animazione, cadenza e consumatore lento; `test_bridge.py` verifica
errori rete, riapertura e cleanup. Il runtime Chromium non cambia.

Browser acquisisce una sorgente esclusiva nel player dopo il rilascio delle
risorse legacy/Camera/Microfono. Il launcher espone solo un FIFO PCM in
scrittura a UID490; ALSA converte a S16_LE stereo 48 kHz, il ricevitore limita
la lettura al tempo reale e usa i backend speaker/BlueALSA esistenti.
Il pulsante Audio sceglie speaker o Bluetooth e indica attesa/errore BT;
nessun fallback automatico agli speaker dopo perdita BT. Volume/mute sono
quelli della radio. Back, Stop del player, standby e crash chiudono Browser
e rilasciano audio/FIFO prima delle altre sorgenti. Uscite cablate diverse
dagli speaker non sono abilitate senza routing qualificato.

`test_audio_adapter.py` verifica esclusivita, riapertura, cleanup fallito e
preservazione di directory preesistenti; `browser-pcm-contract` verifica il
ricevitore con hardware simulato. `test_audio.py` usa Chromium reale e
`test-isolation.sh` aggiunge video sintetico VP8/Opus tramite touch e FIFO,
nel namespace reale UID490. Non sono ascolti sulla radio o test YouTube.
YouTube va provato senza login, iniziando manualmente a 144p/240p;
decodifica software, fluidita, sincronizzazione AV e stabilita ARM sono aperte.
Il target di 5 frame/s dello schermo Browser non equivale al frame rate del
video decodificato. H.264/AAC e VPU i.MX6 non sono promessi da questa build.

Per il futuro collaudo integrato, `RADIO_BROWSER_DIAGNOSTICS=1` nell'ambiente
della UI seleziona il launcher diagnostico gia incluso. `BROWSER_LOAD`
registra tempi numerici del documento principale, `BROWSER_PRESENT` il
ritardo fino all'ACK e `BROWSER_MEDIA` tempo/stato/frame/dropped del video;
sonde IPC/renderer ogni 10 s, con timeout limitati, e campioni cgroup ogni
0,5 s. Nessun URL, credenziale o contenuto nei log. I probe diagnostici
possono influire sui tempi e vanno distinti dal normale avvio.
Gli hash di offline3 non descrivono questi sorgenti; ricostruire entrambe
le build ARM e confezionare integrated-final due volte con `finish-release.sh`.

La candidata `v1-browser-r8-offline3` porta `bridge.py`, `cdp.py` e `url.py`
nell'initramfs. Il launcher li monta RO nel proprio namespace sopra le copie
del runtime: motore, librerie e CA restano quelli dell'immagine originale
verificata. Il payload leggero non contiene `runtime.squashfs`; il riferimento
obbligatorio con dimensione/hash e in `browser/runtime-reference.json`.
Non e un payload autosufficiente: Browser e staging richiedono quell'immagine,
verificata prima di qualsiasi remount p10. Un halt perde la copia RAM.

La build ARM include anche `radio4g-browser-launch-diag` e
`radio4g-browser-probe`, non selezionati dal normale avvio UI. La sonda
`light`/`youtube` scarta i pixel e registra tempi, CPU, namespace, sandbox,
cgroup memory/pids e tmpfs; CDP registra solo metodi ammessi ed esiti,
mai URL, credenziali, errori grezzi o contenuti pagina. Dopo timeout screenshot,
la sola diagnostica prova IPC browser ed esecuzione renderer (massimo 2+2 s).
Il codice di uscita precedente al cleanup resta distinto dal processo ucciso
dal cleanup. `ram-gates.txt` nel bundle contiene la sequenza da ispezionare
un gate alla volta; non avvia automaticamente i collaudi legacy.

Riproduzione offline, dopo le due build ARM:

```sh
export RADIO_BROWSER_REUSE_RUNTIME="$PWD/firmware/ui-prototype/v1-browser-r8/browser/runtime.squashfs"
export RADIO_BROWSER_REUSE_REPORT="$PWD/firmware/ui-prototype/v1-browser-r8/browser/runtime-report.json"
export RADIO_BROWSER_RELEASE_DIR="$PWD/firmware/ui-prototype/v1-browser-r8-offline3"
export RADIO_BROWSER_RELEASE_REPRO="$HOME/radionovelli-6.18/firmware/ui-prototype/browser-r8-offline3-repro"
export RADIO_BROWSER_VERIFICATION_DIR="$HOME/radionovelli-6.18/firmware/ui-prototype/browser-r8-offline3-verification"
bash app/components/browser/finish-release.sh
```

Le directory di destinazione devono essere nuove. Il verificatore del bundle
leggero richiede `verify-r8.py BUNDLE --baseline BASELINE --runtime IMMAGINE`;
verifica anche i controlli nell'initramfs contro i sorgenti archiviati. Nessuna
scrittura sulla radio fa parte di questi comandi. La cache PNG e limitata a
4 MiB mentre Browser possiede lo schermo; viene disabilitata al ritorno alle
Impostazioni se prima era disabilitata. Beneficio e stabilita ARM da misurare.

## Candidata YouTube UX youtube6 (precedente a scroll7)

Bundle offline `firmware/ui-prototype/v1-browser-r8-youtube6/`, runtime r8
esterno invariato. Limite normale 768 MiB, nessuna swap. Launcher diagnostico:
`RADIO_BROWSER_MEMORY_MIB=768|1024` e
`RADIO_BROWSER_FRAME_PROFILE=baseline|adaptive`, insieme a
`RADIO_BROWSER_DIAGNOSTICS=1 radio4g-app start` dopo stop sicuro.
Normale: JPEG 65, cadenza adattiva 50..500 ms, un frame UI pendente;
baseline diagnostica: JPEG 75/200 ms. Nessuna qualifica FPS ARM implicita.

`browser/youtube-gates.txt` viene incluso e verificato nel payload: descrive
confronti, clip locale, YouTube pubblico, 30 minuti, dieci aperture/Back,
audio, memoria e cleanup. Output grafico diretto Chromium resta una decisione
successiva alle misure, non una funzione inclusa. Stato, hash e limiti in
[documento UI](../docs/research/linux-6.18/application.md#bundle-youtube6-offline).

Test host aggiuntivo: `python3 app/components/browser/test_busy_bridge.py
--executable PERCORSO_CHROMIUM` (su una sola riga). `test_frame_flow.py` accetta
il profilo tramite ambiente; `test-isolation.sh` verifica VP8 e VP9 con Opus,
UID490, sandbox e cleanup. La variante diagnostica permette lo stesso test
con budget 1024 MiB; non trasferisce autorizzazioni al target.

## YouTube6 con barra laterale (scroll7)

Candidata corrente **`p4-e97ae35e89e71a16`**, offline in
`firmware/ui-prototype/v1-browser-r8-scroll7/`; conserva
YouTube6 originale. Su/Giu sostituiti dalla scrollbar nativa Chromium larga
48 px, trascinabile nella fascia destra; mosse accorpate e rilascio finale
inviato anche con dito fuori fascia. Toolbar con piu spazio per lo stato.
Stile installato a ogni documento senza polling JS; siti con scroll container
speciali/shadow DOM richiedono collaudo dedicato, incluso YouTube live.
Cambio altezza tastiera riavvia una volta lo screencast per pagine statiche.
Hash e qualifiche nel [documento operativo](../docs/research/linux-6.18/application.md#youtube6-con-barra-laterale-scroll7-offline).
I bundle sotto `firmware/` sono immutabili e fuori Git: il loro archivio sorgenti
registra lo snapshot di confezione, precedente a eventuali aggiornamenti
successivi dei README. Una modifica documentale non rigenera payload o hash.
Test: `browser/test_scrollbar.py --executable BINARIO --output DIRECTORY`,
fixture locale con altezza dinamica, drag rapido, resize e nuova navigazione;
simulatore `RADIO_BROWSER_TEST_SCROLLBAR=1 ... --browser-test DIRECTORY`.

## Bundle r7: sicurezza Wi-Fi

La nuova build Wi-Fi e separata dal builder RAM congelato:

```sh
bash app/components/wifi/build.sh
RADIO_UI_BUILD_DIR="$HOME/radionovelli-6.18/firmware/ui-prototype/build-v1-wifi-r7-arm" \
  bash app/scripts/build/build-linux.sh \
  -DRADIO_DEVICE_CID=150100384753443452137d1358903400 \
  -DRADIO_MEDIA_UUID=436b6660-170a-4ad0-b345-cf950b83b59f
```

`package-v1.py` richiede `--wifi-prefix <wifi-r7/install>` e
`--predecessor <bundle r6>` per includere i nuovi strumenti. Verifica i
manifesti, confronta tutti gli entry con r6 e rifiuta modifiche esterne alla
lista Wi-Fi/UI/boot consentita. Camera/Microfono, kernel, DTB, firmware e
librerie LTE restano identici a r6. Usare una nuova directory `--output`;
target e rollback descrivono la v15 installata, non la r6 offline.

Le reti usano `wifi.v2` su p10; in assenza di v2 si importa U27 come WPA2.
Un v2 corrotto non recupera password da v1. La release precedente ignora v2:
vede solo le vecchie reti v1, eccetto quelle dimenticate da r7. Nuove reti e
modifiche alle password in r7 non vengono replicate nel formato precedente.
Il salvataggio segue associazione/IP anche quando il DNS non e disponibile.

Enterprise richiede CA, dominio RADIUS e identita. Per TLS importare anche
certificato client e chiave PEM non cifrata (archivio privato 0700/0600,
non cifratura della eMMC). CA/intermedie possono essere raccolte in `ca.pem`.
Preparare sul PC con `wifi/prepare-certificates.py --help`: produce un tar
privato e comandi seriali sotto `firmware/`, senza trasferire o installare.
`radio4g-wifi-certificates --import ID /run/radio4g-wifi-import/ID` valida
CA/validita/coppia chiave-certificato e pubblica un ID immutabile con
transazione p10. Per rinnovo usare un nuovo ID. Dimentica rimuove anche i
certificati del profilo non condivisi con altre reti. Un errore di cleanup
va risolto prima di dichiarare eliminate le credenziali; un POR durante la
rimozione puo lasciare file certificato orfani, senza ripristinare il profilo.

`wifi/verify-runtime.py` esercita il binario ARM con driver `none`, in un
namespace di rete isolato, e l'importatore in modalita `--check`. I fixture
sono generati da `wifi-test <directory>`. Serve root solo nel namespace per
il socket PF_PACKET; non usare il driver nl80211 del PC. Queste prove non
sono handshake WPA/EAP con un AP e non qualificano la WL1837.
Procedura e gate hardware nel [documento Wi-Fi](../docs/research/linux-6.18/wifi-network.md).

## Consegna offline Bluetooth/writer/DAB del 4 novembre 2026

Il successore `p4-6588a40f203526c6` di `p4-2437d4cf858088d6` ha superato
i gate applicativo e sistema, 89/89 host, otto contratti QEMU, R06 e doppia
produzione riproducibile. [Report e hash](../docs/research/linux-6.18/application.md#successore-bluetooth-writer-e-dab-consegna-offline-del-4-novembre-2026),
[piano live separato](../tools/ram-test-6.18/corrective-r07/pending-live.txt).
Nessun accesso hardware; i gate R07 live restano aperti.

## Candidato video locale con CSS

Su Ubuntu 24.04, eseguire `bash browser/build-dvd-css-runtime.sh INPUTS
BASELINE OUTPUT` dalla directory dell'app per ricostruire il runtime.
INPUTS contiene libdvdcss-1.6.0.tar.xz, la firma .asc e release-key.gpg.
Servono Meson, Ninja, il compilatore ARM e squashfs-tools.

Dopo il PASS R07, dalla radice del repository eseguire

```sh
python3 tools/ram-test-6.18/system-contract/package-local-video.py \
  GATE RUNTIME AUTHOR_ROOT OUTPUT.zip --css --baseline LTE_DELIVERY
```

`LTE_DELIVERY` è la consegna verificata del predecessore LTE.
`OUTPUT.zip` va sotto `RADIONOVELLI_BUILD_ROOT`. Il packager CSS verifica
i due ELF del gate, il caricamento di libdvdcss nel probe e nel player ARM
e abbina initramfs e runtime. [Candidato e vincoli di spazio](../docs/research/linux-6.18/application.md#correttivo-video-locale-del-3-dicembre-2026).
