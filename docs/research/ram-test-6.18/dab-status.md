# Stato DAB e gate di ripresa

## Decisione

Ricezione, decodifica e ascolto DAB sugli speaker interni sono **verificati live**
nella posizione di prova a Roma: due AutoSearch 0..40 hanno trovato tre
servizi freschi; il primo e entrato in Playing (modo DAB, indice 0) ed e
stato udito dall'utente per dieci secondi. La r8 esatta e stata poi avviata
dopo POR; la r9 ha trovato 57 servizi freschi e letto i nomi in quattro
multiplex nel nuovo luogo. Con alimentatore Radio1 e stata udita dalla UI r9;
volume, mute/unmute e Stop hanno funzionato, cosi come FM 98,7 MHz dalla
stessa UI. 4 RADIO in EMMEDAB non ha dato audio riconoscibile. Restano
frequenze per servizio, verifica audio degli altri multiplex e margine RF.

La sequenza r3/r5/r6/r7 e stata collaudata in RAM e corretta in diretta
senza installazione eMMC. Kernel e DTB U27 r16 restano invariati. Non
ripetere AutoSearch senza una nuova condizione o uno scopo discriminante:
ogni esecuzione ricostruisce il database interno del T4B.

## Evidenze confermate

- Modulo Keystone `T4B-6D60CDB-1.2`, MCU `0.0.8.10`.
- Coassiale seguito visivamente dall'antenna fino a `CON2`, ingresso combinato FM/Band III.
- UART5 PIO 115200 8N1, Reset, Ready, versione e comandi STREAM funzionanti.
- `ClearDBandReboot=1` ha eliminato 75 record storici; `GetTotalProgram` e passato a 0.
- Sonda diretta e Oceanus originale usano `DABAutoSearch(0,40)`, corrispondente all'intera Band III europea 174,928-239,2 MHz.
- Le scansioni storiche con sonda e Oceanus conclusero con zero servizi;
  le due scansioni live successive a Roma hanno trovato tre servizi freschi.
- `SetStereoMode(1)` dopo AutoSearch e stato accettato e riletto correttamente.
- FM a 99,6 MHz nella stessa sessione entro in Playing con strength 92-98, confermando controllo T4B e percorso FM.
- Nel test attuale il servizio indice 0 in Playing e stato ascoltato sugli
  speaker interni, confermato dall'utente.

## Protocollo preservato

`DABAutoSearch` e specifico DAB, cancella e ricostruisce il database e usa start/end `uint8`. Il range europeo verificato e 0..40. Durante la scansione:

1. inviare AutoSearch e richiedere ACK;
2. interrogare `GetPlayStatus` senza timeout arbitrario;
3. durante `Searching` interrogare `GetSearchProgram`; il T4B live risponde
   NAK a `GetSignalStrength` in questa fase;
4. accettare Sorting e Reconfiguring come stati intermedi;
5. dopo Searching, a Stop **oppure Playing** leggere `GetTotalProgram` fresco;
6. solo con totale positivo enumerare, selezionare e portare un servizio a Playing;
7. aprire prima il gate ADC INB1/INB2 e soltanto dopo una breve finestra speaker.

La sonda `tools/ram-test-6.18/dab/t4b-dab-probe.c` esegue `ClearDBandReboot`, modifica il database interno del tuner e deve essere lanciata soltanto manualmente. Non scrive eMMC e non abilita gli speaker.

## Candidati esclusi o indeboliti

- Range o comando errato: smentito da API, demo, Oceanus e sonda.
- I 75 nomi come ricezione corrente: smentito dal ClearDB; erano record legacy.
- `DAB_EN`: scansioni equivalenti a 0 e 1.
- `ANT_V`: R666 e non montata; il riferimento Keystone lascia il pin aperto. Non alimentare TP212.
- J63: forza il ramo `PWR15_EN -> Q74 -> 3V3_DAB`; non seleziona RF o modalita. Lasciarlo invariato.
- Percorso audio a valle: verificato con FM e incapace di spiegare zero ensemble.
- Assenza generale di campo DAB nella posizione attuale: smentita dalle
  due scansioni positive; la causa delle prove storiche negative resta ignota.

L'estensione, retrazione e riestensione dell'asta non produssero una variazione FM coerente e reversibile; questo non qualifica l'efficienza in Band III.

## Difetto Oceanus da non replicare

Oceanus puo associare un frame asincrono alla richiesta sincrona sbagliata quando il contatore seriale ricicla. La nuova implementazione deve correlare seriale, famiglia e messaggio, separare le notifiche asincrone e usare timeout e retry espliciti.

## Incognite residue

1. Frequenza per servizio e ascoltabilita dei 57 record r9 nel nuovo luogo;
   nomi e quattro multiplex nominali sono stati letti live dal database.
2. Qualita, margine e robustezza RF dell'asta-cavo-`CON2` in Band III.
3. Causa delle prove storiche negative e ripetibilita RF in altri luoghi;
   i boot r8/r9 dopo POR sono stati completati.
4. Separazione stereo e qualita audio oggettiva: il confronto PCM attuale
   ha un riferimento a tuner spento anomalo e non e una misura di SNR.

La ricezione attuale non dimostra un margine RF affidabile in altri punti.
Non sono giustificate modifiche hardware.

## Prossimi gate

Boot r8 esatto e r9 dopo POR, scansione fresca e catalogo sono stati eseguiti
live come riportato sotto. Radio1, volume, mute e Stop sono stati provati
dalla UI RAM; Radio1 e FM sono stati ascoltati anche dalla UI persistente.
Restano frequenze per servizio, ascolto di altri multiplex e POR dopo
installazione: la lettura r9 delle frequenze e incoerente tra multiplex.
Una prova con ricevitore Band III indipendente rimane utile per quantificare
il margine RF, non e piu un prerequisito per dimostrare ricezione e ascolto.

## Artefatto e cleanup

Confronto Oceanus e sonda: `firmware/ram-test-6.18/artifacts-ram6d-oceanus-original/`.

- zImage 3.499.472 byte, CRC `d1a63470`;
- initramfs 4.875.690 byte, CRC `71041d5e`;
- DTB 33.762 byte, CRC `7894ba43`.

Cleanup storico: Stop ACK, tuner `0/0/1`, amplificatore `0/1/0`, rele `0/0`, volume 0/0, nessun Oceanus o processo sonda residuo e `tainted=0`.

Evidenze: `firmware/evidence/serial/2026-09-17T-dab-clear-db-recheck/` e `firmware/evidence/serial/2026-09-17T-outdoor-dab-final-2/`.

## Ricerca per la candidata DAB r3

Fonti rilette: documenti canonici hardware/Linux, baseline audio, stato DAB,
vincoli UI/U27, sonda storica, trasporto T4B della UI, catture conservate,
demo VB.NET, manuale locale `firmware/reference/keystone/Monkeyboard_Manual_Pro2.pdf`
e i tre DTB in `firmware/release/sw/kernel/`.

- Manuale PRO2, pp. 5-7: T4B-6D60CDB, ingresso combinato FM/Band III,
  rail 3,3/1,2 V e antenna magnetica della evaluation board. La raccomandazione
  di una superficie metallica riguarda quell'antenna: non prova che l'asta
  Radio4G richieda lo stesso montaggio o sia efficiente in Band III.
- Pp. 13-15: stazioni memorizzate durante il collaudo a Sydney e necessaria
  risintonizzazione altrove. Conferma che nomi presenti non provano ricezione;
  non dimostra che i 75 record della nostra unita provenissero da Sydney.
- Pp. 19-20, schema ispezionato visivamente: PRO2 usa un PIC USB/seriale,
  reset tramite DTR e alimentazioni sempre attive; il pin ANT_V del T4B
  non e collegato. Non trasferire sequenze DTR/USB alla Radio4G.
  Anche la [pagina API del produttore](https://www.monkeyboard.org/86-technical-documents/81-keystone-dab-fm-module-programming-api)
  distingue esplicitamente wrapper Monkeyboard e moduli Keystone acquistati
  separatamente, soprattutto per power-on e mute.
- Schema Radio4G allegato, foglio 24: DAB_EN controlla Q66 tramite Q67;
  Q74 commuta 3V3_DAB sotto PWR15_EN e U70 deriva 1V2_DAB. J63 forza
  quel ramo, non seleziona Band III. Q68 aziona POWER_ON e la nota richiede
  cinque secondi. Non e una nuova evidenza che le tensioni siano corrette
  durante una scansione: quelle ai pin restano da misurare se il gate RF fallisce.
  R666 e indicata NM(0R): nessun motivo per alimentare ANT_V/TP212.
- Tutti e tre i DTB vendor abilitano UART5 con `dmas`/`dma-names`. I due
  i.MX6DL hanno lo stesso gruppo UART5; il DTB i.MX6Q usa offset pad diversi.
  Non sono sostituti del DTB 6.18 PIO validato e non contengono una correzione
  dimostrata del ricevitore DAB. Decompilazioni e audit restano locali in
  `firmware/ram-test-6.18/dab-research/`.

La cattura della sonda storica conferma MCU `0.0.8.10`, Searching, Stop e
`fresh_dab_total=0`. Il suo `elapsed_ms` era un contatore di iterazioni,
non una misura monotona: i tempi stampati non vanno usati come durata precisa.
La sonda correlava solo il seriale, usava ClearDB automaticamente al lancio
e stampava `safe=1` senza readback GPIO. Questi limiti motivano una nuova
diagnostica, ma non provano che fossero la causa dello zero servizi;
anche Oceanus e le prove esterne avevano dato esito negativo.

Prima del collaudo positivo la confidenza era alta sul controllo seriale e
sull'assenza di servizi nelle prove storiche, ma la causa RF/front-end era
indeterminata. Nessuna compatibilita o ricezione live era deducibile dal
manuale; la prova positiva successiva e descritta sotto.

## Progetto e implementazione offline

Il test discrimina prima **controllo**, poi **ricezione fresca**, infine
**audio**. Conserva zImage, configurazione e DTB del sistema U27 r16
(`firmware/ui-prototype/evidence-u27/bundle-r16/system`), con RTC incluso.
Non serve una patch kernel ipotetica: la comunicazione passa gia dalla UART
validata. Il builder controlla hash, COMPAT_32BIT_TIME e assenza DMA su UART5.
Mantiene identiche 1313 voci dell'initramfs, inclusi strumenti audio, moduli,
firmware e servizi; cambia soltanto `/init` per evitare avvio UI e mount
persistente, aggiungendo `dab-diagnostic`, `dab-test.sh`, `dab-fifo` e
`dab-audio-test.sh`.

La sonda riusa framing/transazioni/UART della UI senza modificarli:
115200 8N1, proprieta esclusiva, correlazione seriale/famiglia/messaggio e
lunghezza, timeout espliciti. Invia Reset con payload `00` (conserva DB),
attende Ready e legge versione e totale **memorizzato**, mai chiamato fresco.
Ready ammette fino a 40 tentativi dopo NAK; un timeout di trasporto interrompe
la sessione senza ritrasmettere comandi mutanti. Occorre una nuova sequenza
hardware per recuperare. Come nel trasporto condiviso, l'ID a otto bit non
prova la generazione di una risposta tardiva con identico opcode dopo wrap.

La scansione richiede range esplicito 0..40, descrizione della nuova condizione
RF e `--accept-db-rebuild`: **AutoSearch ricostruisce comunque il DB del tuner**,
anche senza ClearDB. Registra status e contatore; la strength e letta solo in
Playing, senza inventare scala BER, soglia RF o confondere GetPlayIndex con
GetFrequency. Sorting/Reconfiguring sono intermedi; Searching seguito da
Stop **o Playing** consente di chiamare fresco il totale. Un watchdog di 180 s
interrompe la prova come incompleta, mai come zero servizi. Stop immediato
senza Searching e conservativamente
inconcludente, anche per un intervallo molto breve.

Con totale positivo prova il servizio indice 0, volume T4B 2, stereo,
Playing/modo DAB/indice coerenti. Non enumera nomi e non apre il percorso audio:
`dab_playing=1 audio_verified=0` e il gate per `dab-audio-test.sh`, che usa
`--play-stored` soltanto dopo una scansione fresca positiva nella stessa
sessione, cattura PCM e apre lo speaker per dieci secondi ai livelli della
golden baseline. Il campo `fresh=0` nella riproduzione distingue il database
conservato dal conteggio appena ottenuto nella scansione.

L'harness rifiuta storage interno montato, UI/tuner concorrenti, boardctl
assente/multiplo e kernel tainted. Controlla ogni comando GPIO tramite debugfs,
usa FIFO non bloccante e mantiene amp muto/spento. `dab-fifo` sostituisce
la dipendenza da `timeout`, assente nel BusyBox della baseline. SIGINT/SIGTERM,
errori e uscita normale passano dal cleanup: Stop ACK e readback hardware
sono risultati separati; un errore non diventa `safe=1`. Il readback GPIO
prova il livello riferito dal controller, non misura fisica delle rail.

## Bundle, verifiche e prossimo collaudo

Artefatto locale aggiornato: `firmware/ram-test-6.18/artifacts-dab-r8/`.
`system/payload.tar` contiene il trio di boot e manifesto;
`BOOT-RAM.txt` contiene indirizzi, dimensioni e CRC; `SHA256SUMS` e
`verification.json` registrano hash e differenze. Non e un aggiornamento UI
ne un installer eMMC. Non eseguire `radio4g-boot` nella sessione diagnostica.

| File | Byte | CRC32 U-Boot |
| --- | ---: | --- |
| zImage | 4838704 | `513bfb27` |
| initramfs.cpio.gz | 15240358 | `5462c397` |
| board.dtb | 38260 | `e348d47e` |

SHA-256 initramfs: `af1f28c0a742ffb988253d7b9b7205db6cbfffd256fac1b68ff9e3a0beb7d2b4`.

Comando usato per la build storica r8 (lo script attuale richiede anche
`--ui-bin` per la r9):

```sh
python3 tools/ram-test-6.18/dab/build-bundle.py --output firmware/ram-test-6.18/artifacts-dab-r8
```

Verifiche offline: compilazione ARM statica con warning trattati come errori,
sintassi shell, confronto di ogni voce initramfs e hash kernel/DTB/config;
sette scenari PTY (inventario, zero, positivo, riproduzione memorizzata,
Stop prematuro, timeout, SIGTERM) con frame frammentati e risposte spurie;
argomenti invalidi rifiutati
prima dell'accesso UART; test condivisi framing/transazioni/UART. Sei prove
dell'harness con proc/GPIO simulati coprono inventario, storage montato,
UI concorrente, guasto GPIO, zero servizi e riferimento RF mancante.
Due build indipendenti sono identiche byte per byte, checksum finali riletti;
i binari ARM sotto QEMU rifiutano correttamente avvio senza preflight e
GPIO non ammessi. Verificati gli applet effettivi del BusyBox incluso;
writer FIFO provato con lettore assente, scrittura corretta, coda piena,
file ordinario, symlink e nome invalido, senza blocchi.
Questi test non qualificano RF o audio dell'artefatto r8 completo; i singoli
componenti r5/r6/r7 sono stati collaudati live come descritto sotto.

### Primo collaudo live r3 e correzione r5

La cattura `firmware/evidence/serial/2026-10-07T-dab-r3-live/` documenta
trasferimento YMODEM e CRC U-Boot di kernel, initramfs r3 e DTB, boot Linux
6.18.52 da RAM, storage interno non montato e `tainted=0`. `--inspect` ha
letto MCU `0.0.8.10` e totale **memorizzato** zero, con Stop ACK e GPIO
sicuri. La condizione RF era la posizione corrente a Roma; il canale 9C
206,352 MHz e riportato per Roma da Radio Citta Futura, ma non e stato
verificato con un ricevitore indipendente nello stesso punto
([indicazione di Radio Citta Futura](https://www.radiocittafutura.it/index.php/chi-siamo)).

La prima AutoSearch 16..18 ha ricevuto ACK ma `GetPlayStatus` e scaduto:
la sonda imponeva una lunghezza di un byte, mentre la risposta osservata e
di tre byte, gia accettati nel trasporto UI. Il binario ARM corretto,
SHA-256 `bf1e1e3d8e9d13c65dbcaa617b7efc28e3f9a9ae455dd9ca8fa35455733da0a9`,
e stato trasferito solo in `/tmp`, hash verificato sul target. Il nuovo
`--inspect` e passato. La seconda scansione 16..18 ha visto Searching,
Stop dopo circa 13,1 s e `fresh_dab_total=0` (exit 10). Durante Searching
`GetSignalStrength` riceveva NAK ripetuti; r5 evita tali interrogazioni.
Nessun servizio e entrato in Playing e l'audio DAB non e stato provato.

Controllo FM live a 87,9 MHz: versione MCU, Play, Playing per 8 s e Stop
ACK (exit 0). Il test non ha aperto l'amplificatore, quindi non costituisce
un nuovo ascolto speaker. Cleanup finale: GPIO sicuri, volume speaker 0/0,
storage interno non montato, `tainted=0`, nessun processo diagnostico
residuo; Linux arrestato. I precedenti ascolti FM/speaker restano validi.

### Collaudo live r5/r6/r7: ricezione e ascolto

La cattura `firmware/evidence/serial/2026-10-07T-dab-r5-live-reconnect/`
registra CRC U-Boot di kernel `513bfb27`, initramfs r5 `0b5e22ae` e DTB
`e348d47e`, seguiti da boot Linux 6.18.52 interamente in RAM. `--inspect`
ha confermato MCU `0.0.8.10`, totale memorizzato 0, Stop ACK, GPIO sicuri,
eMMC non montata e `tainted=0`.

La prima AutoSearch 0..40 ha visto Searching, contatore 3, Sorting e Playing
in circa 46 s. La sonda r5 aspettava soltanto Stop, percio ha continuato
fino al watchdog a 180 s; ha restituito errore/incompleta e ha eseguito
Stop/cleanup sicuri. Il vecchio probe gestiva gia Playing come terminale:
la r6 ripristina quel caso. Il binario r6 e stato trasferito solo in `/tmp`
e verificato SHA-256
`8ec9264bef4ee1351f29a72a3eed4fce2f94446fa0d6ccdea057e05275a0c829`.
La seconda AutoSearch 0..40, nella stessa posizione, ha riportato
`fresh_dab_total=3`, `search_counter=3`, Playing in 44,24 s, modo DAB 0,
indice 0, strength raw `08 1e 02` (primo byte 8), Stop ACK e exit 0.
L'ID seriale ha attraversato 255 e ripreso da 0 senza associare risposte
errate nella cattura; il rischio teorico di una risposta tardiva con stesso
opcode dopo wrap resta quello descritto sopra.

Per il gate audio, r7 ha aggiunto `--play-stored 60` senza nuova AutoSearch.
Binario e harness sono stati trasferiti in `/tmp` con SHA-256 verificati.
L'inventario prima del Play era 3 **memorizzati**, non una nuova misura RF;
il Play indice 0 e passato da Sorting a Playing, modo 0/indice 0 coerenti.
`dab-audio-test.sh` ha catturato 2 s di riferimento a tuner spento e 4 s
in Playing tramite ADC INB1/INB2. Media assoluta PCM rispettivamente
15301 e 1297, picchi 24076 e 2438: il riferimento spento e anomalo,
quindi non usare questi valori come prova di qualita o SNR. Il percorso
speaker interno e stato aperto per 10 s con T4B volume 2 e raw 16/16;
**l'utente ha confermato audio DAB udibile correttamente**. Il programma
ascoltato non e stato identificato per nome. Stop ACK, uscita 0, volume
0/0, mixer speaker Off, amplificatore spento/muto, GPIO DAB sicuri,
nessun processo residuo, eMMC non montata e `tainted=0` sono stati riletti
prima di `halt -f` (`System halted`). Nessun flash, `saveenv` o ClearDB
nella sessione. L'alimentazione elettrica non e comandata da Linux.

La r8 raccoglie binario, harness e script audio corretti in un unico
initramfs. Le due build indipendenti sono identiche byte per byte. Non
attribuire alla r8 una prova di boot completo: in live sono stati avviati
r5 e poi binari/script corretti in `/tmp`.

### Candidata RAM r9: catalogo e UI DAB

La r9 mantiene kernel Linux 6.18, configurazione e DTB della baseline U27,
con UART5 PIO e `CONFIG_COMPAT_32BIT_TIME=y`. Rispetto all'initramfs di
partenza cambia `/init` per entrare nella console di diagnosi RAM e sostituisce
il solo binario UI; aggiunge diagnostica e script DAB. Non monta eMMC e non
scrive la partizione applicativa. Al momento del confezionamento l'avvio
completo r8 dopo POR restava non verificato; il collaudo successivo e riportato
sotto. La r9 incorpora quei componenti ma non sostituisce il boot r8 esatto.

`dab-test.sh --catalog` legge il totale **memorizzato**, interroga nome del
servizio (0x2d) e informazioni (0x49), riproduce ogni indice per interrogare
frequenza (0x46) e nome ensemble (0x41), poi esegue Stop e cleanup. Il file
`/run/dab-catalog.tsv` e volatile e contiene indice, nome, multiplex e kHz.
Il formato delle risposte raw nome/ensemble e basato sul
[codice Keystone di pidab](https://github.com/hanshuebner/pidab/blob/master/oceanus.cpp)
e deve essere confermato sulla T4B live. Un campo mancante resta
indicato come non verificato; non si attribuisce identita dal solo indice.
`dab-ui-test.sh 180` costruisce il catalogo e avvia la UI finita tramite
`radio4g-ui-run --fm-real`; la scheda DAB permette selezione, volume, mute e
Stop, usando la sequenza T4B e speaker della golden FM. Nessun autoplay.
L'AutoSearch non parte automaticamente: ricostruisce il DB tuner e richiede
ancora `--scan 0 40 --accept-db-rebuild` con `DAB_RF_REFERENCE` esplicito.

Artefatti e manifesti locali sotto
`firmware/ram-test-6.18/artifacts-dab-r9-final/`. Gate offline: PTY protocollo,
harness GPIO, test FM/integration e parser catalogo, build ARM statica e
verifica dei file initramfs. Prova live, nomi/multiplex, UI/audio e cleanup
della r9 ancora da registrare.

Bundle r9 pronto: zImage 4.838.704 byte, CRC U-Boot `513bfb27`; initramfs
16.863.116 byte, CRC `f5d95b2d`, SHA-256
`f8b0dd4a55616b4701dfc46fdb8d0127c46ac0f354399fff6c212a582acb95b1`;
DTB 38.260 byte, CRC `e348d47e`. `SHA256SUMS` e stato riletto integralmente;
due confezionamenti hanno dato lo stesso initramfs byte per byte. La build
ARM e i test host (otto casi PTY, sei di harness, FM sequence/integration,
player e parser catalogo) sono passati. Il primo tentativo di build su
filesystem Windows montato in WSL falliva nell'estrazione LVGL; la build
completa nel filesystem Linux e passata. Al confezionamento non vi era ancora
una prova hardware r9; il collaudo successivo e riportato sotto.

### Collaudo live r8/r9 nel nuovo luogo

Cattura `firmware/evidence/serial/2026-10-09T-dab-r8-r9-live/`, armata su
COM8 prima del POR. I manifesti SHA-256 r8/r9 sono stati verificati per intero
prima dei trasferimenti. La r8 **esatta** ha completato boot da POR con CRC
U-Boot kernel `513bfb27`, initramfs `5462c397`, DTB `e348d47e`.
`dab-test.sh --inspect` ha letto MCU `0.0.8.10` e tre record **memorizzati**
(`fresh=0`), con Stop ACK, GPIO sicuri, eMMC non montata, `tainted=0`, exit 0.
`reboot -f` non ha riavviato l'hardware (`Reboot failed -- System halted`);
un secondo POR dell'utente ha consentito il boot r9.

La r9 ha completato boot RAM con CRC kernel `513bfb27`, initramfs
`f5d95b2d`, DTB `e348d47e`. Prima della scansione, `--catalog` ha letto
RVatEur, RVWorld e Vaticana nel multiplex DABVatic: tre record ancora
**memorizzati**, non una nuova ricezione. La AutoSearch esplicita 0..40,
nel luogo nuovo con l'antenna della Radio4G e senza ricevitore indipendente,
ha completato Searching/Sorting/Stop in circa 42 s e riportato
`fresh_dab_total=57`, `search_counter=54`, exit 0. Il Play diagnostico
dell'indice 0 ha attraversato Sorting/Reconfiguring prima di Stop;
`signal_strength=0`. Il successivo `--catalog` ha enumerato 57 nomi
in quattro multiplex nominali: DABVatic (3), DAB+ RAI (12), SPACEDAB (16)
ed EMMEDAB (26). Sono metadati del DB appena ricostruito, non 57 ascolti
confermati.

Il campo `frequency_khz=229072` e stato restituito per **tutti** i 57
indici, anche cambiando multiplex: `GetFrequency` risponde sempre `0x22`
dopo il Play tornato a Stop. Il catalogo r9 non verifica quindi le frequenze
dei singoli servizi; non usare quel valore per attribuire un canale.
`dab-ui-test.sh 180` ha caricato 57 voci e concluso exit 0. Una seconda
finestra UI di 600 s ha concluso exit 0. Entrambe hanno `touch_reports=0`:
selezione, volume, mute, Stop e regressione FM **dalla UI** non sono
collaudati. Il gate `dab-audio-test.sh` ha aperto lo speaker sull'indice 0
per 10 s con T4B 2/raw 16/16, exit 0; la conferma uditiva r9 manca.
Il PCM di riferimento a tuner spento e ancora anomalo (mean absolute
32650,8 contro 2657,2 in Play), quindi non fornisce SNR o prova di audio
riconoscibile. `t4b-fm-smoke 87900 10` ha verificato controllo FM, tenuta
10 s e Stop ACK, exit 0, senza aprire gli speaker; strength raw 0 nel
nuovo luogo.

Stato finale: speaker 0/0 e Off, amplificatore spento/muto, GPIO DAB
sicuri, nessun processo tuner/audio residuo, eMMC non montata, `tainted=0`,
Linux in `System halted`. Nessun flash, `saveenv` o ClearDB. Confidenza alta
su boot/CRC, conteggio fresco e metadati letti; bassa sulle frequenze e
sull'ascoltabilita nel nuovo luogo. Il test discriminante piu semplice e
selezionare dalla UI r9 un servizio per ciascun multiplex con un operatore
presente, confermare audio, volume/mute/Stop e annotare gli stati; per la
frequenza servira una lettura durante Playing stabile o un ricevitore
Band III indipendente.

### Riprova UI r9 con alimentatore

Nella prima finestra DAB l'utente ha selezionato Radio1; subito dopo
`SET amp_power 1` la radio si e spenta senza panic o cleanup seriale. Era
alimentata solo a batteria. La causa resta indeterminata; non attribuire lo
spegnimento alla UI ne dichiarare la batteria sicuramente scarica. Collegato
l'alimentatore, un nuovo POR ha avviato la UI persistente preesistente. Dopo
spegnimento e altro POR, la cattura COM8 ha intercettato U-Boot: kernel e
DTB caricati in sola lettura dalla baseline eMMC avevano CRC `513bfb27` e
`e348d47e`; initramfs r9 trasferito in RAM aveva CRC `f5d95b2d`.

In questo boot `dab-ui-test.sh 600` non e riuscito a enumerare il catalogo:
il tuner oscillava tra Sorting e Reconfiguring e la lettura si e fermata
all'indice 0. Stop e cleanup sono riusciti. Per provare la UI senza ripetere
AutoSearch e stato ricaricato **in RAM** il catalogo di 57 nomi letto dal DB
dopo la scansione fresca precedente. Hash SHA-256 del TSV
`c97dd039e8504c7adb2e40c71c6ad71edd4feffbf654085b1eaa630c45138ce9`;
frequenze impostate a zero perche non verificate. Il conteggio di questa
finestra e **riutilizzato**, non una nuova misura di ricezione fresca.

La UI ha caricato 57 voci. Con alimentatore l'utente ha ascoltato Radio1
(`DAB+ RAI`, indice 3), confermato variazione reale del volume, mute/unmute
e Stop; la seriale mostra Stop ACK e GPIO amplificatore spenti. Ha poi
ascoltato FM 98,7 MHz dalla UI e confermato Stop. Sono stati selezionati
anche Radio2 e Rai Clas; l'utente riferisce che vari servizi funzionano, senza
una conferma audio separata per ognuno. Per 4 RADIO (`EMMEDAB`, indice 31)
l'audio era assente o disturbato: **nessuna promozione audio di EMMEDAB**.
Il primo tocco Stop ha soltanto riattivato il display spento; il secondo ha
fermato il player, con ACK. La finestra UI e terminata con exit 0, cleanup
audio confermato, `tainted=0`; nessun processo audio, eMMC non montata,
speaker 0/0 e Off, amplificatore e tuner in stato sicuro. `halt -f` ha
raggiunto `System halted`. Cattura locale:
`firmware/evidence/serial/2026-10-09T-dab-r9-ui-repeat/`.

Confidenza alta per ascolto Radio1 e regressione FM nello stesso boot;
moderata per altri servizi Rai; bassa per EMMEDAB e frequenze. Il test
discriminante piu semplice per EMMEDAB e ripetere ascolto con ricezione
stabile, annotando stato T4B e audio; per le frequenze serve una lettura
durante Playing stabile o un riferimento RF indipendente.

### App persistente dopo r9

Su richiesta dell'utente, la prova RAM riuscita e stata portata nella sola
app eMMC p10. Il binario ARM `2a00a4b497af04ae8384269af538f8175251077832dfe6386a54f20ccae7f6a7`
carica il catalogo da `/persist/app/dab-catalog.tsv` in modalita persistente;
in RAM usa ancora `/run/dab-catalog.tsv`. Il TSV salvato ha 57 voci derivate
dalla scansione precedente e frequenze 0 (*da verificare*), SHA-256
`c97dd039e8504c7adb2e40c71c6ad71edd4feffbf654085b1eaa630c45138ce9`.
Non e una nuova misura RF. `radio4g-app update` ha conservato U12
`30e5f7bd...ac9adb88` come `previous`, verificato la nuova release e
rimontato p10 `ro`. Al primo `start`: `DAB_CATALOG loaded=1 count=57`,
`UI_READY`, autoplay spento, `tainted=0`. Nella prova interattiva della
release persistente la seriale conferma `DAB_INDEX_CONFIRMED index=3`
(Radio1) e `FM_FREQUENCY_CONFIRMED khz=94200`; l'utente ha confermato audio
corretto da entrambe le sorgenti. Non attribuire 98,7 MHz a questa prova FM:
quella frequenza appartiene alla precedente finestra RAM. `radio4g-app stop`
ha restituito 0, `UI_AUDIO_CLEANUP release_confirmed=1`, GPIO tuner e
amplificatore sicuri, p10 `ro`, `tainted=0`. Un nuovo `start` ha ricaricato
57 voci con autoplay spento; la UI e rimasta in esecuzione. Il POR dopo
l'installazione non e stato ancora eseguito, quindi la persistenza del
catalogo e stata verificata tramite stop/start, hash su p10 e mount `ro`,
non tramite cold boot. [Procedura e hash](prototype_ui.md#aggiornamento-applicativo-dab-dopo-il-collaudo-ram-r9).
La cattura `firmware/evidence/serial/2026-10-09T-dab-r9-ui-repeat/` e stata
chiusa con `SHA256SUMS` verificato integralmente; `NOTES.txt` distingue la
fase RAM dalla successiva scrittura mirata su p10.

La cattura seriale `firmware/evidence/serial/2026-10-07T-dab-r8-r9-live/`
e stata armata e chiusa senza boot o trasferimento: l'utente ha rimandato
il collaudo live. La radio e rimasta spenta secondo l'ultima indicazione.

Esiti diagnostici: exit 10 indica zero dopo scansione completa, 11 servizio
non validato in Playing, 1 incompleta, 12 Stop non confermato, 130
interruzione e 20 cleanup non confermato. `dab-audio-test.sh` resta il gate
speaker separato; `--play-stored` usa il database memorizzato e non misura
nuovamente il numero di servizi ricevuti.
