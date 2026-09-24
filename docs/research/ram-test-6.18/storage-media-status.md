# Modulo 4: lettore ottico interno J8

## Stato qualificato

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

## Sorgenti mantenuti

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

## Residuo del Modulo 4

Il percorso CD richiesto e chiuso. Restano separati e non qualificati:

- lettura di un DVD dati ISO9660/UDF con `dvd-read-test.sh`;
- scrittura CD-R/RW o DVD registrabile;
- DVD-Video sul display, da tentare soltanto dopo la lettura DVD dati;
- una regressione cold boot dei due miglioramenti post-prova del solo harness.

## Evidenze

- `firmware/evidence/serial/2026-09-23T-module4-ram11j-optical-1v8/`:
  enumerazione J8, inserimento/eject/reinserimento e lettura CD-DA;
- `firmware/evidence/serial/2026-09-24T-module4-ram11k-optical-direct-pcm-resume/`:
  byte-swap errato e statico forte, chiuso con power-cycle manuale;
- `firmware/evidence/serial/2026-09-24T-module4-ram11l-optical-safe-cdda-coldboot/`:
  cold boot, WAV, tre gate, playback su entrambi gli speaker e cleanup; include
  `MANIFEST.sha256` e il WAV verificato.
