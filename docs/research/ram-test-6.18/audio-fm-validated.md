# Golden baseline antenna FM e speaker

Questo documento e il riferimento operativo per il percorso radio e speaker collaudato il 16-17 settembre 2026. In caso di contrasto con vecchi diari o audit, prevalgono questo documento, gli artefatti hashati e le catture seriali conservate in `firmware/evidence/serial/`.

## Risultato qualificato

Il percorso seguente funziona end-to-end su Linux avviato interamente in RAM:

```text
antenna installata -> Keystone T4B -> LOUT/ROUT -> MAX98089 INB1/INB2
                    -> mixer speaker -> TPA3116D2 -> rele interni -> speaker L/R
```

Sono verificati:

- boot RAM ripetuto da POR senza flash, `saveenv` o mount dello storage interno;
- controllo T4B su UART5 PIO, handshake completo e versione MCU;
- ricerca FM lungo tutta la banda, Stop/Play e richiamo dell'indice;
- 78 risultati unici fra 87,6 e 107,4 MHz, tutti `Playing`: 38 indicati stereo e 40 mono;
- RDS certo sulla stessa sintonia a 87,6 MHz: PI `0x5201`, nome `R1` e testo coerente;
- segnale analogico T4B presente separatamente su INB1 e INB2 e proporzionale al volume;
- speaker sinistro e destro verificati separatamente con scala PCM;
- ascolto FM riuscito lungo la banda nella prima posizione e nuovamente da cold boot a raw 16 nella seconda.

Non sono misurati sensibilita o guadagno RF assoluti, S/N, THD, potenza, risposta in frequenza o separazione stereo quantitativa. Il DAB live non e qualificato e non riduce la validita del percorso FM/audio.

## Artefatto riproducibile

Directory locale esclusa da Git: `firmware/ram-test-6.18/artifacts-ram6b-time32-pio-capture/`.

| File | Byte | SHA-256 | CRC32 U-Boot |
| --- | ---: | --- | --- |
| `zImage` | 3.499.472 | `75903c4349490c027c40a47c35095f830868f6e0387ce176a4d28b3306cdc011` | `d1a63470` |
| `initramfs.cpio.gz` | 2.939.548 | `c121cee8fb706aa861a615b33149be1ff1a8b31f171f7df33ff869b401de29cc` | `8a539637` |
| `board.dtb` | 33.762 | `8206e24cb5cecdbfa97038be67d1aa87f8b05a219be83059a28998928a77e237` | `7894ba43` |
| `kernel.config` | 69.543 | `ae37d979bd610b1a14e940ed8cece243bf0e8a1a04cf0d7f6a5a3f5b084365af` | `c2f8cd8e` |

Kernel: `6.18.52-radionovelli-ram6-time32`.

Bootargs solo volatili:

```text
console=ttymxc3,115200n8 earlycon rdinit=/init
```

Trasferire zImage, initramfs e DTB separatamente via YMODEM, attendere il prompt U-Boot fra i trasferimenti e verificare i CRC prima di `bootz`. Non usare `saveenv` e non montare eMMC.

## Correzioni obbligatorie

### Timer ARM a 32 bit

`tools/ram-test-6.18/kernel.fragment` deve contenere `CONFIG_COMPAT_32BIT_TIME=y`. Senza questa opzione BusyBox/musl terminava `sleep` e `usleep` dopo circa un centesimo, invalidando tutte le attese del T4B. Dopo la correzione furono misurati circa 202 cs per `sleep 2`, 51 cs per `usleep 500000` e 102 cs per `sleep 1`.

### UART5 obbligatoriamente PIO

UART5 e `/dev/ttymxc4`, 115200 8N1. Il DTS verificato elimina `dmas` e `dma-names` dal nodo UART5. La variante SDMA trasmetteva ma perdeva le risposte corte del T4B (`tx:56 rx:0`); con PIO il test completo raggiunse `tx:207 rx:200`.

### TinyALSA

La patch `tools/ram-test-6.18/patch-tinyalsa.py` conserva i flag `SNDRV_PCM_SYNC_PTR_APPL | SNDRV_PCM_SYNC_PTR_AVAIL_MIN`. Prima della correzione un tono nominale di 3 s terminava in circa 0,09 s; dopo la correzione `pcm-tone` duro 3,092 s e `pcm-scale` oltre 6,3 s.

## Avvio sicuro del T4B

Prerequisiti: timer reali, un solo `boardctl` proprietario degli otto GPIO e amplificatore spento.

1. Configurare `/dev/ttymxc4` raw, 115200 8N1, senza flow control.
2. Portare `dab_reset_n=0`, `dab_enable=0`, `dab_power=0`.
3. Attendere 100 ms, rilasciare `dab_reset_n=1`, attendere 100 ms.
4. Portare `dab_power=1` e attendere 5 secondi reali.
5. Inviare `SYSTEM_Reset`, poi interrogare `SYSTEM_GetSysRdy` e `SYSTEM_GetMCUVersion`.

| Operazione | Frame ricevuto | Significato |
| --- | --- | --- |
| byte spontaneo | `FE` | delimitatore isolato, non ACK e non Ready |
| Reset, seriale 0 | `FE 00 01 00 00 00 FD` | ACK completo |
| GetSysRdy, seriale 1 | `FE 00 01 01 00 00 FD` | slave pronto |
| GetMCUVersion, seriale 2 | `FE 00 02 02 00 04 00 00 08 0A FD` | MCU `0.0.8.10` |

Non attendere il byte `FE` come prerequisito: non e garantito a ogni avvio. Correlare sempre risposta, numero seriale, famiglia e messaggio.

## Protocollo FM preservato

Il framing verificato e `FE type message serial length_hi length_lo payload... FD`. Il numero seriale varia. I payload devono essere generati dal codice/API preservati, non copiati come frame rigidi:

| Operazione | Type/message | Payload verificato |
| --- | --- | --- |
| Play FM | `01/00` | mode `01` + frequenza kHz `uint32` big-endian |
| Search Forward | `01/03` | direzione `01` |
| Stop | `01/02` | vuoto |
| SetVolume | `01/22` | un byte; baseline `02` |
| GetPlayStatus | `01/10` | vuoto |
| GetPlayMode | `01/11` | vuoto |
| GetPlayIndex | `01/12` | vuoto |
| GetSignalStrength | `01/15` | vuoto |
| GetStereo | `01/16` | vuoto |

Esempio verificato per 98.700 kHz:

```text
Play ACK:       FE 00 01 02 00 00 FD
SetVolume ACK:  FE 00 01 03 00 00 FD
PlayStatus:     FE 01 10 04 00 03 00 00 08 FD
PlayMode:       FE 01 11 05 00 01 01 FD
PlayIndex:      FE 01 12 06 00 04 00 01 81 8C FD
SignalStrength: FE 01 15 07 00 01 60 FD
```

`PlayStatus=0` significa Playing, mode `1` significa FM, `0x0001818C` equivale a 98.700 kHz e strength `0x60` vale 96.

La ricerca FM corretta usa `STREAM_Search Forward` ripetuta. Dopo ogni comando interrogare `GetPlayStatus` finche termina `Searching`; non assumere un timeout fisso. Leggere indice, strength e stereo dopo assestamento, poi continuare fino al wrap. `DABAutoSearch` e esclusivamente DAB e non deve essere usato per FM.

## Collaudo della banda e RDS

| Metrica | Risultato |
| --- | ---: |
| frequenze uniche | 78 |
| intervallo | 87,6-107,4 MHz |
| stato Playing | 78/78 |
| tuner stereo (`0`) | 38 |
| tuner mono (`3`) | 40 |
| strength media | 83,7/100 |
| strength minima/massima | 2/99 |
| strength almeno 90 | 52 |

Sei punti, 87,6, 89,1, 92,4, 98,7, 104,5 e 107,4 MHz, furono ascoltati chiaramente con poche interferenze nella prima posizione. Il panorama RF cambio spostando la radio: non usare frequenze o strength del primo luogo come test di regressione.

RDS qualificato a 87,6 MHz sulla stessa sintonia:

- PI `0x5201`;
- nome breve `R1`;
- testo `INFO SULLA VIABILITA' TEL 1518`;
- risposta estesa coerente con RAI.

`GetProgramName` usa sul filo `programIndex` uint32 + `nameType` uint8; il parametro API `mode` non viene serializzato. Il T4B puo restituire nomi in cache: promuovere nome e testo solo con PI valido ottenuto dopo la stessa sintonia. NAK o nome senza PI non sono identificazione RDS.

Da cold boot finale, `STREAM_Stop` su 100,3 MHz ricevette ACK e stato `3` Stopped; un nuovo Play torno a stato `0` e indice esatto 100.300 kHz senza attendere `FE`.

## Percorso analogico e speaker

Routing verificato:

```text
T4B LOUT -> MAX98089 INB1 -> Left SPK Mixer
T4B ROUT -> MAX98089 INB2 -> Right SPK Mixer
```

Con ingressi ADC scollegati `pcm-capture-probe` misuro zero; collegando INB1/INB2 il segnale crebbe coerentemente con il volume. Volume T4B 2 e la baseline. Volume 8 raggiunse `-32768/+32767` e non deve essere usato perche clippa gia all'ADC.

Ultima cattura di riferimento a 107,4 MHz, volume T4B 2: 240.640 frame in 5,014 s, mean absolute L/R `3270,42/3251,15`, oltre 240.600 frame non nulli per lato. Nel cold boot finale, 99,6 MHz misuro `3290,63/3276,58` e fu udita chiaramente a raw 16; 100,3 MHz misuro soltanto `757,70/760,08` e rimase sotto la soglia pratica.

Gli speaker L/R furono verificati separatamente con sette toni fra 220 e 1760 Hz. Hash del programma `pcm-scale`: `afa439c114b9abe64434a8771bf4a2f5c2a946b1f8f105d259b07f862c031c4f`; durate 6,323 s e 6,303 s.

Livelli operativi:

- T4B volume 2;
- speaker raw 16/16 per nuovi ascolti;
- raw 18 e 21 risultarono troppo forti;
- aumentare oltre raw 16 solo su richiesta esplicita;
- rele L/R a 0 selezionano gli speaker interni.

Sequenza amplificatore:

1. volume speaker 0/0 e route controllate;
2. `amp_power=1`, attesa 2 s;
3. `amp_fault=0`, attesa 1 s;
4. `amp_unmute=1` solo per la finestra sorvegliata;
5. cleanup inverso: mute, fault sicuro, power off, volume 0/0 e route Off.

Ogni script deve avere trap di cleanup. Evitare comandi monolitici oltre circa 1 KiB sulla console; usare comandi brevi o blocchi Base64 verificati. Un comando rimasto al prompt `>` non e eseguito.

## Stato sicuro obbligatorio

Al termine di ogni prova verificare, non soltanto richiedere:

```text
un solo boardctl, FIFO /run/board.fifo
amp_power=0 amp_fault=1 amp_unmute=0
speaker_l=0 speaker_r=0
dab_enable=0 dab_power=0 dab_reset_n=1
Speaker Volume=0/0
route speaker INB, ADC INB e route non usate = Off
nessun lettore UART, tinycap o probe residuo
tainted=0
```

## Uscita cuffie verificata

Il 22 settembre 2026 il jack e stato collaudato dalla baseline ram6b con `headphone-jack-test.sh`:

- raw `15/31`, 303.424 frame e 6,323 s per canale, due passaggi uditi L/R;
- sull'unita osservata i percorsi diretti sono invertiti al jack: il comando fisico `left` usa PCM/right e `Right HP Mixer Right DAC`, mentre `right` usa PCM/left e `Left HP Mixer Left DAC`;
- per T4B analogico servono anche `Left/Right HP Output Mixer Switch`, oltre a INB1/INB2; senza questi gate l'uscita resta muta;
- a volume T4B 2, INB1/INB2 produssero 240.640 frame in 5,014 s, mean absolute `1634,77/1626,29`, e il fruscio fu udito in cuffia. La stazione non fu identificata: nella posizione di prova 98,7 MHz aveva strength 0 e il seek si fermo a 101,7 MHz con strength 19.

Il contatto meccanico RN_CB arriva a `JACK_SENSE_OLD`, non a `JACKSNS`; quest'ultimo e collegato alla linea MIC tramite R647. Coerentemente, JKSNS rimase `0` sia a jack rimosso sia inserito: la presenza non e qualificata e non va usata come gate.

Dopo la modifica, gli speaker interni furono riascoltati separatamente a raw 16, sinistro poi destro. Il cleanup finale lascio mixer e GPIO spenti, un solo `boardctl`, nessun processo UART/audio residuo, soli filesystem RAM/virtuali e `tainted=0`.

Artefatto locale: `firmware/ram-test-6.18/artifacts-ram6e3-headphone-jack-final/`. zImage `edfae9be...` (CRC `4d091906`), initramfs `63938c09...` (CRC `7f226ffe`), DTB golden `8206e24c...` (CRC `7894ba43`).

## Microfono sospeso

Il 22 settembre 2026 MIC2/J19 e stato provato a 48 kHz stereo, MICBIAS 2,2 V, preamplificatore 0 dB e PGA +9 dB. La capture RAM di 8 s produsse 385.024 frame, ma la voce non fu riconoscibile ne in cuffia ne riproducendo sul PC il WAV trasferito con SHA-256 coincidente. Il segnale era polarizzato (`min -13752`, `max 0`, mean absolute `4005,79`), quindi non qualifica un microfono funzionante.

La popolazione di J19 non e confermata. Il risultato resta inconcludente, non una regressione software: ripetere con un microfono noto su J19 oppure con headset/microfono compatibile sul jack. Cleanup verificato con MICBIAS, ADC e cuffie spenti, nessun processo audio residuo e `tainted=0`.

Artefatto locale: `firmware/ram-test-6.18/artifacts-ram6f-microphone/`. Campione ed evidenza: `firmware/evidence/serial/2026-09-22T-microphone-bringup/`.

## Speaker esterni verificati

Il 22 settembre 2026 le uscite esterne furono collaudate separatamente a raw `12/31` con `speaker-scale-test.sh`: 303.424 frame e 6,323 s per canale. `speaker_l=1` commuto RL2 verso J34 e fu udita soltanto la scala sinistra; dopo il cleanup, `speaker_r=1` commuto RL1 verso J33 e fu udita bene soltanto la scala destra.

Ogni passaggio uso la sequenza power/fault/unmute validata e il cleanup inverso. Alla fine: relè a 0, amplificatore spento e in mute, mixer speaker spenti, volume 0, un solo `boardctl`, nessun processo audio residuo e `tainted=0`.

Artefatto locale: `firmware/ram-test-6.18/artifacts-ram6g-audio-endpoints/`. zImage `a8be93b7...` (CRC `a924b8bb`), initramfs `67aa4460...` (CRC `fb5b9ce8`), DTB golden `8206e24c...` (CRC `7894ba43`). Evidenza live: `firmware/evidence/serial/2026-09-22T-microphone-pc-playback-reconnect/`.

## Evidenze conservate

- `firmware/evidence/serial/2026-09-16-lr-scale-audiofix2/`
- `firmware/evidence/serial/2026-09-17T-ram6-time32-capture/`
- `firmware/evidence/serial/2026-09-17T15-16-00-coldboot-final-radio/`
- `firmware/evidence/serial/2026-09-22T10-42-16-headphone-jack-reconnect/`
- `firmware/evidence/serial/2026-09-22T-microphone-bringup/`
- `firmware/evidence/serial/2026-09-22T-microphone-pc-playback-reconnect/`
- `firmware/evidence/serial/SHA256SUMS.txt`
- schema RN_BOARD V4, `hardware/10. Board/10.4 rn_board.pdf`, pp. 16-18 e 24
- strumenti riproducibili in `tools/ram-test-6.18/`
