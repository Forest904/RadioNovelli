# microSD

Audio e rimozione provati su build precedenti. Ripetere con video e delimitare il caso zero-frame.

## Prova video al banco del 4 dicembre 2026

Con `local-video-1` la scheda exFAT è stata montata in sola lettura
anche a livello di block device e l'indice ha trovato 63 elementi.
Al primo tentativo sulla clip l'app ha registrato `SD_PROGRESS_TIMEOUT`
dopo 15 secondi, `ready=0`, senza PCM in coda, e ha rilasciato le
risorse. Al secondo tentativo sulla stessa voce era visibile mpv
con uscita DRM, lo stato è passato a riproduzione e il rilascio
successivo ha restituito `SD_AUDIO_CLEANUP safe=1 failed=0 end=0`.
Dal pannello l'utente ha riferito «Errore riproduzione video» per
`Half Baked 1998.mkv` e circa 8 fps per il film MP4 *Dumb and Dumber*,
con immagine nitida, audio sincronizzato e Stop con ritorno all'elenco.
Gli 8 fps sono una stima visiva. La lettura delle intestazioni in RO
ha identificato HEVC Main 1920×1040 nel MKV e H.264 1920×1080 nel
MP4, entrambi a 24000/1001 fps. Il log del bundle registra un timeout
a 15 s prima di `file-loaded`, senza identificare il punto interno al
decoder.

Il candidato diagnostico registra nel log RAM formato, codec,
dimensioni, fps nominali, decoder hardware, posizione, frame scartati
e ragione di chiusura. ARM/QEMU ha riprodotto H.264/AAC in MP4 e MKV
sintetici e registrato l'errore per un MKV corrotto. Una clip sintetica
HEVC/AAC 1920×1040 è arrivata a EOF con le uscite simulate. La build
diagnostica ARM è riuscita. Sul pannello, confrontare l'MP4 provato con
un H.264 720p e riprovare il MKV esatto, correlando l'avvio con i
contatori di mpv.
[Slot e geometria](application.md#migrazione-p10-da-25-gib-sulla-radio).

### Misura della decodifica prima della release OTA

Sullo stesso slot, mpv ARM ha decodificato i primi 120 frame dei file
originali da microSD in sola lettura, con uscita video `null`, audio
disabilitato e sincronizzazione in tempo reale disattivata. Il tempo
include l'apertura del file. I valori misurano il percorso fino al
decoder e non sono frame presentati sul pannello.

| Sorgente | Thread automatici | 2 thread | 4 thread |
| --- | ---: | ---: | ---: |
| `Half Baked 1998.mkv`, HEVC 1920×1040 | 5,91 fps | 6,15 fps | 6,27 fps |
| `Dumb and Dumber.mp4`, H.264 1920×1080 | 8,08 fps | 8,25 fps | 8,13 fps |

Sul film H.264 il profilo `fast` a due thread ha ottenuto 7,98 fps
con filtro predefinito, 8,10 fps con `nonref` e 10,01 fps disattivando
il filtro su tutti i frame. Quest'ultimo profilo resta sotto la soglia
di 21,6 fps. La clip H.264 720p sintetica letta da RAM ha raggiunto
11,74 fps con thread automatici. I dispositivi V4L2 enumerati dal boot
corrente espongono solo cattura.

La modifica offline distingue `file-loaded` dalla prima notifica
`playback-restart`. L'avvio si considera completato alla seconda.
Il timeout di inattività si rinnova alle tappe di apertura e
configurazione video, con un limite complessivo di 30 secondi su SD.
Chiudere dopo la sola apertura viene classificato come errore di
riproduzione. Il nuovo ELF non è ancora stato collaudato sul pannello.

Evidenze seriali sotto `RADIONOVELLI_BUILD_ROOT/serial-storage25-20261204.FX82bv/linux/`,
con marker `VIDEO_DECODE_BENCH` e `BENCH_FAST_DONE`.

## Correttivo video offline del 3 dicembre 2026

Il candidato `local-video-1` abbina l'app corrente al runtime ARM con mpv.
Il worker distingue «Player video non disponibile» da «Errore riproduzione
video». L'elenco della scheda e la selezione dei brani restano accessibili.
Con l'ELF ARM in QEMU e il runtime assente, il figlio ha restituito
`LOCAL_VIDEO_FAIL phase=runtime` e codice 200.

Il simulatore ha verificato il messaggio e l'accesso all'elenco. Il runtime
ARM in QEMU ha riprodotto H.264/AAC e MPEG-2, con controlli IPC, seek e PCM,
e ha rifiutato il file corrotto. Il contratto host ha verificato la
distinzione tra gli errori, il rilascio del lease e la rimozione durante
la riproduzione. Sul pannello restano da verificare sincronismo, controlli,
rimozione, reinserimento e ritorno a FM.
[Candidato e gate](application.md#correttivo-video-locale-del-3-dicembre-2026).

## Nuova app, 1 dicembre 2026

Con ELF `8a2e84b7...` la scansione exFAT RO ha contato 63 elementi:
l'utente vede ora i video, ma l'apertura fallisce. Il runtime montato
SHA-256 `7687a1f2...` non contiene `/opt/player` ne `mpv` sotto
`/opt/radio4g-browser`; serve un pacchetto sistema abbinato per il video.
Il candidato CSS storico ha runtime SHA-256 `dfa64c76...`, ma app non
allineata all'ELF corrente; nessun cambio slot e stato eseguito.

Il CBR 44,1 kHz verso Bluetooth non termina piu con errore, ma presenta
pause periodiche di circa un secondo, confermate da `underrun` BlueALSA.
Verso speaker `pcm_writei` ha restituito `EPIPE` e il pannello ha mostrato
"Errore file / microSD"; `SD_AUDIO_CLEANUP safe=1`. Il decoder isolato
sulla radio produce tutti i 1.440.000 frame in 2,03 s. La correzione offline
accumula un secondo di PCM prima dell'uscita e recupera `EPIPE`; gate R07
PASS e nuova app `8cbedb59...` installata. Nel ricollaudo il CBR raggiunge
`SD_DECODE_END ok=1 frames=1440000` e non mostra piu l'errore file, ma
presenta pause udibili e numerosi `WEB_PCM_UNDERRUN_RECOVER`: difetto
ancora aperto. VBR 48 kHz e Stop riusciti, `SD_AUDIO_CLEANUP safe=1 failed=0`.
Prossima prova: tracciare tempi e stato del sink ALSA attorno al primo
`EPIPE`, confrontando la cadenza dei pacchetti decodificati con il consumo
PCM; correggere la causa prima di un altro update. Il TinyALSA usato dal
builder, in `tinyalsa/src/pcm.c`, con `PCM_NORESTART` restituisce `EPIPE`
senza riavvio interno; `web_pcm_write` chiama `pcm_prepare`, ma il log live
mostra che le scritture successive possono ancora fallire ripetutamente.
Occorre misurare stato PCM e disponibilita dei frame prima di scegliere
un nuovo recupero; il solo `pcm_prepare` non ha qualificato la riproduzione.

## Collaudo sulla nuova radio, 30 novembre 2026

Baseline `connected-7` (`99d082e8...`), scheda exFAT 64 GB RO. La scansione
mostra 54 file audio; i video presenti nella scheda non compaiono nella UI
di questa build. `01-WAV-30s.wav` e udibile. Il file corrotto termina con
`SD_DECODE_END ok=0 frames=0` e cleanup sicuro. `02-MP3-CBR-30s.mp3`, SHA
`bdfe5a62e2838d2f1e2e070d41f6f58f0c0f30bec9a71b972ddb3c3dd2c9fdb1`
concorde con il manifesto sulla scheda, e un secondo MP3 VBR 44,1 kHz
terminano dopo pochi secondi con «Errore file / microSD». Il decoder
isolato dell'app produce invece 1.440.000 frame e `ok=1` dal CBR: occorre
discriminare l'errore nel percorso PCM/sessione. Il VBR 48 kHz si riproduce
e Stop funziona. Cattura COM8:
`firmware/evidence/serial/media-audio-20261130-raw.log` e log UI
`/run/radio4g-ui.log` sulla radio. Il candidato con indice misto e video
resta solo offline; richiede app/runtime compatibili prima del collaudo.
Rimozione durante il WAV: audio interrotto, `SD_INDEX state=3` e
`SD_AUDIO_CLEANUP safe=1`; reinserimento con mount exFAT RO, nuova scansione
di 54 file e stesso WAV di nuovo udibile secondo l'utente.
`03-MP3-VBR-30s.mp3` nelle Beats Fit Pro: audio Bluetooth udibile, speaker
silenziosi, volume, mute, EQ e Stop riusciti secondo l'utente. Questa prova
e un controllo dell'uscita A2DP sulla build `connected-7`.

## Video locale, candidato offline

La scansione conserva percorso e tipo di ogni file. WAV e MP3 condividono la
playlist audio. Selezionando MP4, M4V, MKV, AVI, MOV, WebM, MPG, MPEG o VOB si
apre una sessione video singola. La verifica del codec avviene all'apertura.
Il descrittore in sola lettura e la generazione del catalogo legano la sessione
alla scheda selezionata. Un tocco mostra i controlli e la posizione del film.
Stop e Indietro restituiscono la lista alla posizione precedente. Il simulatore
verifica anche lo scroll con il catalogo occupato.

Per il collaudo sul pannello usare una clip H.264/AAC e scorrere una cartella
con nomi lunghi e accentati. Verificare sincronismo, rimozione a film in pausa,
ritorno alla lista e successivo ascolto FM. Le due righe segnalate dall'utente
richiedono il confronto con i nomi originali.

## Prototype 1 R07 live, 29 ottobre 2026

microSD exFAT 64 GB montata RO con block RO, indice di 54 file. Utente conferma
WAV/MP3 udibili, pausa/ripresa, seek, Stop e rimozione/reinserimento. Log
selezionato conferma WAV PCM S16LE 48 kHz, seek e cleanup audio/storage sicuro;
non identifica separatamente il file MP3 provato. Il vecchio caso zero-frame
non e stato riprodotto: prima di intervenire sul decoder rilevare formato e
byte del file specifico. Cattura `r07-prototype1-live-20261029`.

## Stato corrente e regressione

Scroll7 nuova radio: exFAT RO, 54 file, WAV e un MP3 di 30 s udibili, Stop
sicuro. Un altro item ha zero frame: identificarne formato e dati prima di
attribuire il difetto al decoder. Seek/rimozione restano aperti.
In caso di bug ripartire da ram12: identita reader/topologia, block RO,
doppia lettura SHA, export e ascolto PC; solo dopo riprovare indice e player.
Per alimentazione e cleanup condivisi vedere [USB e hub](usb.md).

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

## Riesame item=3 offline, 6 novembre 2026

La cattura `2026-10-20-scroll7-2gib-boot/readable.log`, righe 3988-3994,
mostra 54 elementi, item=2 MP3 48 kHz/30 s riuscito e item=3 a zero frame.
Non contiene path, formato o hash dell'item=3; la ripetizione delle righe
4003-4008 non aggiunge identita. Non e possibile attribuire il difetto al
decoder o identificare i byte del file da questa cattura. Requisito aperto:
recuperare il file/index storico o mantenere esplicito il limite nella qualifica APP-04.

Il 18 ottobre la lettura exFAT RO e il WAV a 48 kHz erano riusciti.
Il correttivo repair5 ha esteso la validazione delle preferenze a
`music_tab=4` con rilettura da nuovo processo e prova di corruzione.

## Strumenti e catture ram12

In `tools/ram-test-6.18/storage-media/`:

- `block-readonly.c`: impone e verifica il flag kernel read-only;
- `microsd-probe.sh`: identita, topologia e metadati senza mount;
- `microsd-read-test.sh`: mount restrittivo, doppio SHA-256 e smontaggio;
- `microsd-cleanup.sh`: cleanup storage/USB e verifica finale;

- `firmware/evidence/serial/2026-09-24T-module4-ram12-microsd-readonly-coldboot/`:
  cold boot RAM, reader assente/presente, lettura exFAT e doppio hash;
- `firmware/evidence/serial/2026-09-24T-module4-ram12-microsd-readonly/`:
  trasferimento seriale, WAV PC, cleanup e secondo POR interrotto in U-Boot;
  include `MANIFEST.sha256`.
