# Audio, FM e speaker validati

## Percorso qualificato

```text
antenna -> Keystone T4B -> LOUT/ROUT -> MAX98089 INB1/INB2
        -> mixer speaker -> TPA3116D2 -> rele -> speaker L/R
```

Sono verificati da cold boot RAM:

- reset, Ready e versione T4B su UART5 PIO;
- ricerca FM con 78 risultati unici fra 87,6 e 107,4 MHz;
- RDS same-tune a 87,6 MHz: PI `0x5201`, PS `R1`, radiotext coerente;
- segnale T4B separato su INB1/INB2;
- speaker interni ed esterni L/R separati;
- cuffie L/R e percorso analogico T4B verso il jack;
- cleanup completo con `tainted=0`.

Quella baseline FM non qualificava prestazioni RF/audio assolute, DAB o
microfoni; le prove successive dei microfoni sono documentate sotto.

## Artefatto ram6b

Directory locale: `firmware/ram-test-6.18/artifacts-ram6b-time32-pio-capture/`.

| File | Byte | SHA-256 | CRC32 U-Boot |
| --- | ---: | --- | --- |
| `zImage` | 3.499.472 | `75903c4349490c027c40a47c35095f830868f6e0387ce176a4d28b3306cdc011` | `d1a63470` |
| `initramfs.cpio.gz` | 2.939.548 | `c121cee8fb706aa861a615b33149be1ff1a8b31f171f7df33ff869b401de29cc` | `8a539637` |
| `board.dtb` | 33.762 | `8206e24cb5cecdbfa97038be67d1aa87f8b05a219be83059a28998928a77e237` | `7894ba43` |
| `kernel.config` | 69.543 | `ae37d979bd610b1a14e940ed8cece243bf0e8a1a04cf0d7f6a5a3f5b084365af` | `c2f8cd8e` |

Kernel: `6.18.52-radionovelli-ram6-time32`.

## Invarianti obbligatorie

- `CONFIG_COMPAT_32BIT_TIME=y`: rende reali le attese BusyBox/musl;
- UART5 `/dev/ttymxc4`, 115200 8N1, in PIO senza `dmas` e `dma-names`;
- patch TinyALSA `SYNC_PTR` con `SNDRV_PCM_SYNC_PTR_APPL | SNDRV_PCM_SYNC_PTR_AVAIL_MIN`;
- un solo `boardctl` proprietario dei GPIO;
- DAI1/MAX98089 sulla porta fisica S2 e routing AUDMUX/SSI1 verificato.

Rimuovere una di queste condizioni invalida la baseline.

## Avvio T4B

Con amplificatore spento:

1. configurare UART5 raw 115200 8N1 senza flow control;
2. `dab_reset_n=0`, `dab_enable=0`, `dab_power=0`;
3. attendere 100 ms, poi `dab_reset_n=1` e altri 100 ms;
4. `dab_power=1`, attendere 5 secondi reali;
5. inviare `SYSTEM_Reset`, `SYSTEM_GetSysRdy`, `SYSTEM_GetMCUVersion`.

Versione osservata: MCU `0.0.8.10`. Il byte spontaneo `FE` non e un ACK e non deve essere atteso come prerequisito; correlare sempre frame, numero seriale, famiglia e messaggio.

## Controllo FM

Il framing e `FE type message serial length_hi length_lo payload... FD`. Generare i payload dall'API, senza copiare frame con numero seriale rigido.

| Operazione | Type/message | Payload |
| --- | --- | --- |
| Play FM | `01/00` | mode `01` + frequenza kHz uint32 big-endian |
| Search Forward | `01/03` | direzione `01` |
| Stop | `01/02` | vuoto |
| SetVolume | `01/22` | un byte; baseline `02` |
| stato/modo/indice | `01/10`, `01/11`, `01/12` | vuoto |
| strength/stereo | `01/15`, `01/16` | vuoto |

La ricerca corretta usa `STREAM_Search Forward`. Dopo ogni comando, interrogare `GetPlayStatus` finche termina `Searching`, poi leggere indice, strength e stereo. `DABAutoSearch` non e una ricerca FM.

Per RDS, accettare PS/radiotext soltanto con PI valido ottenuto sulla stessa sintonia; il T4B puo restituire nomi in cache.

## Routing e livelli audio

```text
T4B LOUT -> MAX98089 INB1 -> Left SPK Mixer
T4B ROUT -> MAX98089 INB2 -> Right SPK Mixer
```

Livelli per nuove prove:

- T4B volume 2;
- speaker interni raw 16/16;
- speaker esterni raw 12/31;
- cuffie raw 15/31;
- rele speaker L/R a 0 selezionano gli interni.

Non superare raw 16 sugli speaker interni senza richiesta esplicita. T4B volume 8 clippa gia all'ADC.

Sequenza amplificatore:

1. volume 0/0 e route controllate;
2. `amp_power=1`, attesa 2 s;
3. `amp_fault=0`, attesa 1 s;
4. `amp_unmute=1` soltanto nella finestra sorvegliata;
5. cleanup inverso: mute, fault sicuro, power off, volume 0/0 e route Off.

Ogni test deve avere un trap di cleanup.

## Endpoint

### Speaker interni

Sette toni fra 220 e 1760 Hz sono stati uditi separatamente a sinistra e destra. FM e tono ram10 sono stati uditi da entrambi gli speaker.

### Speaker esterni

`speaker_l=1` commuta RL2 verso J34; `speaker_r=1` commuta RL1 verso J33. Le scale separate sono state udite sul solo canale selezionato. Artefatto: `firmware/ram-test-6.18/artifacts-ram6g-audio-endpoints/`.

### Cuffie

Scale L/R e T4B analogico sono udibili. Sull'unita osservata i percorsi diretti risultano invertiti al jack: il comando fisico `left` usa PCM/right e il mixer cuffia destro; `right` usa PCM/left e il mixer sinistro. Per T4B servono anche `Left/Right HP Output Mixer Switch`.

Il contatto RN_CB termina su `JACK_SENSE_OLD`, non su `JACKSNS`; il jack detect non e qualificabile con il percorso attuale. Artefatto: `firmware/ram-test-6.18/artifacts-ram6e3-headphone-jack-final/`.

### Microfono

**J18/EXTMIC e J19/MIC2 qualificati live per voce sulla radio; pagina
Impostazioni -> Microfono collaudata nel bundle RAM r4.** Il primo
candidato r2 conteneva un controllo di routing inesistente e ha fallito
prima della cattura; r3 ha qualificato J19 e il kernel r4 ha abilitato
J18. Nessun bundle microfono e installato su eMMC. Restano aperti i lati
fisici delle capsule e la persistenza dell'archivio.

#### Schema e unita osservata

Riesaminati visivamente [RN_BOARD](<../../../hardware/10. Board/10.4 rn_board.pdf>)
rev. 04_00_04 del 17/09/2018, pp. 16 e 23, e
[RN_CB](<../../../hardware/10. Board/10.6 rn_cb.pdf>) p. 1:

| Sorgente fisica | Collegamento documentato verso U32 MAX98089 | Selezione del candidato |
| --- | --- | --- |
| J18, pin 2 segnale/bias, pin 1 massa | L45/C251 -> EXTMICP pin 39; L80/C388 -> EXTMICN pin 38; R275 2,2 kohm da MICBIAS | External MIC Mux = 1, preamplificatore MIC1 |
| J19, pin 2 segnale/bias, pin 1 massa | L47/C254 -> MIC2P pin 42; L81/C390 -> MIC2N pin 43; R277 2,2 kohm da MICBIAS | External MIC Mux = 0, preamplificatore MIC2 |
| Jack J8 pin 1 | R13 -> J3 pin 2 -> J26 pin 2, rete MIC -> L42/C239 -> MIC1P pin 40; bias R644 2,2 kohm | MIC1 ordinario, solo diagnostica CLI |

J18/J19 hanno accoppiamento da 1 uF e filtri RF: **J18 e EXTMIC, non il
MIC1 ordinario del jack**. EXTMIC puo riutilizzare il preamplificatore MIC1;
questo spiega perche i nomi delle sorgenti fisiche e dei controlli ALSA non
coincidono. Il [datasheet MAX98089](https://www.analog.com/media/en/technical-documentation/data-sheets/max98089.pdf),
tabella 3, descrive EXTMIC[1:0], richiede INAEN disabilitato e distingue i
microfoni analogici dai digitali. MICBIAS nominale e 2,2 V: non e una misura
sulla radio. Non dedurre bias effettivo o integrita del cablaggio da un ACK I2C.

L'utente riferisce revisione 4 e ha osservato **J18 e J19 entrambi popolati,
con due microfoni distinti ai lati della radio**. Modello, orientamento e
associazione lato/connettore restano ignoti. Non sono disponibili multimetro,
capsula nota o accessorio jack; il prossimo test usa le capsule esistenti.
Una capsula analogica non si enumera come una periferica USB: ALSA enumera
il codec. L'identificazione delle due capsule richiede una risposta acustica
selettiva, non solo probe, registri o PCM non vuoto. Il comando Android vendor
`SetMic` non e un prerequisito dimostrato del percorso Linux ALSA.

#### Evidenza precedente e analisi offline

Lo [script storico](../../../tools/ram-test-6.18/audio-fm/microphone-test.sh)
provava MIC2 a 48 kHz, stereo S16_LE, boost 0, PGA raw 20; il preroll era
chiuso e riaperto prima dell'acquisizione. Rimane invariato. Riesaminati gli
artefatti `firmware/ram-test-6.18/artifacts-ram6f-microphone/` (quattro hash
del manifesto verificati) e le catture
`firmware/evidence/serial/2026-09-22T-microphone-bringup/` e
`2026-09-22T-microphone-pc-playback-reconnect/`.

Il WAV storico `microphone.wav` ha SHA-256
`774a5b91fb2c4c8ac9eaf0e6768aa33b5acae008f05630bca66c0925ab32ee97`,
385024 frame, 8,021333 s. Analisi signed 16 bit: offset L/R circa
-4000/-4012, RMS AC 1789/1780, picchi 13752/13715; campioni negativi salvo
due zeri, nessuna saturazione, correlazione 0,99999943. L'anomalia richiede
discriminazione fra ingresso, bias, routing e formato; non prova quale sia
la causa e non dimostra voce. I derivati senza offset in
`firmware/microphone-research/historical-analysis/` sono **solo analizzati,
non ascoltati** in questa fase. Hash delle fonti consultate in
`firmware/microphone-research/input-audit.json`.

#### Candidato riproducibile e limiti

Sorgenti in [microphone/](../../../tools/prototype-ui/microphone/), pagina
[microphone_view.c](../../../tools/prototype-ui/ui/microphone_view.c).
Build offline da WSL, con le dipendenze della baseline gia predisposte:

```sh
bash tools/prototype-ui/microphone/build-bundle.sh \
  /mnt/c/Users/lucap/Documents/RadioNovelli/firmware/ui-prototype/microphone-bundle-r2
```

L'output deve essere nuovo; per ripetere scegliere un'altra directory.
Due build ARM confrontate byte per byte, suite host, API ARM sotto QEMU,
render UI simulati e round-trip dell'esportazione sono verifiche offline;
gli I/O del test hardware sono sostituiti da stub, non una radio simulata
qualificata. I manifesti SHA-256/CRC e `preservation.json` accompagnano il
bundle. Kernel, DTB, init e helper camera/Bluetooth della baseline Camera
r16 C1 restano identici; nell'initramfs cambia la UI e si aggiungono i tool
microfono. `app/` contiene i binari per una futura installazione separata,
senza installatore automatico. `boot-ram.txt` contiene solo boot transitorio.

Esito del candidato r2: **46/46 test host passati**, UI/CLI ARM e pacchetti
identici nelle due build; manifesti, CRC, parser e rifiuto di hash errato
passati. Render della pagina esaminati, nessun audio acquisito o ascoltato.
Log in `firmware/ui-prototype/microphone-bundle-r2/`.
SHA-256 di `bundle.tar.gz`:
`de3976982ffd3fdd180d5f75b17a5050290362738f9026c4261a4633a17cd95f`.
Initramfs: 18636309 byte, CRC32 `e5e36506`; kernel `ee10e708`, DTB
`aa56399d`. I 18 file sorgente/evidenza censiti nell'audit sono invariati.

La pagina offre J18 isolato, J19 isolato e **J18 sul canale sinistro / J19
sul destro** (canali WAV, non lati fisici accertati). Cattura 10 s a 48 kHz
stereo S16_LE dopo 1 s di assestamento sullo stesso PCM; mostra picco,
offset e saturazione. PGA raw 20 (+9 dB), boost selezionabile 0/+20 dB;
filtro DC disattivato oppure AVFLT=5 in modalita Music, ripristinata alla
fine. Non chiamare questo filtro "200 Hz": la tabella 14 del datasheet
distingue Music da Voice. Registri di mux, ingresso analogico, INAEN,
bypass e AGC sono controllati/loggati; incompatibilita blocca il test.

Archivio massimo 24 WAV, hash integrale controllato prima dell'ascolto;
nessuna sovrascrittura automatica. Nel collaudo tutto e in RAM
(`/tmp/radio4g-microphone`, circa 46 MB a pieno archivio). La modalita UI
persistente dispone del percorso `/persist/radio4g-data/microphone-v1`
attraverso il gestore mount/sync/ro esistente, **non collaudato qui**.
File incompleti o con hash errato vengono esclusi e bloccano nuove catture.
La radio FM viene fermata prima della cattura; non riparte automaticamente.
Camera, scansione FM e microfono sono mutuamente esclusivi: integrazione
audio/video e sincronizzazione futura non sono implementate.

Stop, uscita dalla pagina e spegnimento richiedono cancellazione/cleanup;
un cleanup non confermato blocca nuove operazioni audio. Playback sugli
speaker con offset medio rimosso, guadagno digitale 1, volume limitato a
raw 16, switch spento a volume zero. Il WAV originale rimane invariato.
Durante la cattura amplificatore spento; alla fine route ADC/output,
MICBIAS e preamplificatori devono risultare spenti, tuner fermo, GPIO
sicuri e `tainted=0`. Questi sono controlli implementati, non esiti live.

#### Collaudo minimo successivo

1. Prima di COM8 verificare processi Plink/PuTTY/seriale e stato reale della
   radio. Per POR preparare **una sola sessione** con cattura e arresto
   autoboot armati, poi chiedere l'accensione. Verificare identita/CRC dei
   tre file RAM secondo `boot-ram.txt`; niente `saveenv`, installazione o
   mount eMMC. Avviare `radio4g-microphone-lab 600` dopo il boot RAM.
2. Aprire Impostazioni -> Microfono, selezionare duale, boost 0, filtro
   spento. Dopo l'assestamento: 2 s silenzio, frase "lato A, uno due tre"
   vicino al primo microfono, poi "lato B, quattro cinque sei" vicino
   all'altro. Annotare i lati effettivi senza dedurre J18/J19 prima della
   misura. Ripetere J18 e J19 isolati. Ogni campione deve mostrare la
   temporizzazione parlato/silenzio e una risposta selettiva coerente.
3. Se il livello e insufficiente, ripetere lo stesso stimolo con boost
   +20 dB; se offset anomalo, confronto A/B col filtro DC. Non cambiare
   insieme gain, routing e filtro. Confrontare registri, RMS AC, offset,
   clipping, correlazione e forma signed del campione. Mancanza di risposta
   lascia aperti bias/capsula/cablaggio; il software non li misura da solo.
4. Uscire dalla UI attendendo cleanup. Nella **stessa sessione catturata**:

   ```sh
   radio4g-microphone list
   radio4g-microphone-export m000001-s2-g0-f0.wav
   radio4g-microphone-check final
   ```

   Usare il nome effettivo, non presupporre indice/sorgente. Sul PC:

   ```sh
   python tools/prototype-ui/microphone/analyze.py RX_CAPTURE NUOVA_CARTELLA \
     --serial-name m000001-s2-g0-f0.wav
   ```

   Il parser richiede una sola esportazione completa, verifica lunghezza e
   SHA-256 dichiarati dalla radio, conserva `original.wav`, statistiche e
   derivati separati per canale senza offset. Per un WAV gia trasferito
   richiede `--sha256 HASH_TARGET`. Non normalizza e non certifica la voce.
5. L'utente ascolta originale e canali sul PC, riportando nome/hash,
   applicazione di riproduzione, frase realmente riconosciuta e lato.
   Registrare il giudizio nella cattura/evidenza locale con manifesto;
   l'ascolto PC qualifica il file, **non gli speaker della radio**.
   Separatamente provare "Ascolta sugli speaker" nella pagina, registrare
   il giudizio, Stop/uscita e controllo finale. Esportare prima del power-off.
6. Ripetere almeno una cattura per sorgente e controllare le regressioni
   FM/speaker e camera della baseline. Promuovere solo dopo voce
   riconoscibile, associazione fisica coerente, hash concordi e cleanup live.
   Se resta ambiguo, il successivo discriminante e un microfono noto
   compatibile o misura di bias/cablaggio, da concordare quando disponibile.

#### Sessione live del 11 ottobre 2026: J19 verificato, prove r4 J18 e duale

Da POR, COM8 con cattura e autoboot arrestato: il bundle r2 e stato caricato
interamente in RAM. U-Boot ha confermato CRC kernel `ee10e708`, initramfs
`e5e36506`, DTB `aa56399d`; Linux 6.18.52, codec ALSA capture/playback e
GPIO sicuri. Nessuna scrittura eMMC o `saveenv`. La UI sul display/touch
si e avviata. Il tentativo J18 dell'utente si e fermato prima del PCM:
`MIC_MISSING_CONTROL External MIC Mux`, pagina "Cleanup non confermato",
0/10 s e 0 file. `tinymix contents` live non contiene quel controllo.
La dichiarazione DAPM del mux e orfana nel driver C1; non viene esposta
come kcontrol. La foto dell'utente conferma lo stato della pagina. La prima
UI era un test di disponibilita del routing, non una cattura.

La correzione diagnostica r3, trasferita solo in `/tmp` con SHA-256 target
`b89e4132fba3d564ea7cab86edc01097f3c12ad011f42fa77e5c3c86db6d969f`,
ha isolato J19 senza il mux EXTMIC. Due catture da 10 s, 48 kHz stereo S16_LE,
filtro spento, PGA raw 20 e stesso PCM dopo 1 s di assestamento:

| WAV e SHA-256 | Boost | RMS AC L/R | Picco L/R | Esito |
| --- | ---: | ---: | ---: | --- |
| `m000001-s1-g0-f0.wav` `ce1b908ca0a20ddfbb41fb573643625c62901f79051c865f46d61dac8912aaad` | 0 dB | 75/75 | 555/578 | file valido, livello debole |
| `m000002-s1-g1-f0.wav` `e54b0a516a6627bd7e177f4951f111a8c575969f15e6ebd32a1db7d43e39034b` | +20 dB | 612/609 | 4249/4258 | voce chiara riferita dall'utente sul PC e sugli speaker della radio |

Nessuna saturazione in entrambi. I canali sono quasi identici (correlazione
0,9996 e 0,999995); sono due copie della stessa sorgente MIC2, non prova di
due capsule. L'utente ha parlato a distanza normale e giudica la seconda
cattura piu forte e riconoscibile. Entrambi i WAV sono stati esportati nella
stessa sessione seriale: lunghezza 1920044 byte e hash target/PC concordi;
originali e derivati senza offset in
`firmware/evidence/serial/2026-10-11-microphone-r2-live-transfer/`.
La riproduzione di `m000002` sugli speaker e stata completata; l'utente ha
riconosciuto chiaramente la frase. Log `MIC_CLEANUP safe=1` per le catture
e il playback, `radio4g-microphone-check final` passato con bias, route e
speaker spenti, GPIO sicuri e `tainted=0`. **J19/MIC2 e verificato su questa
unita per voce, WAV e playback; J18 resta non verificato.**

Il candidato r4 aggiunge il controllo regmap `External MIC Route` al driver
MAX98089 esistente, senza cambiare la configurazione kernel C1, il DTB o i
percorsi FM. Script riproducibili
[patch-codec.py](../../../tools/prototype-ui/microphone/patch-codec.py) e
[build-codec-kernel.sh](../../../tools/prototype-ui/microphone/build-codec-kernel.sh).
Build kernel e UI/CLI, test mirati e due build app identiche sono stati
verificati offline; `firmware/ui-prototype/microphone-bundle-r4/bundle/`
contiene manifesti e `boot-ram.txt`. Il kernel r4 ha SHA-256
`eb11745e6b52d87773d2589e029b608a4ad1c133dd9f6ba0a34200facb8773bb`,
CRC `ffde9e30`; initramfs CRC `598634bf`, DTB `aa56399d`.
Il r4 e stato caricato da un nuovo POR, sempre solo in RAM, con CRC U-Boot
kernel `ffde9e30`, initramfs `598634bf`, DTB `aa56399d`. Il controllo
`External MIC Route` appare in `tinymix` con le opzioni None/MIC1/MIC2.
Una cattura J18 isolata di 10 s, +20 dB, filtro spento ha prodotto
`m000001-s0-g1-f0.wav`, SHA-256
`1df1cfec4eab70763e66223eafb90cdc10dfaec4029979869b72ad072f78277e`;
RMS AC L/R 712/710, picchi 4242/4258, zero saturazioni. Il registro del
mux passa a `01` durante la prova e torna a `00` nel cleanup. La cattura
duale di 10 s con le stesse impostazioni ha prodotto
`m000002-s2-g1-f0.wav`, SHA-256
`21cfcfe7d72f883e7492c814e694ba97636493abfd611893da725a4e5a2a7c7c`;
RMS AC L(J18)/R(J19) 566/428, picchi 3313/2538, zero saturazioni,
correlazione 0,947. Le differenze fra i canali indicano due percorsi,
ma non identificano da sole i lati fisici o l'intelligibilita. Entrambi
i WAV sono stati esportati via COM8 e verificati contro l'hash target.
Per J18 una riga kernel `random: crng init done` si e interposta nella
codifica seriale: il log grezzo resta conservato; una copia con la sola
riga riconosciuta rimossa ha superato il controllo SHA. Gli originali e i
canali derivati senza offset sono in
`firmware/evidence/serial/2026-10-11-microphone-r2-live-transfer/`, con
`MANIFEST.sha256` verificato per 23 file. Anche la prima cattura POR
`2026-10-11-microphone-r2-live/` ha manifesto verificato (5 file).
Dopo entrambe le registrazioni `MIC_CLEANUP safe=1` e
`radio4g-microphone-check final` sono passati. La UI r4 e partita sul
display/touch (`UI_READY`); dalla pagina Microfono sono riuscite tre
registrazioni di 10 s, prima J18 a 0 dB
(`m000003-s0-g0-f0.wav`, SHA-256
`e92b3448188cf3440885de4e44fdcc674d627f8a0355e8c195b842e932a41709`)
e J19 a 0 dB (`m000004-s1-g0-f0.wav`, SHA-256
`49f3ca4799d995c1fff391c8426a702d0a79658f3a38d924b666fcaa5248fb47`).
I log mostrano tre riproduzioni dalla pagina e cleanup sicuro. L'utente
ha confermato all'ascolto voce fedele e riconoscibile da J18,
J19 e da entrambi, con differenza percepibile fra sorgente singola e
duale. Non ha ancora assegnato J18/J19 ai lati fisici. La terza
registrazione UI e `m000005-s2-g0-f0.wav`, SHA-256
`011dab4cafbd44bb1715ae329db6836078f4123823a9563f687343b726e224dc`;
anche questa e stata riprodotta con cleanup sicuro. I WAV UI sono in RAM
e non ancora esportati; gli originali CLI J18 e duale sono gia salvati
sul PC. Il riavvio software
precedente aveva dato `Reboot failed -- System halted`; l'utente ha
eseguito un ciclo di alimentazione fisico. Nessuna scrittura eMMC o
`saveenv`.

Nella stessa UI r4 l'utente ha ascoltato regolarmente FM e DAB. Il log
mostra `FM_FREQUENCY_CONFIRMED khz=87600`, `DAB_INDEX_CONFIRMED index=3`
e il successivo cleanup di tuner, amplificatore e GPIO. Il Wi-Fi si e
connesso (`WIFI_CONNECTED` con IP e DNS), ma la ricerca della stazione Web
non e terminata prima della scadenza della finestra UI di 600 s: nessun
ascolto Web e attribuito a questa sessione. La UI ha terminato con
`UI_MICROPHONE_CLEANUP confirmed=1`, `UI_AUDIO_CLEANUP release_confirmed=1`,
`FM_FAILSAFE_GPIO_SAFE` e `tainted=0`. Un controllo
`radio4g-microphone-check final` subito dopo ha tuttavia rilevato
`MIC Bias Switch: On`; il percorso FM/DAB lascia quindi il bias attivo
anche con audio e GPIO spenti. Spenti manualmente bias, Speaker Volume e
Speaker Switch via `tinymix`, il check finale e passato. Correggere il
cleanup UI/audio per ottenere lo stesso esito senza intervento manuale.
Il piccolo fix successivo in `service.c` usa i metadati dell'archivio
per etichettare correttamente la sorgente durante il playback: non era
presente nel binario r4 live; il PCM riprodotto e gli hash non cambiano.

## Stato sicuro

Verificare a fine prova:

```text
un solo boardctl e FIFO /run/board.fifo
amp_power=0 amp_fault=1 amp_unmute=0
speaker_l=0 speaker_r=0
dab_enable=0 dab_power=0 dab_reset_n=1
Speaker Volume=0/0 e route non usate Off
nessun lettore UART o processo audio residuo
nessuna eMMC montata
tainted=0
```

## Riprese FM e controllo volume

Da POR con artefatto locale `artifacts-ram11l-video180-raw11` sono passati i tre
CRC U-Boot (`d3c968e3`, `3ae76935`, `6cd8161d`) e il boot RAM. A 98,7 MHz con
speaker raw 11/11 l'utente ha sentito silenzio; anche 87,6 MHz a 11/11 era
silenziosa. Il T4B riportava `SIGNAL_STRENGTH=0` in entrambi i casi. Un tono
PCM a raw 15 ha confermato lo speaker interno. `STREAM_Search Forward`,
inviato dopo che `Play FM` era uscito da `Searching`, e stato accettato e ha
fermato l'indice a 87,9 MHz. La stessa sintonia diretta a raw 16/16 e 14/14
ha prodotto audio di stazione giudicato buono dall'utente, pur riportando
ancora strength 0. Questo valore non e quindi un gate RF affidabile in questa
sessione; l'identita della stazione a 87,9 MHz non e stata verificata.

La causa del silenzio a 98,7 e 87,6 MHz resta incerta: entrambe furono
ascoltate solo a raw 11, mentre 87,9 divenne udibile a raw 14/16. Il test
discriminante minimo, se serve quelle frequenze, e ripetere 10 s a raw 14
con lo stesso routing; non attribuire il silenzio alla RF sulla sola strength 0.

Il 29 settembre 2026 l'utente ha registrato il percorso antenna -> T4B ->
speaker a 87,9 MHz, T4B volume 2 e speaker 14/14. Lo script ha completato la
finestra di 180 s con `FM_VIDEO_PASS`/codice 0, poi mute, fault sicuro, power
off e tuner Stop/off.
Due Ctrl-C dalla console durante la finestra non l'hanno interrotta: per una
futura interruzione anticipata serve un controllo esplicito piu affidabile.

La manopola destra `rotary-right` e stata identificata su `event1` live: scatti
orari `REL_DIAL=+1`, antiorari `-1`. Il controller `speaker-knob` verifica il
nome in sysfs, modifica entrambi i canali di un raw per scatto e satura a
`0..31`; consente inversioni immediate. Sono livelli del mixer, non una scala
lineare di intensita acustica. In una finestra FM di 45 s a 87,9 MHz
ha attraversato 14 -> 0 -> livelli alti -> 2, con molte inversioni. L'utente
ha confermato volume effettivamente variabile nei due versi, senza distorsione
fastidiosa. Cleanup e codice 0.

Per ripetere da cold boot, la candidata offline
`firmware/ram-test-6.18/artifacts-ram11l-video-knob/` conserva kernel e DTB
ram11l (`d3c968e3`, `6cd8161d`) e impacchetta lo stesso controller e gli
script, con initramfs CRC `6f53afce`, byte `0x006187c0`. Richiede il normale
boot RAM e i controlli iniziali; poi `KNOB_BIN=speaker-knob fm-video-test.sh
45 87900 14` per il test breve oppure durata 180 dopo avvio del video.
Questo pacchetto integrato e verificato offline ma non ancora avviato come
unita: il test live ha usato gli stessi sorgenti trasferiti con SHA-256 in
`/tmp` nel boot della candidata precedente.

## Evidenze

- `firmware/evidence/serial/2026-09-29-video180-coldboot/`: CRC/boot, FM
  98,7/87,6 silenziose, stazione 87,9 udibile, riprese e manopola; include
  `MANIFEST.sha256` e le clip CD verificate.
- `firmware/evidence/serial/2026-09-16-lr-scale-audiofix2/`
- `firmware/evidence/serial/2026-09-17T-ram6-time32-capture/`
- `firmware/evidence/serial/2026-09-17T15-16-00-coldboot-final-radio/`
- `firmware/evidence/serial/2026-09-22T10-42-16-headphone-jack-reconnect/`
- `firmware/evidence/serial/2026-09-22T-microphone-bringup/`
- `firmware/evidence/serial/2026-09-22T-microphone-pc-playback-reconnect/`
- schema `hardware/10. Board/10.4 rn_board.pdf`, pp. 16-18 e 24
- strumenti in `tools/ram-test-6.18/audio-fm/`, con infrastruttura condivisa in `tools/ram-test-6.18/common/`
