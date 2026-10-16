# Applicazione Radio4G

Questa directory contiene l'app LVGL per la radio e il simulatore PC.
Lo stato funzionale e i limiti sono nel [documento UI](../../docs/research/ram-test-6.18/prototype_ui.md).

| Directory | Responsabilita |
| --- | --- |
| `ui/` | Schermate, componenti, tema e touch |
| `core/` | Modello applicativo, player e input |
| `services/` | Protocolli, cataloghi, decoder e backend simulati |
| `platform/` | Integrazione Linux/SDL, audio, rete e persistenza |
| `camera/`, `microphone/` | Acquisizione, archivi, servizi e bundle dedicati |
| `persistent/` | Boot, aggiornamento, dati, installazione e recupero |
| `tests/` | Verifiche applicative e contratti hardware simulati |
| `cmake/`, `font-tools/` | Configurazione build e strumenti font |

## Comandi principali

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
bash tools/prototype-ui/build.sh        # simulatore e CTest
bash tools/prototype-ui/run.sh          # avvio simulatore
bash tools/prototype-ui/build-linux.sh  # binario ARM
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
Le baseline hardware separate restano in [ram-test-6.18](../ram-test-6.18/README.md).
Immagini e riferimenti per U30 restano in
[ui-wireframes](../../docs/research/ram-test-6.18/ui-wireframes/).

RDS/telemetria della candidata v1: PS same-tune con retry, RadioText opzionale,
refresh anche senza cambiare frequenza; strength FM e qualita DAB native
lette senza retune e mostrate solo sulla card in ascolto. Valori non
calibrati: nessuna conversione in SNR/percentuale. SNR n/d e jack automatico
bloccato dal cablaggio documentato; vedere
[gate e prove](../../docs/research/ram-test-6.18/prototype_ui.md#fm-e-rds).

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

## Bundle r7: sicurezza Wi-Fi

La nuova build Wi-Fi e separata dal builder RAM congelato:

```sh
bash tools/prototype-ui/wifi/build.sh
RADIO_UI_BUILD_DIR="$HOME/radionovelli-6.18/firmware/ui-prototype/build-v1-wifi-r7-arm" \
  bash tools/prototype-ui/build-linux.sh \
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
Procedura e gate hardware nel [documento Wi-Fi](../../docs/research/ram-test-6.18/wifi-network-validated.md).
