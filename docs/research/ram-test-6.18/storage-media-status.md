# Modulo 4: microSD J7 e lettore ottico J8

## Base persistente e integrazione applicativa

U26/U28a sono concluse: Linux 6.18 e UI si avviano da eMMC p10, con
aggiornamento separato della sola app e rollback. Layout, identificazione
e recupero restano nel [piano UI](prototype_ui.md#prossima-milestone-linux-su-emmc-e-aggiornamento-separato-dellapp).
Questa nota corregge il vecchio stato prospettico; le procedure microSD/CD
sotto restano congelate e i loro divieti di mount eMMC valgono per quei test RAM.

U16/U17 CD sono concluse per v1. Il bundle applicativo **U18/U19/U20 e
preparato come aggiornamento della sola app e testato offline**, ma non
ancora installato ne collaudato sulla radio, con tre gate live distinti aperti:
su richiesta del 6 ottobre 2026 installazione e prove radio sono rinviate.
Scanner USB2244 con mount rigorosamente RO, lista ricorsiva unica,
player WAV/MP3 tramite FFmpeg e sink PCM esistente; limiti, formati,
artefatto e piano di collaudo sono nel
[documento UI](prototype_ui.md#u18-u19-e-u20-bundle-microsd-candidata-offline).
Il preflight persistente ha confermato app `070711b2...b3b0312`, p10 `ro`
e `tainted=0`, ma non enumerava il reader `0424:2240`: la sua presenza
va verificata prima del mount applicativo. Nessun update e nessun ascolto
microSD eseguiti. La successiva preparazione della cartella di campioni
sulla scheda collegata al PC e stata autorizzata espressamente; il WAV
originale e conservato e le copie sono verificate con hash. La radio
continua a non avere autorizzazione a scrivere sulla scheda.

## Stato qualificato microSD

Il lettore microSD e verificato live in sola lettura da Linux 6.18 avviato
interamente in RAM. Il percorso corretto e:

```text
J7 -> USB2244 U3 -> USB2514B U13 downstream 4
   -> 2184200.usb -> USB/SCSI removable block -> /dev/sdN
```

Nell'unita provata il disco e `/dev/sda` e la partizione e `/dev/sda1`.
Non usare `/dev/mmcblkN`: l'eMMC saldata e un dispositivo nativo USDHC3,
osservato separatamente come `/dev/mmcblk2`, e non e mai stata montata.

L'identita live del reader e Microchip `0424:2240`, `Generic Ultra Fast
Media`, seriale `000000225001`; il target SCSI e `Generic Ultra HS-COMBO
1.98`. Lo schema e la BOM associano J7 (`DM3BT-DSF-PEJS`) al bridge USB2244
e alla porta 4 di U13. Sysfs colloca il reader in
`2184200.usb/ci_hdrc.1/usb2/2-1/2-1.4`, sotto hub `0424:2514`.

J7 riceve `3V3` direttamente; il reset del bridge dipende dal ramo USB. Il
cleanup disabilita controller, reset/hub e `5V_USB`; la `3V3` dello slot resta
presente per progetto fino allo spegnimento della radio.

## Prova live microSD del 24 settembre 2026

Da POR, inizialmente senza scheda, il reader ha enumerato come disco rimovibile
`/dev/sda` con zero settori. Dopo inserimento push-push, senza riavvio:

- il kernel ha rilevato 125.042.688 settori da 512 byte, 64,0 GB/59,6 GiB,
  GPT e `/dev/sda1` `Main Data Partition`;
- il bridge ha riportato `Write Protect is on`; `BLKROSET` ha confermato
  `ro=1` sia sul disco sia sulla partizione prima di leggere metadati;
- `/dev/sda1` e exFAT, label `UBUNTU 24_0`, UUID `1C79-C6AC`;
- il mount esplicito `ro,nosuid,nodev,noexec,noatime` e stato verificato in
  `/proc/mounts`;
- il WAV presente, 40.904.354 byte, e stato letto due volte con SHA-256
  identico `7b48cb89f7ac54ccc7776b9259a186abbd1e50e8a0efdc2daf1dd36a5cd3822d`;
- 34.523.901 byte del WAV sono stati trasferiti sul PC via COM8; la copia
  normalizzata e PCM S16_LE stereo, 48 kHz, dura 179,8 s, viene decodificata
  interamente da FFmpeg ed ha SHA-256
  `2f608a322410df4b32b4bedbc07a05b958a7ac7acc88f68e58b4594bdf190173`;
- dopo smontaggio e cleanup: nessun mount `/dev/sd*` o `/dev/mmcblk*`, entrambi
  i controller USB rimossi, `5V_USB=0`, `usb_devices=0` e `tainted=0`.

Il secondo POR e stato osservato e fermato in U-Boot, ma il trasferimento del
kernel e stato interrotto su indicazione dell'utente: non e una seconda prova
Linux. La chiusura del Modulo 4 e stata accettata sulla prova funzionale, sulla
doppia lettura con hash, sul trasferimento audio e sul cleanup sopra riportati.

## Procedura microSD mantenuta

La procedura individua il reader tramite VID/PID e topologia sysfs; non assume
che il nome `/dev/sda` resti stabile:

1. eseguire `microsd-probe.sh`; deve identificare `0424:2240`, hub
   `0424:2514`, controller `2184200.usb`, un solo disco `/dev/sdN` rimovibile,
   e deve rifiutare qualsiasi mount eMMC;
2. eseguire `microsd-read-test.sh RELATIVE_FILE [EXPECTED_SHA256]`; lo script
   forza disco e partizione read-only prima dei metadati, riconosce
   FAT/exFAT/ext senza affidarsi al `blkid` ridotto della rescue, monta con
   opzioni read-only restrittive, legge e verifica due hash, poi smonta;
3. eseguire `microsd-cleanup.sh`; richiedere `NO_STORAGE_MOUNTS`, controller e
   rail USB disabilitati e `tainted=0`.

`block-readonly` implementa `BLKROSET`/`BLKROGET`. Non montare mai
`/dev/mmcblk2`, non usare auto-mount e non scrivere sulla microSD.

## Artefatto microSD ram12

Il boot live ha verificato zImage `85be501c`, initramfs `1a105df3` e DTB
`9aa4e98e` in U-Boot, quindi Linux con `rdinit=/init`. Le correzioni post-prova
alla topologia (`2184200.usb`) e al riconoscimento exFAT sono incorporate nel
manifesto locale corrente sotto
`firmware/ram-test-6.18/artifacts-ram12-microsd-readonly/` e verificate offline;
non sono state rieseguite in un secondo boot per la rinuncia esplicita sopra
registrata.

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
[ripresa FM](audio-fm-validated.md#riprese-fm-e-controllo-volume),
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

## Sorgenti mantenuti

- `block-readonly.c`: impone e verifica il flag kernel read-only;
- `microsd-probe.sh`: identita, topologia e metadati senza mount;
- `microsd-read-test.sh`: mount restrittivo, doppio SHA-256 e smontaggio;
- `microsd-cleanup.sh`: cleanup storage/USB e verifica finale;
- `optical-control.c`: status, eject e close MMC;
- `optical-probe.sh`: identita e topologia read-only;
- `cd-audio-extract.c` e `cd-audio-export.sh`: WAV RAM e trasporto seriale;
- `cd-audio-approve.sh`: gate umano dopo ascolto PC;
- `cd-audio-pcm.c`: lettura CD-DA e scrittura TinyALSA diretta;
- `cd-audio-dry-run.sh`: route con amplificatore spento;
- `cd-audio-play.sh`: playback speaker fail-closed;
- `dvd-read-test.sh`: futura lettura DVD dati, read-only;
- `optical-cleanup.sh`: stato sicuro completo.

Il vecchio `cd-audio-read.c` e stato eliminato: duplicava l'estrazione raw ed e
stato sostituito dal WAV verificabile. Gli artefatti e le catture precedenti
restano sotto `firmware/` come evidenza, non come procedura corrente.

## Estensioni fuori dal collaudo fondamentale

I percorsi microSD e CD audio richiesti sono chiusi. Restano separati, fuori
scope e non qualificati:

- lettura di un DVD dati ISO9660/UDF con `dvd-read-test.sh`;
- scrittura CD-R/RW o DVD registrabile;
- DVD-Video sul display, da tentare soltanto dopo la lettura DVD dati.

## Evidenze

- `firmware/evidence/serial/2026-09-23T-module4-ram11j-optical-1v8/`:
  enumerazione J8, inserimento/eject/reinserimento e lettura CD-DA;
- `firmware/evidence/serial/2026-09-24T-module4-ram11k-optical-direct-pcm-resume/`:
  byte-swap errato e statico forte, chiuso con power-cycle manuale;
- `firmware/evidence/serial/2026-09-24T-module4-ram11l-optical-safe-cdda-coldboot/`:
  cold boot, WAV, tre gate, playback su entrambi gli speaker e cleanup; include
  `MANIFEST.sha256` e il WAV verificato.
- `firmware/evidence/serial/2026-09-24T-module4-ram12-microsd-readonly-coldboot/`:
  cold boot RAM, reader assente/presente, lettura exFAT e doppio hash;
- `firmware/evidence/serial/2026-09-24T-module4-ram12-microsd-readonly/`:
  trasferimento seriale, WAV PC, cleanup e secondo POR interrotto in U-Boot;
  include `MANIFEST.sha256`.
