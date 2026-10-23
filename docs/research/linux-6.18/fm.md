# FM e RDS

Fase corrente offline. Le prove sotto appartengono alle unita e agli artefatti
indicati, non qualificano automaticamente il refactoring. Prima di una riprova
seguire il [contratto comune](README.md#contratto-comune), identificare target,
artefatto e recupero; nessuna operazione live e autorizzata da questo documento.

## Hardware e percorso live

Antenna -> CON2 FM/Band III -> Keystone T4B Z23 su J59/J60 -> LOUT/ROUT
-> MAX98089 INB1/INB2 -> TPA3116D2 -> speaker. UART5 tramite R694/R695;
opzione I2C non montata. MCU osservata 0.0.8.10. Non cambiare alimentazione
antenna o interpretare strength come SNR. [Audio ram6b](audio.md) conserva
hash, configurazione, livelli e cleanup della baseline condivisa.
Sulla nuova radio scroll7 ascolti 90,7/101,8/101,9 MHz, volume e Stop sono
confermati; la lista vuota dopo POR riguarda il catalogo, non annulla la RF.
Cache e fix cancel sono offline: [integrazione e RDS](application.md#fm-e-rds).

Il banco R06 su pseudo-terminale esercita UART, parser e transazioni reali con
frame frammentati, NAK, ACK tardivo dopo cancel, perdita del peer e riapertura.
Un secondo test collega scanner e player reali allo stesso trasporto: verifica
Stop, power off e rilascio dopo l'ACK tardivo, poi FM→DAB con database e
identita sintetici, Stop e lease finale. Mantiene le attese reali dell'avvio
T4B e passa su host e ARM/QEMU. La fixture non prova l'identita della radio
ne autorizza DAB legacy; queste prove sono solo offline.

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

## Diagnosi di regressione

Prima tono PCM sullo stesso endpoint, poi startup T4B e Search Forward con
ascolto. Separare lock scanner/player, stato trasporto dopo cancel, cache,
sintonia e ricezione. Non sostituire Search Forward con DABAutoSearch.
Confrontare ram6b e le catture elencate in [audio](audio.md#evidenze); un nome
RDS deve appartenere alla sintonia corrente. [DAB](dab.md) condivide il tuner.
