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

Sulla nuova radio (CID `150100384753443452137d1358903400`) l'utente ha
tentato la registrazione dalla UI persistente v15, ma ha ricevuto l'errore
di identita/archivio p4 e non e stato creato un WAV. Il programma
`radio4g-microphone` nell'initramfs installato contiene ancora l'UUID p4
binario della radio precedente. Preparare la correzione insieme a Camera/UI,
poi provare registrazione, sidecar SHA-256, ascolto e riapertura dopo POR.
Le registrazioni v14/v15 descritte sotto sono della radio precedente;
[identita e piano](prototype_ui.md#nuova-radio-in-uso-dal-15-ottobre-2026).

J18/EXTMIC, J19/MIC2 e duale sono verificati per voce, registrazione e
playback dalla UI RAM r4. L'utente riconosce la voce e distingue singolo/duale;
lati fisici delle capsule non ancora associati. Nessun bundle microfono
installato su eMMC. J18 usa EXTMIC, non il MIC1 ordinario del jack.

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


#### Configurazione e artefatto qualificato

R4 aggiunge il kcontrol regmap `External MIC Route` (None/MIC1/MIC2);
il mux DAPM del kernel precedente era orfano. J18 usa il preamplificatore
MIC1, J19 MIC2; duale WAV L=J18/R=J19, non lati fisici certificati.
48 kHz stereo S16_LE, 10 s dopo 1 s di assestamento sullo stesso PCM,
PGA raw 20 (+9 dB), boost 0/+20 dB. Filtro opzionale AVFLT=5 Music:
non chiamarlo 200 Hz. INAEN, bypass, mux e AGC vanno controllati.

Bundle `firmware/ui-prototype/microphone-bundle-r4/bundle/` con manifesti
e `boot-ram.txt`; CRC kernel `ffde9e30`, initramfs `598634bf`, DTB `aa56399d`.
Kernel SHA-256 `eb11745e6b52d87773d2589e029b608a4ad1c133dd9f6ba0a34200facb8773bb`.
Sorgenti `tools/prototype-ui/microphone/`, `patch-codec.py`,
`build-codec-kernel.sh`, `build-bundle.sh`, pagina `ui/microphone_view.c`.

Archivio RAM `/tmp/radio4g-microphone`, massimo 24 WAV, circa 46 MB;
hash verificato prima dell'ascolto, nessuna sovrascrittura automatica.
Il percorso `/persist/radio4g-data/microphone-v1` esiste nel codice ma non
e collaudato. Camera/scansione FM/microfono mutuamente esclusivi; nessun
autoplay. Playback con offset medio rimosso, guadagno 1 e raw massimo 16;
originale invariato. Amplificatore spento durante cattura.

La candidata p4 offline sposta l'archivio a `/data/radio4g/v1/microphone/`,
con tetto di 256 MiB e 64 WAV, transazione separata da U27/p10 e rifiuto se
il volume non e identificato e montato. I WAV r4 provati erano temporanei
RAM: l'inventario p10 in sola lettura non ha trovato un archivio Microfono
persistente. Sul bundle p4 v14 la UI ha salvato un WAV stereo di 10 s
(1.920.044 byte) in `/data/radio4g/v1/microphone/`, con SHA-256
`1c7e238e65737a6431443d0a9ac52e5d4655c5f216e5d362e322a7879db719a3`
coincidente con il sidecar; l'utente ha confermato registrazione e playback
udibili. Il file era ancora presente prima dell'arresto sicuro, ma la
riapertura dopo POR, i limiti di quota e i fault di volume/identita non
sono stati provati. Non estendere il risultato ai due bug Bluetooth noti.

Con v15, il WAV v14 e stato riaperto e ascoltato dopo POR. Un nuovo WAV
stereo di 10 s, `m000002-s2-g0-f0.wav`, 1.920.044 byte, SHA-256
`885119654f188b06151c6b13cc784ed50ba473d87e2397f8f8ed6cdb06f57084`
coincidente col sidecar, e stato registrato e ascoltato; l'utente ha
confermato entrambi. Cleanup Microfono sicuro. Riapertura del nuovo WAV
dopo POR, quote limite e fault di volume/identita restano aperti.

#### Prove e limite di cleanup

J19 +20 dB: voce chiara su PC e speaker, hash
`e54b0a516a6627bd7e177f4951f111a8c575969f15e6ebd32a1db7d43e39034b`.
J18 +20 dB: zero saturazioni, mux `01` durante cattura e `00` dopo;
hash `1df1cfec4eab70763e66223eafb90cdc10dfaec4029979869b72ad072f78277e`.
Duale: canali differenti, hash
`21cfcfe7d72f883e7492c814e694ba97636493abfd611893da725a4e5a2a7c7c`.
Hash target/host concordi, originali e derivati per canale conservati.
Per J18 una riga kernel interposta e stata rimossa solo dalla copia di
decodifica: il log grezzo resta intatto, SHA finale verificato.

Tre WAV UI r4 J18/J19/duale a boost 0 sono stati registrati e riprodotti,
voce fedele confermata; quei WAV erano ancora in RAM, non esportati.
FM e DAB ascoltati nella stessa UI, Wi-Fi con IP/DNS; nessun ascolto Web
concluso prima della finestra 600 s, camera non riprovata.

Cleanup microfono passato dopo cattura/playback. **Dopo FM/DAB MIC Bias
Switch era ancora On**, pur con UI_AUDIO_CLEANUP e GPIO sicuri. Solo dopo
spegnimento manuale di bias, Speaker Volume e Speaker Switch il check
finale e passato con `tainted=0`: correggere il cleanup automatico.
Il fix successivo di etichetta sorgente in `service.c` non era nel binario live.

Evidenze: `firmware/evidence/serial/2026-10-11-microphone-r2-live/` e
`2026-10-11-microphone-r2-live-transfer/`; includono anche r3/r4,
manifesti e WAV esportati. Non eliminarle in base al nome r2.

#### Prossimo controllo ripetibile

Dopo POR RAM e CRC del bundle, `radio4g-microphone-lab 600`.
Registrare frasi distinte vicino alle due capsule, duale e ingressi isolati;
ascoltare separatamente i canali per associare connettori e lati.
Esportare prima di spegnere:

```sh
radio4g-microphone list
radio4g-microphone-export NOME.wav
radio4g-microphone-check final
python tools/prototype-ui/microphone/analyze.py RX_CAPTURE NUOVA_CARTELLA --serial-name NOME.wav
```

Usare il nome reale. Il parser verifica lunghezza/hash e conserva originali
e derivati; per un WAV gia trasferito richiede `--sha256 HASH_TARGET`.
Ripetere il check finale dopo FM/DAB senza correzioni manuali; bias, ADC,
preamplificatori, speaker e tuner devono risultare spenti. Il PCM non vuoto
o due canali correlati non identificano da soli due capsule.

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

La [candidata integrata v1](prototype_ui.md#candidata-integrata-v1-per-la-nuova-radio)
aggiunge `MIC Bias Switch=0` con readback nel routing e cleanup FM/DAB,
senza cambiare T4B/INB1-INB2, livelli o sequenza amplificatore. Test mixer
con guasto e cleanup passati offline; bias reale e passaggio al Microfono
sulla nuova radio ancora da collaudare. Identita p4 del Microfono corretta
nella stessa build; nessun nuovo WAV live attribuito alla candidata.

La candidata UI offline aggiunge letture periodiche RDS e strength native,
con identita di sintonia verificata; RadioText opzionale non blocca il PS.
SNR non identificato nel protocollo disponibile: strength non va convertito
in SNR. Il jack automatico resta disabilitato: la netlist RN_BOARD V4 separa
J26-9/TP154-1 (`JACK_SENSE_OLD`) da R647-1/U32-45 (`JACK_SENSE`). Verificare
la revisione e una transizione del sensore sulla nuova unita prima di
progettare una commutazione attiva. Dettagli e gate in [UI](prototype_ui.md#fm-e-rds).
