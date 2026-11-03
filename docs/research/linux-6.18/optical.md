# Lettore ottico CD/DVD

## Live Browser/MMC del 3 novembre 2026

Sul boot temporaneo `p4-2437d4cf858088d6` l'app era ferma durante la
diagnostica autonoma. Un solo boardctl, `DVD_EN` alto e Pioneer DVR-K06 su
`/dev/sr0` verificati. TUR ha dato sense `02/3A/00` e Linux
`drive_status=2`; INQUIRY valido. Il monitor ha raccolto 20 campioni uguali,
ma **il CD non era ancora stato inserito**, quindi non misura la transizione
fisica e non prova un'espulsione. Dopo DVD off e avvio app, il polling ha
conservato alimentazione/fd in `CD_MEDIA_WAIT` (status 2 poi 3); il disco
inserito dalla UI ha dato TOC 14. Traccia 03 per almeno 180 s senza Seek,
audio continuo confermato dall'utente; 01/08, Pausa/Riprendi, Next/Seek,
Stop ed Eject riusciti, senza espulsione spontanea riferita. Log: primi
`CD_READ_SLOW` 741/80 ms e `CD_WRITE_SLOW` 28 ms, poi nessun errore rilevato.
PASS mirato su questa sessione, senza attribuire la causa del precedente
not-ready. [Cattura e stato generale](application.md#correttivo-browsermmc-del-3-novembre-2026-offline).

## Diagnosi offline dopo il live del 3 novembre 2026

Pioneer DVR-K06 Q609, stessa app CD buffer `62d79ae7...`: il 30 ottobre
TOC 14 e tracce 01/08 riusciti; il 3 novembre FAIL prima del TOC, anche dopo
Eject/reinserimento. Non e una prova contro buffer, lettura CD-DA o PCM:
quei livelli non sono stati raggiunti. La prova lunga MATSHITA ram11l non
qualifica il Pioneer; scroll7 ha ascolti 1/4 ma non traccia 03/180 s.

Il sorgente Linux conservato `drivers/scsi/sr_ioctl.c:sr_drive_status`
restituisce `CDS_TRAY_OPEN` anche per initialization-required e come fallback
SCSI: `status=2` non dimostra da solo un'espulsione fisica. La cattura del
3 novembre non contiene autosense durante il difetto; causa iniziale aperta.
Il polling app conserva fd/power per absent/tray-open, ma dopo 10 s di
`CDS_DRIVE_NOT_READY` pubblicava errore e spegneva DVD. Il log mostra
`status=3` seguito da DVD power 0/1: questa gestione del transitorio e un
difetto dimostrato, non prova della causa meccanica/RF/USB sottostante.

Correzione: conservare fd e alimentazione anche dopo la deadline not-ready,
snapshot `CD_WAITING`, messaggio di attesa e refresh della pagina visibile
secondo la cadenza esistente. Nessun TOC/Play anticipato; errori ioctl/TOC e
Stop/cancel conservano cleanup. Test discriminante contro il worker del
30 ottobre, EIO/eject e regressione audio. Batch otto settori, fallback,
PCM 16 periodi, formato/route/attenuazione restano invariati.

`optical-control monitor /dev/sr0` e una diagnostica **esplicita**, con
ownership esclusiva e alimentazione gia stabile: 20 campioni TUR, primo
INQUIRY, timestamp monotono, autosense grezzo e decodifica fixed/descriptor,
poi stato Linux. Un fd, nessun load/eject/power implicito; timeout comando
5 s e intervallo 1 s. Exit nonzero conserva anche un errore iniziale seguito
da GOOD. Host e ARM/QEMU simulano tutte le chiamate senza aprire hardware.
Prossima prova: inserimento fisico correlato con TUR/sense, USB e rail; solo
dopo GOOD/TOC traccia 03 per 180 s, tempi CDDA/PCM e ascolto utente. Se
diverge, stesso disco/traccia/durata su scroll7 temporaneo.
[Candidato e gate](application.md#correttivo-browsermmc-del-3-novembre-2026-offline).

## App CD buffer live, 30 ottobre 2026

Nuova app `62d79ae7...` sul boot correttivo temporaneo: Pioneer DVR-K06
Q609, CD audio trattenuto, TOC 14 tracce. La lettura in batch di otto
settori e il PCM con 16 periodi hanno dato `CD_PLAY` sulle tracce 01 e 08;
l'utente conferma musica continua e corretta, anche dopo quattro Seek avanti,
Next e Pausa/Riprendi. Stop: `CD_CLEANUP safe=1`, audio sicuro e disco
trattenuto. L'utente ha poi avviato esplicitamente FM, e tornato su CD e
premuto Eject: `CD_EJECT ok=1`, seguito da polling a disco assente. Nessuna
espulsione non comandata in questo boot. Nessun `CD_READ_FAILED`, retry o
`CD_WRITE_SLOW`; dopo lo spin-up iniziale, letture lente fino a 247 ms sono
state assorbite senza interruzione udita. **PASS mirato**, non qualifica la
traccia 03 che nel boot precedente era intermittente, ne un playback lungo
senza Seek. Prossima prova: stessa traccia 03 e disco per almeno 180 s,
registrando tempi CDDA/PCM e ascolto. [Sessione e rollback](application.md#app-cd-buffer-live-30-ottobre-2026).

## Correttivo R07 live, 30 ottobre 2026

Il bundle `p4-7d80062f36a80506` e stato avviato temporaneamente e poi
riportato a R07 dopo **FAIL audio CD**. Con app fermata, diagnostica MMC
esclusiva: Pioneer DVR-K06 Q609 su sr0, TUR sense 3A con vassoio aperto,
INQUIRY valido; dopo inserimento manuale TUR prima `becoming ready`, poi
GOOD, `disc-ok/audio`. Nessun load/eject implicito. L'app ha trattenuto il
disco e mostrato TOC 14 tracce. L'utente ha selezionato la traccia 03:
`CD_PLAY` nel log, ma musica udibile solo a tratti. Stop con `CD_CLEANUP
safe=1`, disco trattenuto; MMC post Stop ancora `disc-ok/audio`. Anche la
traccia 01 e stata selezionata prima dello stop app, senza qualifica audio.
Il disco e stato espulso durante il POR di rollback secondo l'utente.
Nessun errore SCSI post TOC osservato nel log; causa di lettura/PCM/drive
aperta, non attribuita al decoder. Questo FAIL non dimostra ancora una
regressione del percorso gia riuscito: la qualifica RAM di 180 s riguardava
MATSHITA UJ-85JS, mentre scroll7 sulla nuova unita ha confermato le tracce
1 e 4 senza una misura lunga della traccia 03. Il confronto dei sorgenti
scroll7/correttivo mostra invariati il ciclo `CDROMREADAUDIO`/`pcm_writei`,
formato e route speaker; il correttivo cambia polling a disco assente e
ownership dello scanner FM. Il log non registra tempi delle singole letture,
riempimento PCM o underrun. Prossimo test: misurare questi valori durante
play intermittente, con disco noto e proprieta esclusiva, poi ripetere
stessa traccia/durata sul boot scroll7 conservato per un confronto diretto.
[Cattura e rollback](application.md#correttivo-r07-live-30-ottobre-2026-rollback-dopo-fail-cd).

## Correttivo offline successivo al live R07

Nel log live polling ogni circa 3 s con `CD_ACTION command=9` e DVD power
1/0; il sorgente spegneva il drive ad ogni TOC assente. Corretto mantenendo
alimentazione e fd fra poll assenti; errore reale conserva chiusura e eject
indipendente dal TOC. PASS host, errore EIO/eject, transizioni CD/Web/CD.
Diagnostica `optical-control mmc` aggiunge TUR/INQUIRY e autosense, status
SCSI/host/driver, senza load/eject automatici; fault host e ARM/QEMU PASS.
La causa dell'espulsione fisica resta BLOCCATO da prova live con drive/disco,
alimentazione stabile e risposta MMC; non attribuita al decoder.
Ritenzione/TOC/tracce/play/pausa/seek/Stop/eject e cambio sorgente NON ESEGUITO
sul nuovo [bundle](application.md#bundle-correttivo-successivo-al-live-del-29-ottobre-solo-offline).

## Prototype 1 R07 live, 29 ottobre 2026

Sulla nuova radio il CD audio inserito viene espulso subito. L'app riporta
`CD_TOC_FAILED phase=drive_status status=2 errno=0`: nessun TOC o audio
validato; tracce, pausa, seek e CD->BT restano bloccati. Stop app RC0 e DVD
power riportato Off. Prossimo discriminante: disco e drive noti funzionanti,
stato vassoio e risposta MMC/SCSI prima del TOC, distinguendo meccanica,
Linux e app. Cattura `firmware/evidence/serial/r07-prototype1-live-20261029/`.

Fase corrente offline. Le prove sotto appartengono alle unita e agli artefatti
indicati, non qualificano automaticamente il refactoring. Prima di una riprova
seguire il [contratto comune](README.md#contratto-comune), identificare target,
artefatto e recupero; nessuna operazione live e autorizzata da questo documento.

## Stato corrente e regressione

Scroll7 nuova radio: TOC 14 tracce, ascolto tracce 1 e 4, cambio traccia e
`CD_EJECT ok=1` con espulsione fisica. TOC fallisce a vassoio vuoto con
`drive_status=2`, come atteso. Ripetizione dopo POR ancora aperta.
Ripartire da ram11l: identita e TOC, WAV RAM/export con ascolto PC, dry-run,
poi speaker ai livelli qualificati. Non riprendere il byte-swap errato ram11k.
Sorgenti e catture in [storage](storage.md); DVD dati/video e masterizzazione
non hanno un percorso live qualificato. F09 pianifica i primi due.

## Stato qualificato lettore ottico

Il percorso CD audio del lettore interno e verificato live da cold boot RAM:

```text
J8 -> USB2514B U13 downstream 1 -> bridge Initio 13fd:1140
   -> MATSHITA DVD-RAM UJ-85JS FWR7 -> /dev/sr0
   -> CDROMREADAUDIO S16_LE 44,1 kHz stereo
   -> TinyALSA card 0/device 0 -> MAX98089
   -> TPA3116D2 -> speaker interni L/R
```

Sono verificati enumerazione, identita USB/SCSI, inserimento del CD, stato
media, TOC, lettura dei settori CD-DA, espulsione software, reinserimento,
estrazione WAV sul PC e riproduzione riconoscibile su entrambi gli speaker.
Il cleanup finale ha spento drive e audio, fermato entrambi i controller USB e
chiuso con nessun mount eMMC e `tainted=0`.

`DVD-RAM` e le capability MMC identificano l'unita come lettore/masterizzatore,
ma non sostituiscono una prova funzionale: lettura DVD dati, scrittura CD/DVD e
DVD-Video restano non verificate.

## Identita e autorita delle fonti

Tenere distinti i quattro livelli:

- progetto elettrico: i.MX6 USB HOST -> U13 -> downstream 1 -> J8;
- componente previsto dalla BOM: `CyberNova rwDVD-drive`, unita CD-RW/DVD-RW
  slim slot-loading USB; non e un modello commerciale univoco;
- unita osservata: bridge USB `13fd:1140`, manufacturer `Initio`, product
  `UJ-85JS FWR708/01/06FWR7`, seriale non discriminante
  `0000000000000000`;
- target SCSI/MMC osservato: `MATSHITA DVD-RAM UJ-85JS`, revisione `FWR7`.

I nodi osservati sono `/dev/sr0` e un nodo generic SCSI. Il numero `sgN` non e
stabile: con il card reader enumerato prima, l'ottico e `/dev/sg1` e il card
reader `/dev/sg0`. L'implementazione deve individuare il drive da `/dev/sr0`,
sysfs e identita USB/SCSI, non assumere `/dev/sg0`.

Il daemon originale `oceanus` cita `/dev/block/sr0`, libcdio e comandi Linux
CD-ROM/MMC, ma non contiene VID/PID o un'identita del drive. E una descrizione
firmware storica, non prova dell'unita osservata.

## Contratto hardware e Device Tree

La sequenza che rende visibili i due hub USB2514B e:

1. `GPIO4_IO28`/`1V8_EN` alto: abilita il TPS62260 e la rail core/PLL `1V8`
   condivisa da U13 e U19;
2. attendere la stabilizzazione della rail;
3. rilasciare RESET_N U13 su `GPIO6_IO08` e RESET_N U19 su `GPIO5_IO08`;
4. abilitare i controller ChipIdea/EHCI;
5. mantenere `GPIO2_IO06`/`DVD_EN` basso fino al probe esplicito del drive;
6. portare `DVD_EN` alto per alimentare il ramo J8.

`GPIO1_IO28` controlla la rail comune `5V_USB`. Il DT validato modella `1V8`
come regolatore fixed e i due RESET_N come supply dei controller, con dipendenza
dalla rail `1V8`. I mux rescue di `USB_OTG_ID`, `USB_OTG_PWR`, RESET_N e
`DVD_EN` sono preservati. Il kernel contiene USB host/storage, SCSI CD-ROM/SG,
ISO9660 e UDF built-in; non serve un driver vendor.

Restano invariati gli obblighi della golden baseline: UART5/T4B in PIO senza
`dmas`/`dma-names`, `CONFIG_COMPAT_32BIT_TIME=y`, patch TinyALSA `SYNC_PTR` e
nessuna attivazione automatica di radio o amplificatore.

## Contratto CD-DA congelato

- `CDROMREADAUDIO` legge settori da 2352 byte;
- il flusso CD-DA e signed 16-bit little-endian, stereo, 44.100 Hz;
- non scambiare le coppie di byte: il byte-swap di ram11k produceva statico
  forte e nessuna musica riconoscibile;
- scrivere 588 frame stereo per settore direttamente con `pcm_writei()` su
  card 0/device 0, formato `PCM_FORMAT_S16_LE`;
- verificare numero esatto di frame e durata reale; non usare `tinyplay` per
  questo percorso, perche nella build provata terminava con zero scritture;
- per la prova qualificata speaker usare route DAC L/R, speaker interni con
  relay L/R a zero, volume MAX98089 `6/31` e attenuazione digitale di 12 dB;
- sequenza amplificatore: volume/route controllati -> power -> 2 s -> fault
  rilasciato -> 1 s -> unmute; cleanup nell'ordine inverso tramite trap.

Il volume 6/31 e l'attenuazione di 12 dB sono il profilo sicuro verificato per
il CD. Non modificano la baseline generale FM/audio, che mantiene i propri
livelli qualificati.

## Artefatto live ram11l

Directory locale esclusa da Git:
`firmware/ram-test-6.18/artifacts-ram11l-optical-safe-cdda/`.

| Artefatto | Byte | Dimensione bootz | CRC32 U-Boot | SHA-256 |
| --- | ---: | --- | --- | --- |
| zImage | 4.225.752 | `0x00407ad8` | `d3c968e3` | `ed3f172bf80b14ca72bd7fcaa258401b041abd782b473473347f707097ab9f94` |
| initramfs | 5.930.569 | `0x005a7e49` | `47540792` | `be88c6ca0b59ff832319eba9cb928b5d98a8774e9148f04f86b8d09910363be3` |
| DTB | 37.463 | `0x00009257` | `6cd8161d` | `60b7ca187993d73a4390cb6ac9ec925baa54d4cedf7a962a2a539f972115feee` |
| kernel config | 88.902 | - | `1c84c156` | `ba861756624b483f5e24f798615cef4905116c91d9bc8d1aade3343d06ab49ba` |

Boot verificato:

```text
setenv bootargs 'console=ttymxc3,115200n8 earlycon rdinit=/init'
bootz 0x12000000 0x12c00000:0x005a7e49 0x18000000
```

## Evidenza live del 24 settembre 2026

Da `POR`, dopo i tre CRC corretti:

- entrambi gli hub `0424:2514` enumerano con quattro porte;
- il bridge su J8 e `13fd:1140`, il target e `MATSHITA DVD-RAM UJ-85JS FWR7`;
- il CD inserito e riportato `disc-ok` e `audio`; nessuna eMMC e montata;
- Test 1: due secondi della traccia 2 sono stati estratti in un WAV stereo
  44,1 kHz/S16_LE da 352.844 byte, SHA-256
  `e9ee9170f880f3c638a38dee42bdcd598c2c97d626a57edd870e996b619668e5`;
  entrambi i canali contengono segnale e l'utente ha riconosciuto la musica sul
  PC, senza statico;
- Test 2: route CD -> TinyALSA -> MAX98089 verificata con amplificatore spento;
  il retry a disco in rotazione ha scritto 225 settori in 3,027 s;
- Test 3: 750 settori della traccia 2 sono stati riprodotti in 10,027 s con
  volume 6/31 e attenuazione di 12 dB; l'utente ha confermato musica corretta da
  entrambi gli speaker interni;
- dopo il trap: Speaker Volume 0/0, switch e route Off, nessun processo audio,
  nessun mount e `tainted=0`;
- cleanup modulo: `DVD_EN=0`, `5V_USB=0`, rail `1V8` e RESET_N U13/U19
  disabilitati, controller rimossi, `usb_devices=0`, `tainted=0`.

Il primo Test 2 aveva scritto tutti i frame ma misurato 6,547 s includendo lo
spin-up del disco; ha fallito chiuso, senza creare il gate e senza accendere
l'amplificatore. Il sorgente successivo alla prova prelegge un settore prima di
cronometrare il PCM. Durante il primo export seriale, il messaggio kernel
`random: crng init done` si e inserito nel Base64: il file PC e stato accettato
solo dopo verifica byte/SHA-256. Il sorgente successivo abbassa temporaneamente
il console loglevel durante il payload. Queste due correzioni riguardano il
harness e richiedono una normale regressione al prossimo cold boot; non cambiano
i byte PCM, il routing o il profilo audio qualificato live.

## Procedura minima ripetibile

Con cattura COM8 attiva e amplificatore inizialmente spento:

1. verificare POR, CRC, boot RAM, hub, identita, `/dev/sr0`, media e
   `tainted=0` con `optical-probe.sh`;
2. esportare una clip con `cd-audio-export.sh`/operazione host `capture-cdda` e
   approvarla con `cd-audio-approve.sh` solo dopo ascolto sul PC;
3. eseguire `cd-audio-dry-run.sh /dev/sr0 2 3`; l'amplificatore deve restare
   power-off/fault-safe/muted e il marker nasce soltanto su successo;
4. eseguire `cd-audio-play.sh /dev/sr0 2 10`; il tool impone volume 6/31,
   attenuazione di 12 dB, massimo 20 secondi e cleanup automatico;
5. verificare mixer a zero, nessun processo residuo, nessun mount e
   `tainted=0`;
6. chiudere con `optical-cleanup.sh` e richiedere `usb_devices=0`, rail/reset
   disabilitati e `tainted=0`.

I marker sotto `/run` sono effimeri e impediscono il playback se export host,
approvazione d'ascolto o dry-run non sono riusciti nella stessa sessione.

## Ripresa CD e manopola

Il 29 settembre 2026, nello stesso boot RAM della
[ripresa FM](fm.md#riprese-fm-e-controllo-volume),
il drive collegato e stato identificato come Initio `13fd:1140` e MATSHITA
UJ-85JS su `/dev/sr0`; il disco inserito era CD audio. La traccia 2 ha superato
il controllo TOC per 180 s. L'export di 2 s su PC ha SHA-256
`e9ee9170f880f3c638a38dee42bdcd598c2c97d626a57edd870e996b619668e5`,
identico alla clip riconosciuta all'ascolto nel collaudo precedente. Dry-run da
225 settori in 2,967 s con amplificatore spento; 750 settori in 9,977 s sono
stati uditi su entrambi gli speaker a 6/31. L'utente ha scelto 12/31 dopo
brevi prove a 9/31 e 12/31, mantenendo attenuazione PCM di 12 dB.

La ripresa CD da 180 s a 12/31 ha scritto 13.500 settori in 179,984 s,
`CD_VIDEO_180_RC=0`; l'utente ha confermato musica corretta. Dopo cleanup e
rebind controllato dei due controller USB, un secondo export identico e un
dry-run hanno preceduto il test manopola CD. Per 45 s la traccia 2 e stata
riprodotta con volume iniziale 12/31: la manopola ha regolato 12 -> 1 -> 31
-> 7, con durata PCM 44,978 s, esito 0 e nessuna distorsione percepita
dall'utente anche al massimo. Il cleanup finale: volume 0/0, amp spento,
`DVD_EN=0`, `5V_USB=0`, `usb_devices=0`, nessun mount eMMC, `tainted=0`.

Il percorso mantenuto usa `cd-audio-play.sh /dev/sr0 2 10 12` per una clip
breve, oppure `KNOB_BIN=speaker-knob cd-audio-play.sh /dev/sr0 2 45 12` per
la prova interattiva; 180 s sono ammessi dopo il gate export/approvazione e
dry-run della stessa sessione. Il quarto argomento imposta il volume iniziale,
mentre la manopola lo cambia in entrambe le direzioni entro 0..31.
La candidata integrata `artifacts-ram11l-video-knob` e descritta nel documento
FM: i sorgenti e il controllo live in `/tmp` sono verificati, il boot del nuovo
initramfs integrato resta da ripetere.

