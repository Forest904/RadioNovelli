# DAB

Con `consolidation-2` l'utente ha confermato scansione e ascolto.
L'ascolto è stato confermato anche prima dell'OTA successiva.
Restano da verificare riconoscimento DAB, Cancel e ritorno a FM sulla
stessa versione. [Qualifica e limiti RF](../peripheral-status.md#audio-e-sorgenti).

Sul boot temporaneo L01-L04 del 21 novembre 2026, scansione con antenna
estesa completata con zero servizi confermati dalla UI. Tre `DB_TOTAL`
sono zero; la traccia termina con cleanup, UART chiusa e tuner rilasciato.
p4/p10 RO e `tainted=0`. Nessuna nuova prova RF o audio DAB.

## App-only di osservabilita live, 21 novembre 2026

Update `76f8c59d...` installato dopo backup verificato (95/95 file), POR e
`printenv` R07; previous `c5c717e2...`, boot salvato invariato. Antenna
estesa; scan `0..40` completa in 44,4 s. Contatore: 130 campioni, ultimo e
picco zero; tre totali DB zero, enumerazione zero confermata dalla UI.
Traccia scanner salvata (`2207` eventi, `dropped=0`) ed esportata durante
la sessione: 273 TX e 273 risposte accettate, nessuna ignorata, readback GPIO
e rilascio tuner coerenti. Questo esclude per questa sessione un timeout o
una collisione UART osservabile come spiegazione dello zero; non prova
ricezione RF o stato interno del tuner. Ritorno FM 98,7 MHz udibile e Stop
confermati dall'utente; traccia player `157` eventi, `dropped=0`.
p4/p10 RO, `tainted=0`.
Archivio `firmware/evidence/serial/feature-live-20261121-01/dab-observability-20261121.tar.gz`,
SHA `1934285918732f2eae5762c88a8a4408998583e14deb4a76b8c6658ec7b5dac7`.

## Ripetizione live del 21 novembre 2026

Boot persistente R07, app `c5c717e2...`; antenna completamente estesa
confermata dall'utente. AutoSearch `0..40` ha visto Searching e terminale
in 37,3 s. T4B ha risposto ai comandi, `DAB_DB_TOTAL count=0` e
`DAB_ENUM_COMPLETE count=0`, confermati dalla UI. Nessun servizio fresco
per provare Play/audio; nessun ClearDB. Dopo la prova p4/p10 RO e
`tainted=0`. La causa dello zero e la ricezione DAB restano non conclusive.
Il bundle di osservabilita `76f8c59d...` non era installato, percio questa
sessione non contiene le nuove tracce GPIO/UART per epoca.
Cattura `firmware/evidence/serial/feature-live-20261121-01/`.

Il bundle diagnostico app-only `76f8c59d...` era pronto offline dal 5 novembre;
gate R07/R06 PASS, 93/93 host e ARM riproducibile.
[Payload, identita e limiti della verifica](application.md#bundle-app-only-osservabilita-tuner-del-5-novembre-2026-solo-offline).
L'installazione e il live successivi sono registrati sopra.

## Passaggi di proprieta FM/DAB, successore offline del 5 novembre

Estesa la strumentazione al player FM/DAB e alla scansione FM. L'arbitro
esistente resta l'unico coordinatore applicativo: nessun nuovo gestore
antenna, processo o lettore UART. Player e scanner conservano lock UART
prima dei GPIO, cleanup e conferma di rilascio; un lease incerto impedisce
nuove acquisizioni. Sono aggiunti osservatori, non nuove policy di priorita.

Il player registra startup/step della sequenza, GPIO richiesti e letti,
TX/RX e classificazione delle risposte anche durante RDS FM e qualita DAB,
Stop, cancel della transazione e risultato del cleanup. La traccia e
esportata sul thread audio dopo chiusura UART/mixer, prima del risultato
terminale verso il player. In errore/cancel la riserva del recorder preserva
gli eventi di cleanup anche dopo saturazione durante un ascolto lungo.
La traccia descrive il comportamento corrente: Stop con query gia
trasmessa puo invalidare UART e impedire un ACK Stop; non viene modificata
questa policy per ottenere una traccia apparentemente piu positiva.

### Correlazione e conservazione

- `TUNER_LEASE`: tempo monotono ns, service, event, generation, token e mask.
  Service 0=scanner, 1=player; event 0=granted, 1=release requested,
  2=released, 3=uncertain. I callback core non eseguono I/O: il logger e
  collegato dalla composizione Linux.
- `TUNER_LEASE_DENIED`: generation del richiedente, result, blocker,
  conflict mask e token del proprietario bloccante. Result 1=pending,
  2=stale, 3=suspended, 4=invalid; blocker=SERVICE_COUNT significa nessun
  proprietario specifico. Copre request/retry dell'arbitro; i retry identici
  del medesimo richiedente sono deduplicati. Non rappresenta ogni intenzione
  UI scartata prima di arrivare all'arbitro.
- `TUNER_PLAYER_SESSION`: PID, sessione monotona ns, request, modo e target.
  Il request iniziale coincide con la generation del lease player.
  `TUNER_PLAYER_STOP_REQUEST` collega request iniziale e request di Stop:
  il cambio request non cambia retroattivamente la generation del lease.
- `TUNER_SCAN_SESSION`: PID, sessione, mode, generation e token copiati
  dal runner prima di creare il thread. Mode 0=FM scan, 1=DAB read,
  2=DAB AutoSearch. Un driver standalone senza arbitro puo riportare zero
  per token/generation: non inventare un lease applicativo.
- L'header `DAB_TRACE_V2` ora riporta PID/session/owner; seriali UART restano
  nei record COMMAND/EXPECT/TX/RX e risposte. Session e una correlazione
  host, non un identificatore trasmesso al T4B e non risolve la freschezza.

Il percorso storico `/run/radio4g-dab-trace.log` contiene l'ultimo scanner
terminato, anche FM. Otto slot `radio4g-scan-trace-0..7.log` conservano gli
scanner precedenti tramite hard link; otto slot separati
`radio4g-player-trace-0..7.log` conservano i player. Rotazione per avvio
sessione, locale al processo: dopo riavvio o piu di otto sessioni i file
possono essere sostituiti. I log `*_SESSION` e l'header identificano quale
sessione e in ciascun file. Raccogliere insieme tracce e log app prima del
POR. L'export scanner continua a funzionare anche se il link di storico
fallisce, con marker esplicito. Allocation/export failure non autorizzano
nuovi proprietari e non cambiano l'esito hardware.

### Contratti di transizione verificati offline

[Audit riproducibile](../../../tools/ram-test-6.18/dab/audit-tuner-handoff.py):
scanner, player, arbiter e UART reali; PTY locale e GPIO/mixer simulati.
Il peer ritarda risposte per lasciare transazioni effettivamente pendenti.

1. DAB Searching con contatore pendente: richiesta concorrente respinta
   dall'arbitro, Cancel drena la risposta, Stop/cleanup, raccolta worker e
   rilascio del token; poi FM puo acquisire.
2. FM con query RDS pendente: scanner bloccato dal token player; Stop e
   cleanup precedono l'acquisizione della scansione DAB.
3. Cancel e nuova ricerca: un secondo start mentre il worker e running e
   respinto; dopo raccolta e release confermata partono due sessioni DAB
   successive con token distinti.
4. Fallimento GPIO nel cleanup del player: stato FAULT/LEASE_UNCERTAIN,
   nuovo Play rifiutato e scanner ancora bloccato. La chiusura della UART
   non viene scambiata per conferma dell'arbitro.

Il test controlla anche presenza delle tracce GPIO/TX/RX/Stop/rilascio e
dei collegamenti request/session/lease. Le prove non qualificano ricezione,
tempi hardware, prestazioni della scrittura su /run o resistenza a POR.

Esito finale: **93/93 test host dell'app PASS**; **12/12 scenari handoff
PASS** (quattro su host, ASan/UBSan e ARM/QEMU), incluso controllo esplicito
del comando qualita DAB `0x48` nella traccia finale. Gli intervalli di
acquisizione/chiusura UART risultano non sovrapposti in tutte le dodici
sessioni di test. Verificati anche observer dei dinieghi pending/stale e
regressioni player, scanner, board, sequenza e runtime.

Dossier finale (`firmware/ui-prototype/tuner-handoff-20261105-03/README.txt`, archivio locale)
con report, log, tracce, sorgenti e manifesti. Build ARM canonica offline
`proposed-2gib` con CID/UUID corretti; SHA-256 ELF
`76f8c59dd97d73a2592eb7e25e0fca9ac9bb7f0cd69d0b529bd49acb1b50312b`.
Nessun gate completo di release o installazione. La suite 93/93 precede
la sola asserzione aggiuntiva sulla qualita nel test handoff, verificata
poi nel giro finale 12/12 e ricompilata con i builder canonici. I 75
confronti byte del dossier scanner precedente non sono nuove prove del
player e conservano il proprio snapshot. Nessuna causa RF attribuita.

## Osservabilita del worker corrente, 5 novembre 2026, solo offline

Il worker DAB corrente integra una traccia di startup, ricerca e cleanup e
la query del contatore intermedio `01/14` durante Searching. Non riproduce
la sequenza r9: restano apertura UART prima dei GPIO, attese 100/100/5000 ms,
Reset `00`, pausa 1 s, Ready/versione, volume 2 e AutoSearch `0..40`.
L'unica nuova interrogazione funzionale e `01/14`, read-only, dopo ogni
stato Searching; introduce un round-trip e cambia i seriali/tempi successivi.
Non e una modifica puramente passiva e non e una correzione dimostrata del DB=0.
Nessun Play/ClearDB aggiunto, nessun accesso radio, installazione o nuova
prova RF. L'app installata resta `c5c717e2...`; i sorgenti modificati sono
un successore offline, non un payload gia collaudato.

### Dati registrati e lettura

Il [worker](../../../app/src/platform/tuner/fm_scan.c) usa il
[recorder](../../../app/src/platform/tuner/t4b_trace.h) solo per DAB
(ricerca e rilettura). Il trasporto alimenta l'osservatore opzionale delle
transazioni, senza cambiare la scelta delle risposte accettate.

| Evento | Significato dei campi a/b/c e dei byte |
| --- | --- |
| `TUNER_ACQUIRE_BEGIN/END` | Intervallo apertura/lock/configurazione; END: successo, fd, errno su fallimento |
| `UART_CONFIGURED` | Apertura conclusa: 115200, 8 bit, parita assente; configurazione corrente 8N1 |
| `PREFLIGHT_GPIO` | Pin, valore letto (-1 se lettura fallita), valore atteso |
| `GPIO_REQUEST/READBACK` | Pin e livello richiesto; readback: pin, livello (-1 se fallito), ms dalla richiesta completata |
| `WAIT_BEGIN/END/CANCEL` | Attesa richiesta, tempo iniziale oppure trascorso; timestamp monotono per ogni evento |
| `COMMAND`, `EXPECT`, `EXPECT_LENGTH` | Frame richiesto completo e seriale/deadline; famiglia/opcode/seriale attesi, limiti lunghezza |
| `TX_WRITE/RX_READ` | Byte realmente scritti/letti; a=risultato syscall, b=errno, c=seriale della transazione pendente |
| `ACCEPT_REPLY/ACCEPT_NAK` | a/b/c=seriale/famiglia/opcode ricevuti; data=payload |
| `IGNORE_SERIAL/OPCODE/LENGTH` | Frame valido escluso e motivo, con seriale/famiglia/opcode/payload ricevuti |
| `UNCONSUMED_RX` | Byte gia letti ma non consumati dopo risposta/timeout; non inventa una classificazione di frame |
| `SEARCH_STATE` | Stato, ms dall'ACK AutoSearch, seriale |
| `SEARCH_COUNTER` | Ultimo valore, massimo osservato, numero di letture valide |
| `DB_TOTAL` | Totale BE32 dal tuner, seriale: ciascuna delle tre letture e distinta |
| `CLEANUP_BEGIN`, `TUNER_RELEASE`, `WORKER_RESULT` | Inizio cleanup; ownership acquisita/GPIO sicuri/fd finale; complete/failed/count |

I numeri GPIO sono quelli di `board_control_t` in `platform/board_port.h`:
amp power/fault/unmute 0/1/2, speaker L/R 3/4, tuner enable/power/reset 5/6/7.
`TUNER_RELEASE` riguarda GPIO e fd/lock UART, non il rilascio dell'arbitro
applicativo. Il runner registra separatamente nel log app
`DAB_LEASE_ACQUIRED`, `DAB_LEASE_RELEASE_BEGIN/END` e il fallimento di avvio
del worker, con token e tempo monotono. La raccolta del worker e il rilascio
logico restano successivi alla sua conclusione.

`DAB_RF_COUNTER` nel log app conserva ogni lettura valida, con seriale,
tempo, ultimo valore, massimo e numero di campioni; il riepilogo prima del
totale ha `final=0`. Zero valido, NAK e timeout sono distinti:
NAK produce `DAB_RF_COUNTER_UNAVAILABLE` e consente la ricerca; timeout/I/O
fallito interrompono il percorso, conservano il cleanup e non pubblicano
un totale zero completo. Cancel drena la transazione pendente prima di Stop.
Se il worker esce prima del riepilogo, i campioni precedenti restano nei log.
Il contatore e un byte di avanzamento del modulo: non rappresenta una lista
di servizi gia validata e un successivo totale zero non prova da solo che
l'app abbia scartato dei servizi.

### Conservazione e limiti della traccia

32768 record da massimo 64 byte ciascuno, RAM limitata (meno di 4 MiB),
256 record riservati al cleanup. Nessun file I/O nel recorder durante le
transazioni; byte lunghi suddivisi in record consecutivi. `dropped` segnala
esplicitamente la saturazione: non presentare una cattura tronca come completa.
I log sintetici gia presenti e quelli del contatore continuano su stderr.

Dopo cleanup e chiusura UART il worker esporta, tramite temporaneo 0600 e
rename, **`/run/radio4g-dab-trace.log`**, poi segnala done. E l'ultima sessione
DAB terminata, sostituita dalla ricerca/rilettura successiva: esportarla
prima di un nuovo tentativo. `DAB_TRACE_RESULT` comunica salvataggio,
percorso, record e perdite; allocazione/output falliti non cambiano l'esito
funzionale della ricerca. Il log sintetico dell'app conserva anche i campioni
dei tentativi precedenti. `RADIO_DAB_TRACE_DIR` cambia la directory per i
test offline; il default /run e volatile, senza scritture eMMC.

L'export resta sul worker e precede done, quindi la UI non esegue join su
un worker ancora impegnato nella scrittura. La traccia non sopravvive a
crash/POR prima dell'export. I timestamp RX rappresentano il momento di
registrazione dopo read in userspace, non l'arrivo elettrico dei byte.
Non c'e secondo lettore UART, flush aggiuntivo o recupero delle risposte
tardive: quei limiti restano visibili, non corretti da questa modifica.

### Verifica offline conclusa

Dossier locale (`firmware/ui-prototype/dab-observability-20261105-02/README.txt`, archivio locale)
con sorgenti LF, hash, ELF, log e archivi delle tracce/peer; manifesto
`SHA256SUMS`. Sorgenti confrontati con il working tree prima dell'export.

- Suite app: **90/90 host PASS**; dopo gli ultimi marker del lease, rebuild
  e tre controlli pertinenti runner/trace/intenzioni UI ancora PASS.
- Worker e trasporto reali, peer PTY indipendente: **25 casi per ciascuno
  di host, ASan/UBSan e ARM/QEMU, 75/75 PASS**. TX/RX del recorder coincidono
  byte per byte con quelli del peer in tutte le 75 sessioni.
- Incluso contatore 57 seguito da tre totali zero: il dato intermedio resta
  nella traccia e nel log, il catalogo finale e zero, senza Play. Inclusi
  NAK, timeout e Cancel sul contatore e risposte ignorate per seriale,
  opcode o lunghezza; i byte residui dopo una risposta sono osservabili.
- **18 casi timeline host PASS**, compresi limiti di freschezza riprodotti;
  cinque startup mirati PASS (normale, NAK Ready, versione errata, Cancel
  GPIO, timeout stato). Non costituiscono correzione di quei limiti.
- Recorder: chunk RX, overflow dichiarato, riserva cleanup ed export
  impossibile verificati su host, ASan/UBSan e ARM/QEMU.
- Builder ARM canonico completato con `proposed-2gib` e CID/UUID della
  nuova unita. ELF offline SHA-256
  `1a87ee826dcdfb79c4b41b0417ace4b10c35f7ec2c1ddb872dd1e0fcd8ad1b3c`.
  La prima compilazione di controllo usava il default legacy; non e questo
  ELF finale. Nessun bundle installabile o gate completo di release R07
  eseguito per il successore.

Il primo giro PTY e conservato in WSL come `dab-observability-20261105-01`:
tre assertion di test pretendevano RX anche nel caso Reset senza risposta.
Corretta l'aspettativa, il giro definitivo `-02` passa. Build, snapshot e
verifiche finali sono in `dab-observability-build-20261105-01`, confronti
timeline/startup in `dab-observability-extra-20261105-01`, tutti sotto
`/home/lucap/radionovelli-6.18`. Nessuna nuova evidenza RF/live.

**Aggiornamento del 4 novembre 2026:** autorizzati payload app-only e prova
guidata DAB, Cancel/Stop e ritorno FM, con antenna estesa confermata e consenso
prima di Play/ascolto. Gate completo R07/R06 PASS per l'app `c5c717e2...`,
profilo corretto p10 2 GiB/p4 3616 MiB; bundle installato e prova live conclusa.
[Hash, compatibilita e recupero](application.md#aggiornamento-app-only-dab-del-4-novembre-2026).
La build mirata `8807c065...` sotto era `legacy-350m`, non il payload corrente.
Prima scansione live app-only con antenna estesa: `0..40`, terminale in
43,7 s, totale 0 in tre letture e doppia enumerazione vuota; rilettura
successiva ancora 0. Stop ACK e cleanup sicuri; UI «Nessun servizio DAB
disponibile». Cancel ripetuto durante Searching: Stop ACK, cleanup
`safe=1 cancelled=1 failed=0`, p4/p10 RO e tainted=0. UI mostra
«Errore non verificato, rileggi i servizi prima dell'ascolto», limite di
presentazione dopo Cancel. Nessun servizio fresco o Play/ascolto DAB;
FM 98,7 MHz udibile confermata dall'utente e Stop riuscito. Log UI completo
esportato, 83/83 file dati ricostruibili, boot R07 salvato invariato e halt
finale sicuro. [Log, versione e hash](application.md#aggiornamento-app-only-dab-del-4-novembre-2026).
Servizi trovati sarebbero evidenza funzionale, non prova della causa del vecchio
DB=0. Nessun ClearDB automatico, L01-L04 o misura fisica.
Prossimo discriminante software interno: TX/RX e tempi dell'unico owner tuner
fra startup, Searching, tre totali e cleanup. La prova corrente non cattura
i byte RX grezzi e non attribuisce lo zero a RF, parser o risposte tardive.

**Decisione precedente, 4 novembre 2026: riaperta la sola indagine offline.**
La richiesta successiva supera la sospensione dell'indagine software;
collaudi hardware ancora sospesi, nessuna connessione alla radio o avvio
L01-L04. Ricezione/audio e causa del DB zero live restano NON CONCLUSIVI.
Le procedure live sotto richiedono un incarico separato.

## Fault del worker e riesame dei test, solo offline

Ripartenza da `eade2bc`, Git/diff iniziali puliti: la patch di isolamento
della sezione successiva era gia committata. **La causa live di DB=0 sul
candidato `p4-6588a40f203526c6` resta indimostrata.** Questa prosecuzione
corregge un errore di segnalazione nel cleanup e due controlli incompleti
nei test. Nessuna modifica al candidato conservato, bundle, sistema della
radio o boot R07; nessuna connessione, misura fisica, L01-L04 o commit.

### Difetto riprodotto prima della patch

Il nuovo [peer indipendente](../../../tools/ram-test-6.18/dab/audit-worker-faults.py)
usa il [driver PTY](../../../tools/ram-test-6.18/dab/test-scan-timeline.c):
worker pthread, trasporto, parser e clock reali, solo pathname UART e GPIO
sostituiti. Il peer Python codifica separatamente i frame e registra tutti
i byte trasferiti. I suoi tempi Searching/terminale sono sintetici, non un
modello di DSP/RF. Il controllo positivo enumera due identita diverse in
entrambe le passate; il controllo vuoto termina correttamente con zero.

| Stimolo | Prima | Dopo |
| --- | --- | --- |
| Cancel, poi nessuna risposta a Reset, Ready, versione, AutoSearch, stato o totale | Sei casi: `complete=0 failed=0 cancelled=1 released=1`, zero Stop trasmessi, nessun marker Stop non confermato | `failed=1`, marker `FM_SCAN_STOP_UNCONFIRMED`, ancora zero Stop e cleanup GPIO/rilascio eseguiti |
| Timeout stato senza Cancel, o prefisso troncato prima del totale valido | Errore funzionale gia presente; manca il marker Stop non confermato | Stesso errore, ora marker presente |
| Cancel con ACK AutoSearch entro deadline | Attesa risposta in-flight, poi Stop | Invariato: nessun retry o flush anticipato |

Nel cleanup `stop_confirmed` partiva da vero; con `uart.failed` il ramo Stop
era saltato e Cancel mascherava anche `!okay`. La patch lo rende falso
quando il worker possiede il tuner ma il trasporto e fallito. Non tenta
comandi su un trasporto invalido, non anticipa la chiusura UART e non
trattiene il lease dopo cleanup GPIO confermato e reaping. `released=1`
descrive quel contratto software, **non** un ACK Stop o una misura delle
rail. Il difetto non pubblica uno zero completo e non spiega la scansione
live conclusa: riguarda affidabilita dell'esito e della diagnosi su Cancel.

### Enumerazione, framing e copertura precedente

La matrice nuova verifica anche NAK stato/Stop, totale fuori capacita,
totale cambiato, identita cambiata fra passate, duplicati, UTF-16 malformato,
risposta totale troppo corta seguita da quella valida e rumore prima del
frame. Gli errori di enumerazione non diventano un catalogo vuoto completo;
un NAK Stop dopo enumerazione lascia `complete=1 failed=1`, che il runner
esclude dalla pubblicazione. Nessuna conversione riprodotta da totale
positivo valido a zero nel parser corrente.

Un prefisso `fe 01 13 77 01 00` dichiara invece un payload di 256 byte,
ammesso dal framing ma incompleto: assorbe la risposta totale valida che
segue e porta a timeout. E un limite riprodotto, **non corretto**, distinto
da zero completo. Il vecchio test di rumore/lunghezza fuori limite non
copriva questo caso. Cercare indiscriminatamente un nuovo `fe` nel payload
non e una correzione valida, poiche quel byte e ammesso nei dati. Non ci
sono prove che questo prefisso fosse presente nel live.

Il [controllo per mutazione](../../../tools/ram-test-6.18/dab/audit-reset-guards.py)
ha inoltre trovato una lacuna in `dab_scan_test.c` e `test-startup-worker.c`:
il divieto commentato come ClearDB verificava `01/05`, cioe StopSearch.
L'header locale `firmware/ram-test-6.18/dab-research/pidab/oceanus.h` distingue
Reset `00/01` con payload `00` (reboot), `01` (ClearDB e reboot), `02`
(ClearDB); il vecchio `t4b-dab-probe.c` conferma l'uso esplicito di `01`.
Copie isolate del worker mutate a `01` e `02` superavano entrambi i test:
quattro falsi negativi. Dopo le asserzioni sul payload esatto, entrambe le
mutazioni sono respinte dal guard specifico, mentre `00` passa. Il sorgente
di prodotto non e stato mutato: continua a inviare Reset `00`. I peer Python
timeline e fault controllano gia quel payload sul filo indipendentemente.

I precedenti 102 PASS startup restano validi per gli stimoli eseguiti, ma
non dimostravano ne il rifiuto di Reset distruttivi ne Cancel seguito da
timeout. Il replay storico ricodifica risposte decodificate: non verifica
prefissi mancanti, tempi o startup DSP. Non viene presentato qui come una
nuova riproduzione binaria del candidato.

### Pipeline OS/app e limiti causali

Riesaminati init/boardctl, prenotazione UART e cleanup scanner/player,
coordinamento e pubblicazione nel `fm_catalog_runner`, startup MCU,
framing/transazioni, scan e doppia enumerazione. L'inventario ripetuto dei
sistemi conservati conferma 1.302 entry identiche, 12 cambiate, 73 aggiunte,
5 rimosse fra r9 e candidato. E confronto statico: non prova scheduling,
assenza di concorrenti live o effetti del driver i.MX. La patch `flock`
resta cooperativa; FIFO GPIO e programmi storici esterni non acquisiscono
automaticamente quel lease. Nessuna nuova correzione OS o di alimentazione
giustificata da questi test.

Ready e MCU `0.0.8.10` non attestano DSP/RF: le query Boot/ASP/All/Module
elencate nell'header non forniscono qui un contratto qualificato dei payload.
Restano invariati attese golden, GPIO, UART5 PIO 115200 8N1, volume e FM.
Le collisioni di epoca gia riprodotte sotto restano aperte; la nuova patch
non ne corregge la freschezza. Il live antenna estesa resta Searching a
+80 ms, terminale a +36.422 ms, totali seriali 128/130/132: nessun RX grezzo
contemporaneo disponibile per attribuire lo zero a quelle vulnerabilita.

### Prove e prossimo discriminante

Dossier locale (`firmware/ui-prototype/dab-worker-faults-20261104-delivery/README.txt`, archivio locale)
conserva sorgenti, comandi, report, log e byte PTY prima/dopo, compresi i
tentativi incompleti. Baseline (`firmware/ui-prototype/dab-worker-faults-20261104-delivery/before/report.json`, archivio locale):
12/20 casi PASS, sei FAIL funzionali Cancel/timeout e due FAIL del marker.
Dopo (`firmware/ui-prototype/dab-worker-faults-20261104-delivery/after/report.json`, archivio locale):
**60/60 casi** su host, ASan/UBSan e ARM/QEMU, tre build. Il caso prefisso
troncato passa riproducendo il limite, non la sua correzione.
Mutazioni prima (`firmware/ui-prototype/dab-worker-faults-20261104-delivery/guards-before/report.json`, archivio locale)
e dopo (`firmware/ui-prototype/dab-worker-faults-20261104-delivery/guards-after/report.json`, archivio locale):
quattro omissioni dimostrate, poi **6/6 verifiche PASS**, incluse le due sane.

Regressioni (`firmware/ui-prototype/dab-worker-faults-20261104-delivery/validation/report.json`, archivio locale):
**89/89 host**, builder ARM canonico, confini e quattro contratti ARM/QEMU
(UART, scanner/player PTY con ritorno FM, DAB scan e identita) PASS.
Startup (`firmware/ui-prototype/dab-worker-faults-20261104-delivery/startup/report.json`, archivio locale):
**102/102** casi ricompilati con/senza tracing.
Ownership (`firmware/ui-prototype/dab-worker-faults-20261104-delivery/ownership/report.json`, archivio locale):
**36/36** esperimenti, comprese tre riproduzioni del limite `late-session`.
Nessun nuovo gate R07/R06 completo. ELF ARM non installato:
`8807c065196237a91b1f66e9ce034a5374961c16d197b5a8a5b9832905ef7fde`.
Il riesame finale (`firmware/ui-prototype/dab-worker-faults-20261104-delivery/review.json`, archivio locale)
verifica peer identico prima/dopo, sorgenti compilati concordi e manifesti
del candidato e della cattura live; le evidenze precedenti restano conservate.

Il prossimo discriminante resta una traccia software interna dell'unico
proprietario, da apertura/startup a totali e cleanup, con byte RX/TX,
seriali, code, tempi, PID/CapEff e GPIO richiesti/readback. Solo una futura
sessione separatamente autorizzata puo acquisirla sulla radio: non e stata
eseguita qui. Se tutti e tre i payload freschi sono `00000000`, il decoder
non sta trasformando un totale positivo; occorre discriminare stato MCU/DSP
e andamento interno della ricerca. Un timeout o un rilascio GPIO senza ACK
Stop deve ora restare esplicito, senza ClearDB, retry mutanti o attese
arbitrarie. Nessun requisito di misure fisiche per questa diagnosi interna.

## Isolamento delle sessioni e verifica dello schema

La prosecuzione offline individua difetti reali di ownership, con FAIL prima
della modifica e PASS dopo sullo stesso stimolo PTY. **La causa del DB zero
del candidato live resta indimostrata.** Il working tree ora contiene una
patch di prodotto; il candidato `p4-6588a40f203526c6`, i bundle conservati e
il boot persistente non sono modificati. Nessuna connessione alla radio,
L01-L04, ClearDB o misura fisica. La richiesta corrente esclude multimetro,
oscilloscopio e misure esterne: i prossimi discriminanti sono software interni.
I richiami a riferimenti RF nelle sezioni storiche non costituiscono il piano
operativo corrente.

### Difetti dimostrati e correzione

| Caso indipendente dal modello RF | Prima | Dopo |
| --- | --- | --- |
| Due `open()` conclusi prima dei rispettivi `TIOCEXCL`, utente non privilegiato | Due proprietari accettati | Un solo proprietario |
| Secondo proprietario con `CAP_SYS_ADMIN` | Apertura accettata; la sua chiusura rimuove anche l'esclusivita TTY del primo | Apertura rifiutata, esclusivita del primo conservata |
| Scanner respinto all'apertura | Cleanup scrive tre GPIO e abbassa POWER dell'altro proprietario | Nessuna scrittura GPIO |
| Player FM respinto | GPIO/mixer modificati prima di tentare UART: 19 scritture GPIO, tre operazioni mixer, POWER del proprietario abbassato nel test | Prenotazione prima degli effetti hardware; zero GPIO/mixer |
| Rilascio del player | UART chiusa prima dei tre GPIO di spegnimento; nuova apertura possibile durante ciascuno | Prenotazione mantenuta fino al termine del cleanup GPIO |

`TIOCEXCL` non e un lock interprocesso sufficiente: nel kernel locale
6.18.52 `drivers/tty/tty_io.c` ammette l'apertura con `CAP_SYS_ADMIN`, e
l'ioctl non rifiuta due fd gia aperti. Il launcher persistente avvia l'app
come root senza una riduzione delle capability identificata nel percorso
esaminato. **Non abbiamo una cattura di CapEff o dei concorrenti del live**:
root da solo non dimostra che quella collisione sia avvenuta.

La patch aggiunge `flock(LOCK_EX|LOCK_NB)` sul fd UART prima di esclusivita,
termios e flush. Chi perde non configura, non svuota e non esegue `TIOCNXCL`
sul proprietario. Non ci sono lockfile persistenti. Il player prenota il fd
(`CONFIG_FILE_LOCKING=y` verificato nei kernel conservati r9 e candidato)
prima dei GPIO/mixer, ma configura 115200 8N1 ed esegue il flush nella fase
startup preesistente, prima di Reset. L'apertura fisica del fd e quindi
anticipata: il PTY non qualifica gli effetti di apertura del driver i.MX.
Scanner e player mantengono ownership durante il cleanup; un'apertura negata
non autorizza lo spegnimento dell'altro. Stop/cancel, attese golden, comandi
Reset/Ready/versione, livelli audio e AutoSearch restano quelli esistenti.
Un timeout di cleanup resta un errore, non una prova di hardware sicuro.

### Riproduzione fino ai servizi

Il [peer concorrente](../../../tools/ram-test-6.18/dab/test-concurrent-workers.py)
avvia **due processi scanner reali**, con UART/transazioni/clock reali e un
solo PTY. Implementa il framing separatamente; dopo AutoSearch il suo DB
diventa positivo a +2 s, salvo un vero Stop ricevuto prima. I GPIO stub non
modificano il DB simulato. Nessun ACK vecchio viene iniettato.

Il secondo processo parte dopo che il primo ha consumato Searching; viene
cancellato dopo l'apertura, prima del proprio startup. Prima della patch
manda realmente Stop sul PTY: il primo vede terminale e tre totali zero
**freschi**, pubblica `complete=1 failed=0 count=0`. Nel caso conservato Stop
arriva a +56,318 ms dalla ricerca. Senza contendente legge ed enumera un
servizio. Con la patch il contendente fallisce senza TX o GPIO; la stessa
scansione primaria completa la doppia enumerazione positiva. Questo dimostra
una catena causale sintetica completa, non solo una collisione teorica.
Non riproduce i 36,422 s live e non dimostra un secondo processo su quella
unita. I tempi e il comportamento RF del peer sono costruiti per il test.

I [test di ownership](../../../tools/ram-test-6.18/dab/test-session-ownership.c)
usano ioctl/flock/PTYS Linux effettivi. Il test di race sincronizza due open
gia riusciti; i controlli su GPIO/mixer e cleanup eseguono il player reale.
La baseline del solo player e isolata con trasporto gia corretto, ma
`fm_linux.c` ancora precedente: distingue il difetto del player dal lock.
Il crash test dimostra rilascio del lock dopo SIGKILL e riapertura da root,
non cleanup GPIO o stato sicuro del modulo dopo un crash.

### OS, applicazione e limiti dell'isolamento

Il lease di dominio e la generation proteggono le operazioni dentro l'app;
non sono un mutex fra processi. Il lock del launcher protegge il suo percorso
di avvio, non un binario lanciato direttamente. Gli script diagnostici
storici hanno controlli processo/fd e lock propri: controlli seguiti da
apertura restano soggetti a race e non condividono questa prenotazione.
Non e stata trovata una violazione autonoma dell'arbiter in-process nei
percorsi esaminati; questo non esclude gli altri percorsi interprocesso.

`flock` e cooperativo e riferito all'inode: vecchi binari, accessi root che
ignorano il lock, alias con inode distinti e scritture GPIO esterne non sono
esclusi dalla patch. Non attribuire protezione universale a questo intervento.
Inoltre, dopo chiusura/riapertura il seriale riparte: un test separato invia
la risposta Reset della prima sessione **dopo** flush e TX della seconda e
dimostra che viene ancora accettata. Questo test passa quando riproduce il
limite noto; non e una correzione della freschezza. Nessun flush proposto
come soluzione dell'epoca MCU/DSP.

### Riscontro dello schema e inizializzazione MCU/DSP

Controllati visivamente i fogli 7, 8, 16, 24, 25 di
[RN_BOARD](<../../../hardware/10. Board/10.4 rn_board.pdf>) e incrociate le
net con `hardware/3. DOC_17LK10401B_RN_BOARD_V4/OTHER/NEUTRAL-RN_BOARD_04.txt`.
Sono fonti del progetto, non verifica dei componenti montati sulla specifica
unita. Render, estrazioni e hash sono conservati nel dossier locale.

| Segnale/percorso | Collegamento documentato | Conseguenza per la diagnosi interna |
| --- | --- | --- |
| Alimentazioni | Q67/Q66/L87 verso 3V3_RTC_DAB; Q74/PWR15_EN verso 3V3_DAB; U70 genera 1V2_DAB; jumper J55/J63 | POWER_ON non dimostra un ciclo completo delle rail |
| PWRON / POWER_ON | CPU J43-47, Q68, J59-7 attivo basso; nota hold 5 s | Preservare polarita e attesa golden; readback GPIO misura la richiesta, non la rail |
| Reset / NMI | Reset CPU J43-51 a J59-11, pull-up R660 alla rail RTC; NMI J59-13 con R661 alla rail principale | Non inventare un reset DSP indipendente accessibile da Linux |
| PWR15_EN / RES_OUT | J59-6 controlla Q74; J59-10 con pull-up R651, nessuna net verso CPU nel netlist | Nessun feedback GPIO diretto di queste due condizioni |
| UART | CPU J42-83/81 tramite R694/R695 a UART0; R693/R696 verso UART1 marcati NM | La dicitura FW UPDATE non prova modalita bootloader; nessun RTS/DTR collegato a Reset/POWER_ON in questo percorso |
| I2C DAB | R654/R655 marcati NM isolano il ramo etichettato 0x20 da I2C1 | Non inferire un accesso software al modulo dal solo indirizzo sul foglio 8 |
| Audio | LOUT/ROUT tramite filtri e R691/R690 a INB1/INB2 del MAX98089 | Conferma il percorso analogico golden; un errore mixer non spiega da solo totali UART zero |
| MCU/DSP | Foglio 25 rappresenta T4B-6D60CDB come modulo, senza schema interno | Ready e versione MCU non certificano DSP/RF, clock o memoria interna inizializzati |

Gli header locali elencano query Boot/ASP/All/Module oltre alla versione MCU,
ma non qualificano il payload e il supporto del firmware montato. Non sono
stati aggiunti comandi di inizializzazione o retry sulla base dei soli nomi.
UART5 PIO, pinmux e configurazioni kernel confrontati nel dossier precedente
restano senza una collisione statica dimostrata; cio non certifica il runtime.

### Prove conservate e riesame

Dossier locale (`firmware/ui-prototype/dab-session-isolation-20261104-delivery/README.txt`, archivio locale):
baseline fallite, controlli puliti, sorgenti esatti, log e byte PTY, hash,
render dello schema e tentativi intermedi conservati senza sostituzione.

- Matrice finale (`firmware/ui-prototype/dab-session-isolation-20261104-delivery/final/report.json`, archivio locale):
  **36/36 esperimenti**, sei build; host, ASan/UBSan e ARM/QEMU. Include tre
  riproduzioni del limite `late-session`, non una sua correzione. Una matrice
  precedente completa di 36 esperimenti passa anch'essa. Nei dodici casi
  contesi delle due matrici il secondo processo risulta realmente lanciato
  e respinto; il controllo non puo passare per assenza del contendente.
- Baseline con lo stesso peer finale (`firmware/ui-prototype/dab-session-isolation-20261104-delivery/before/final-peer-check/report.json`, archivio locale):
  pulito PASS, conteso FAIL con zero completo; due ulteriori riproduzioni
  precedenti della catena fino a zero conservate. Il primo tentativo aveva
  avviato il contendente troppo presto e prodotto timeout: non e contato
  come riproduzione dello zero.
- Regressioni canoniche (`firmware/ui-prototype/dab-session-isolation-20261104-delivery/validation/report.json`, archivio locale):
  **89/89 host**, build ARM, quattro contratti ARM/QEMU ricompilati (UART,
  scanner/player PTY con ritorno FM, DAB scan, identita) e confini PASS.
  Non e un nuovo gate R07/R06 completo. ELF non installato
  `120c552ae43ddc3acb5cb1efff7007d58eb7515d5f77a03d5d48430b4cf2e4ed`.
- Timeline (`firmware/ui-prototype/dab-session-isolation-20261104-delivery/timeline/report.json`, archivio locale):
  **66/66** esperimenti ripetuti sui sorgenti modificati, compresi i falsi
  zero avversi ancora attesi. Replay parser (`firmware/ui-prototype/dab-session-isolation-20261104-delivery/replay/report.json`, archivio locale):
  **4.291 risposte**, cinque totali 57 e controlli di seriale errato, su
  host/sanitizer/ARM. Nessuna nuova equivalenza binaria col candidato.
- Riesame (`firmware/ui-prototype/dab-session-isolation-20261104-delivery/review.json`, archivio locale):
  sorgenti finali corrispondenti alla matrice, prodotto non Markdown
  identico a quello compilato, contesa effettiva e peer prima/dopo identico.

I due giri intermedi falliti su ARM usavano `TIOCGEXCL`, non implementato
dal QEMU user locale (`ENOTTY`). Il test finale controlla invece un vero
`open()` da figlio senza privilegi su PTY con permessi 0666: deve fallire
con `EBUSY`, senza passare da flock. Non viene ignorato l'errore del test.
La fault injection di `tcgetattr` verifica il cleanup del player, non simula
un errore osservato sulla radio. Nessuna variazione ai sorgenti di prodotto
dopo la build canonica; le successive modifiche riguardano test/documenti.

### Prossimo discriminante, esclusivamente dall'interno

In una futura sessione **separatamente autorizzata**, acquisire nello stesso
intervallo identita eseguibile, PID/UID/CapEff, fd verso UART e titolari GPIO,
stato driver/pinmux disponibile e traccia byte/tempi di un unico proprietario
da prima dell'apertura fino al rilascio. Registrare dinieghi di apertura,
GPIO richiesti/readback, Reset, Ready, versione, ogni stato AutoSearch, totali,
enumerazioni, Stop e cancel. Confrontare il candidato e la patch in modo
sequenziale con le stesse condizioni dichiarate, senza ClearDB automatico.
Un contendente osservato o un suo Stop sulla traccia discriminerebbe questa
causa. Se resta zero con ownership verificata, seguire stato/identita del
modulo e risposte tardive; il software da solo non misura la potenza RF o
la tensione delle rail prive di feedback. Nessun requisito di multimetro,
oscilloscopio o ricevitore esterno per proseguire l'indagine interna.

## Freschezza delle risposte fino al risultato della scansione

Ripartenza da `3e2de63`, working tree Windows inizialmente pulito. Il nuovo
[peer temporale PTY](../../../tools/ram-test-6.18/dab/audit-scan-timeline.py)
e il [driver del worker](../../../tools/ram-test-6.18/dab/test-scan-timeline.c)
riproducono una **pubblicazione prematura di DB zero sotto input sintetico**,
anche nella diagnostica r9. Non dimostrano la causa della scansione live
negativa del candidato `p4-6588a40f203526c6`.

Il worker, UART, parser, transazioni e clock sono quelli reali; solo percorso
UART e GPIO sono sostituiti. Il peer Python implementa separatamente il
framing e conserva TX/RX effettivamente trasferiti al PTY. Il suo stato
avanza in base al tempo dalla ricezione di AutoSearch, non al numero delle
query o all'ACK: Searching a +2 s, DB positivo a +4 s. Sono tempi inventati
per il test, non un modello qualificato del firmware MCU/DSP/RF. Una variante
inizia Searching immediatamente e una restituisce un DB realmente vuoto.
Il controllo positivo deve completare entrambe le enumerazioni del servizio
sintetico. Nessun servizio viene aggiunto al catalogo del prodotto.

| Iniezione / controllo | Risultato del worker reale |
| --- | --- |
| Coda pulita, ACK AutoSearch ritardato a 900 ms, oppure vecchio ACK seriale 4 anticipato a 20 ms | Attende Searching e termine effettivi; totale 1, doppia enumerazione completa |
| Un vecchio `01/10`, seriale 5, payload `01 00 00`, consegnato dopo la prima query di stato | Accetta Searching mentre il peer e ancora prima dell'avvio; il successivo Stop fresco e interpretato come termine, tre totali freschi zero concordano e viene pubblicato zero completo |
| Stesso frame, flush idle prima di **ogni** comando, solo nel driver sperimentale | Stesso falso zero: il frame obsoleto arriva dopo TX e quindi dopo il flush |
| Seriale, opcode o lunghezza del frame alterati | Frame rifiutato, scansione positiva completa |
| Stesso vecchio Searching, ma ricerca del peer gia iniziata | Scansione positiva: la finestra prima dell'avvio e una premessa necessaria della riproduzione |
| Un terminale obsoleto durante Searching autentico | La rilettura dello stato trova ancora Searching: errore, nessuno zero completo |
| Un totale obsoleto zero dopo ricerca positiva | Il totale successivo e 1: errore, nessuno zero completo |
| Reset duplicato tardivo, risposta di stato lenta, frammentazione | Correlazione/ricomposizione conservate, risultato positivo |
| Timeout ACK AutoSearch; cancel durante ACK o stato | Timeout distinto da zero; cancel attende la risposta in-flight, poi Stop e rilascio. Nessun retry mutante |

Il frame obsoleto decisivo e letterale `fe0110050003010000fd`; non deriva
dal risultato atteso del worker. Il peer continua a generare le risposte
nuove dalla stessa timeline anche quando quella vecchia e iniettata. Il
worker conclude in circa 0,4 s dall'ACK e invia Stop prima dei +2 s: questa
e una violazione sintetica del requisito di attendere la ricerca corrente,
non una conversione di `00000001` in zero da parte del parser.
La doppia enumerazione protegge dai cambi di DB, non identifica l'epoca
della ricerca. La r9 presenta la stessa vulnerabilita, con exit 10; nei
controlli positivi prosegue fino al suo Play simulato, senza alcun audio reale.
Il suo harness GPIO storico e confrontato separatamente, non eseguito qui.

### Confronto con le prove live e decisione sulla patch

La cattura con antenna estesa contiene AutoSearch seriale 4 a `mono_ms=69153`,
Searching a +80 ms, terminale a +36422 ms, totali seriali 128/130/132,
Stop seriale 133. Con attesa minima di 250 ms fra poll possono esserci al
massimo 146 query di stato in quella finestra: **nessun wrap del seriale
nella stessa scansione**. Restano possibili collisioni fra sessioni, ma
payload RX ed eta delle risposte non sono registrati. La singola risposta
Searching obsoleta del riproduttore produce un termine molto piu precoce;
non riproduce quella sequenza live di 36,422 s. La disponibilita attesa di
servizi a Roma non aggiunge una misura RF sulla specifica unita.

Il nuovo replay verifica di nuovo 4.291 risposte storiche, cinque totali 57,
manifesti e sorgenti del candidato. Il confronto integrale dei sistemi
conferma 1.302 entry identiche, 12 cambiate, 73 aggiunte e 5 rimosse;
nessuna sovrapposizione degli offset mux di UART5/testcontrols con gli altri
gruppi `fsl,pins` nei due DTS (21/27 gruppi). E un controllo statico, non
una misura runtime. Restano le differenze di init/carico/kernel, apertura
UART prima/dopo GPIO, attese, volume/inventario e contatore durante la scan
gia documentate sotto. POWER_ON non equivale a una rail spenta; Ready e
MCU `0.0.8.10` non attestano inizializzazione DSP/RF.

**Nessuna patch per questo difetto di freschezza.** Flush, doppia lettura o attesa minima scelta
dai tempi sintetici non provano freschezza. Una risposta identica dopo TX
non contiene un'epoca distinguibile; variare seriali riduce alcune collisioni
senza risolvere riavvio/wrap. Non esiste qui un FAIL-prima/PASS-dopo di una
correzione che spieghi il live. FM/audio, ownership, Stop e livelli golden
restano invariati; nessun ClearDB, bundle nuovo o installazione.

Prossimo discriminante, solo con autorizzazione hardware separata: traccia
dell'unico proprietario da apertura/GPIO a Stop, comprensiva di tutti i byte
e poll, coda pre-TX e tempi. Confrontare ricerca e totali dell'app e r9 nelle
stesse condizioni, conservando i servizi solo se freschi. La traccia puo
dimostrare risposte gia accodate, ma non attribuisce da sola l'eta a un frame
identico arrivato dopo TX. Se i totali sono realmente zero in entrambi,
restano aperti RF e stato interno del modulo; il piano corrente esclusivamente
software e nella sezione sull'isolamento sopra. Non correggere il decoder
per esclusione.

### Riproducibilita e limiti della verifica

I report sono nel dossier locale
`firmware/ui-prototype/dab-scan-timeline-20261104-delivery/`, non installabile.
Matrice finale `dab-scan-timeline-20261104-04`: **66/66 esperimenti**,
18 casi worker per host/ARM-QEMU/ASan-UBSan e sei casi r9 per host/ARM,
cinque build riuscite. Ulteriori **24/24 ripetizioni** dei quattro casi
decisivi su host/ARM, tre volte ciascuno. I 16 contratti host mirati passano
sui binari del gate conservato; quattro contratti ARM (UART, scanner/player
PTY con ritorno FM, DAB scan e identita) sono ricompilati con builder R07
canonico e passano, come il controllo dei confini. I 437 file di prodotto
non Markdown coincidono con il gate precedente: non e un nuovo R07 completo.
Matrice (`firmware/ui-prototype/dab-scan-timeline-20261104-delivery/final/report.json`, archivio locale),
ripetizioni e regressioni (`firmware/ui-prototype/dab-scan-timeline-20261104-delivery/review/report.json`, archivio locale),
replay (`firmware/ui-prototype/dab-scan-timeline-20261104-delivery/replay/report.json`, archivio locale),
sistemi (`firmware/ui-prototype/dab-scan-timeline-20261104-delivery/system/report.json`, archivio locale).

`PASS` del riproduttore significa che l'esperimento ha verificato l'esito
atteso, incluso il falso zero nei due casi avversi: **non** qualifica DAB.
Log, byte PTY, snapshot sorgenti, comandi e tentativi falliti sono conservati.
Il primo giro aveva nomi fixture senza terminatore; il primo confronto r9
non gestiva ancora GetPlayMode/GetPlayIndex dopo il Play positivo. Sono
difetti del nuovo test, corretti senza cambiare il prodotto; le 235 risposte
storiche di label riesaminate hanno tutte il terminatore. Quei giri non
sono contati come PASS della matrice finale. Il report iniziale WSL senza
filtro LFS mostrava falsi modificati in `hardware/`; Git Windows e confronto
dei sorgenti confermano che non sono state effettuate modifiche hardware.

## Follow-up offline: catena startup e diagnostica del worker

Baseline iniziale pulita `876032b`: i documenti e i due strumenti precedenti
erano gia committati. Il candidato resta `p4-6588a40f203526c6`, ELF verificato
`91a32e5027dd8ef10a757d0cdf54590c5cb368a8fb227f5cbec51bf15cbf73e5`.
Non e l'app del boot persistente R07. Nessun collegamento alla radio,
installazione, modifica ai GPIO golden o avvio L01-L04.

Il nuovo [test worker/PTY](../../../tools/ram-test-6.18/dab/test-startup-worker.c)
usa `fm_scan.c`, trasporto, parser, transazioni, clock reale e thread reali;
sostituisce solo percorso UART, readback/comandi GPIO e risposte del peer.
Il peer positivo restituisce sempre lo stesso servizio sintetico, indipendente
dall'ACK iniziale: non simula DSP, alimentazione o RF e non inserisce servizi
nel prodotto. POWER e trattato come richiesta GPIO, mai come rail resettata.

| Esperimento | Esito osservato | Conclusione consentita |
| --- | --- | --- |
| Coda pulita / ACK Reset preesistente senza nuovo ACK Reset | Entrambi raggiungono Searching, terminale, due enumerazioni positive e Stop | L'ACK vecchio da solo non trasforma il totale positivo in zero |
| ACK Reset vecchio, nessuna risposta Ready | Timeout prima di AutoSearch, nessun catalogo completo | Non coincide con la scan live conclusa e DB zero |
| ACK Reset + Ready + versione coalescenti prima di Reset | Ready va in timeout nel caso testato | I byte dopo la prima risposta accettata nella stessa `read` non vengono conservati per la transazione seguente |
| ACK seriale 1 iniettato durante l'attesa di un secondo dopo Reset; nessuna nuova risposta Ready | Ready accettato, versione nuova, scansione positiva | La vulnerabilita di freschezza non e limitata al seriale 0; manca comunque il nesso con DB zero |
| ACK Reset tardivo durante Ready | Risposta seriale 0 ignorata, serve la risposta correlata seriale 1 | Correlazione preservata, non va rimossa |
| NAK Ready, frammenti, versione errata, timeout stato | Retry solo Ready dopo NAK; frammenti ricomposti; versione errata/timeout non pubblicano zero completo | Errore e DB zero restano distinti |
| Cancel durante GPIO, Reset, Ready, versione, AutoSearch, stato, totale | Raccolta worker, rilascio e cleanup; Stop attende la risposta in-flight | Cancel non annulla byte gia trasmessi; su timeout il trasporto resta invalido e Stop non e dichiarato confermato |

Reset e sempre trasmesso e l'attesa successiva resta almeno un secondo.
Ready/versione attestano le risposte del protocollo MCU, non il completamento
interno di DSP/RF. Un vecchio frame con seriale, famiglia, opcode e lunghezza
identici a quelli attesi non contiene un campo epoca che il client possa
verificare. La riapertura azzera `next_serial`; anche il wrap a 8 bit resta
un limite. Il riproduttore di trasporto include ora un ACK vecchio arrivato
**dopo** il flush idle: viene ancora accettato. Nessuna freschezza assoluta
dedotta dal flush.

### Scelta della patch

Non viene modificato il prodotto per ottenere necessariamente un bundle.
La catena semplice ACK Reset vecchio -> DB zero non e riprodotta. Restano
possibili epoche sovrapposte e comportamenti MCU non descritti dal protocollo,
ma attribuire loro lo zero osservato sarebbe un'ipotesi.

| Alternativa | Beneficio possibile | Limite / decisione |
| --- | --- | --- |
| Aprire UART dopo startup come r9 | Elimina la finestra RX fra apertura e attese GPIO | Sposta anche l'acquisizione esclusiva dopo i GPIO; non blocca risposte tardive successive. R9 negativa sul sistema nuovo e documentata: non e una soluzione causale dimostrata |
| Flush idle prima di Reset | Scarta la coda gia presente, senza flush in-flight | Non scarta risposte obsolete future; puo eliminare evidenza diagnostica. Non aggiunto |
| Conservare/variare seriale fra sessioni | Riduce collisioni immediate in alcune condizioni | Spazio 8 bit, riavvio processo e wrap; nessuna epoca sul filo. Non equivale a un handshake fresco |
| Attesa maggiore o query aggiuntive | Potrebbero cambiare la temporizzazione | Manca un contratto che provi inizializzazione RF; nessun retry mutante o ritardo arbitrario aggiunto |
| Traccia opzionale del proprietario | Rende distinguibili richieste, byte trasferiti, coda e fasi | Implementata come strumento di link diagnostico separato, non inserita nell'app candidata |

### Osservabilita preparata offline

[trace-link.c](../../../tools/ram-test-6.18/dab/trace-link.c) si collega
esplicitamente con wrapper del linker; i builder del prodotto non lo includono.
`RADIO_DAB_LINK_TRACE=/run/NOME-NUOVO` abilita un buffer di 32.768 eventi;
`/tmp/` e ammesso per i test. Senza variabile non viene allocato/esportato
il buffer. Il file viene creato esclusivamente nuovo, mode 0600, all'uscita
normale: crash, `_exit` o kill possono perdere la traccia. Non e un recorder
persistente, ne un binario app qualificato per installazione.

Registra CLOCK_MONOTONIC in ns, apertura/flush originali, BEGIN/attese,
transizioni, read/write effettive con ritorno/errno, GPIO richiesta/accettazione/
readback e lease richiesta/rilascio. RX e TX contengono solo i byte restituiti
dalle syscall, anche frammentati; BEGIN contiene invece la richiesta logica.
Il wrapper di `__read_chk` conserva il controllo fortificato. Prima di BEGIN,
`FIONREAD` osserva il numero di byte accodati senza consumarli; non aggiunge
un secondo lettore, flush o retry. RX ha il tempo di completamento della
lettura, **non** il tempo elettrico di arrivo; un byte puo arrivare fra
FIONREAD e TX. `dropped>0` rende la traccia incompleta. Il costo di mutex,
timestamp e FIONREAD e presente nella variante diagnostica e va distinto
dal prodotto. Token lease nei dati sono uint64 nativi; seriali/stati sono
nei campi numerici. Il readback GPIO non misura tensioni.

### Confronto esteso della combinazione storica

[audit-system.py](../../../tools/ram-test-6.18/dab/audit-system.py) inventaria
ogni entry initramfs e conserva diff completi di init, config e DTS.
R9 contro candidato: 1.302 entry identiche, 12 cambiate, 73 aggiunte,
5 rimosse. Cambiano init, boardctl, app/boot/install, Bluetooth, wpa tools
e tre moduli wlcore/wl18xx; sono rimossi i cinque tool DAB del bundle RAM.
L'ELF app incluso nel sistema candidato coincide con l'ELF candidato esterno.

R9 avvia boardctl e console manuale, senza autostart UI/storage. Il candidato
chiama `radio4g-boot`: con UUID persistente monta RO, prepara media e avvia
il gestore app, che prepara runtime Browser, servizio Camera e Bluetooth
prima della UI. Senza UUID resta il ramo rescue. Config kernel diversa
(fra le altre: cgroup/namespaces/seccomp, CMA/media, loop/squashfs, PPP/USB);
DTS completo diverso, mentre il replay verifica ancora UART5 PIO,
clock/IRQ e gruppi pin tuner/UART coerenti, COMPAT_32BIT_TIME presente.
Le tabelle tuner dei due boardctl coincidono, non tutti i loro byte.

Queste differenze possono restare anche lanciando l'ELF diagnostico r9 nel
sistema nuovo; il solo trapianto dell'ELF non riproduce la combinazione
storica. Non provano contesa, interferenza o regressione kernel: mancano
misure dei tempi runtime e un inventario completo contemporaneo alla scan
negativa. La nota del 24 ottobre resta evidenza documentale conservata,
non una nuova cattura UART acquisita da questo follow-up. Il difetto non
viene attribuito al refactoring o alle differenze RF/unita per esclusione.

Il prossimo discriminante software e una cattura del proprietario completa,
da apertura a totale, che mostri coda pre-TX e risposte correlate; con i soli
log attuali non si puo ricostruire l'eta degli ACK o l'inizializzazione RF.
Una futura esecuzione hardware richiede un incarico separato. Non e un
prerequisito imposto per completare questi esperimenti offline.

### Report e perimetro dei PASS

`dab-startup-worker-20261104-04`: 102/102 esecuzioni (17 scenari x
host/ARM-QEMU/ASan-UBSan x normale/tracing), sei build riuscite. Il replay
`dab-replay-20261104-08` verifica nuovamente manifesti, 4.291 risposte,
diagnostica r9 riprodotta e sorgenti app del candidato. Confronto sistemi:
`dab-system-20261104-03`. Dossier locale:
`firmware/ui-prototype/dab-startup-followup-20261104-01-delivery/`.

La verifica della traccia ha prima fallito in sanitizer: `read` era compilata
come `__read_chk`, quindi mancavano gli eventi RX. Il medesimo controllo
presenza RX passa dopo il wrapper fortificato. E un difetto corretto nello
strumento nuovo, non un FAIL-prima/PASS-dopo della ricezione DAB. Il giro
`-03` incompleto e i tentativi precedenti restano conservati. Anche i tentativi
interrotti per Git LFS WSL assente, formato entry cpio e confronto iniziale
che includeva README gia cambiati sono conservati e non contati come PASS.

I 437 file non Markdown sotto `app` coincidono con lo snapshot
del gate R07 precedente. I suoi 89/89 host, R06/61, fault transazionali,
sanitizer e doppio ARM restano qualifiche di **quello** snapshot; non vengono
presentati come un nuovo gate integrale. Le nuove prove mirate includono
scanner/player reale con ritorno FM e Stop, UART, identita DAB, confini,
host e ARM/QEMU ricompilati con builder canonico. Nessuna regressione trovata
nel perimetro esercitato; RF/audio, sistema live e R07 live restano aperti.

Tre campioni host intercalati, processo completo incluso export: mediana
7,1553 s normale, 7,1594 s con wrapper disattivati, 7,1602 s con tracing.
Differenza osservata tracing-normale +4,9 ms; non e una stima del costo sul
target, ne una garanzia sulle latenze UART. Nessuna conclusione di equivalenza
temporale live da questi tempi PTY/WSL.
Il singolo confronto ARM/QEMU misura 7,2751 / 7,2629 / 7,2594 s rispettivamente:
la differenza negativa conferma che rumore e scheduling impediscono di
interpretare il delta come costo CPU. Tracce senza eventi persi nei casi
provati. Report regressioni e tempi (`firmware/ui-prototype/dab-startup-followup-20261104-01-delivery/dab-followup-20261104-02/report.json`, archivio locale),
matrice worker (`firmware/ui-prototype/dab-startup-followup-20261104-01-delivery/dab-startup-worker-20261104-04/report.json`, archivio locale),
inventario sistemi (`firmware/ui-prototype/dab-startup-followup-20261104-01-delivery/dab-system-20261104-03/report.json`, archivio locale).

## Approfondimento alimentazione e coda UART, 4 novembre

Il riesame dello schema RN_BOARD 04_00_04, foglio 24, e della netlist V4
mostra un punto non coperto dal solo confronto dei GPIO software:
**`BOARD_TUNER_POWER` / `dab_power` non e il controllo diretto della rail.**
E `DAB_KEYST_PWRON`, che attraverso Q68 porta basso `POWER_ON` a J59-7.
Lo schema annota la pressione di cinque secondi per accendere. Il software
lo tiene alto durante l'uso, come nelle prove golden: non viene modificato.

| Circuito nello schema | Funzione | Cosa non dimostra il log software |
| --- | --- | --- |
| DAB_EN -> Q67 -> Q66 -> L87 -> 3V3_RTC_DAB | Abilitazione del primo stadio; J55 puo bypassarla portando basso il gate di Q66 | `dab_enable=0` non prova rail assente se J55 e chiuso; con J55 aperto e circuito nominale non abilita quel primo stadio |
| PWR15_EN (J59-6, uscita OD modulo) -> Q74 -> 3V3_DAB | Secondo stadio comandato dal modulo; J63 puo forzarlo acceso | J63 non bypassa Q66/L87 e non seleziona una banda RF |
| 3V3_DAB -> U70 -> 1V2_DAB | Rail 1,2 V separata | Ready/versione e readback dei GPIO non misurano tensione, assestamento o caduta sotto carico |
| DAB_KEYST_PWRON -> Q68 -> POWER_ON | Ingresso di accensione del modulo | `dab_power=0` rilascia l'ingresso: non certifica un power-cycle o lo spegnimento fisico delle rail |

Conseguenza: startup/cleanup software uguali non provano la stessa condizione
elettrica iniziale fra le due unita. Popolazione/posizione effettiva di J55/J63
e tensioni non sono state verificate in questo incarico. Il funzionamento FM
e una controprova contro la semplice spiegazione "tuner completamente spento";
non prova margine RF Band III o alimentazioni sotto carico DAB. Non si deduce
da questo schema un guasto, ne si propone di muovere jumper, alzare GPIO o
alimentare ANT_V. R666 NM e il vincolo su TP212 restano invariati.
Estratto netlist e rendering ispezionato in
`firmware/ui-prototype/dab-rf-investigation-20261104-01/`.

La vulnerabilita ACK accodato e il confronto worker/trasporto sono
descritti nel [follow-up](#follow-up-offline-catena-startup-e-diagnostica-del-worker).
Il primo riproduttore host/ARM/sanitizer e conservato in
`firmware/ui-prototype/dab-rf-investigation-20261104-01/startup-buffer/report.json`.
Non dimostra la presenza dell'ACK nel live. MCU `0.0.8.10` non identifica
Boot/ASP/ModuleVersion, comandi distinti dichiarati in `oceanus.h`; i loro
payload e la compatibilita non sono qualificati. Nessun livello GPIO,
jumper o sequenza golden cambiato.

## Indagine offline del 4 novembre: confronto riproducibile r5/r8/r9

**Causa del DB zero NON CONCLUSIVA; nessuna correzione software dimostrata.**
Il gate `r07-dab-audit-20261104-01` e PASS, ma non chiude ricezione/audio
o R07 live. Nessun collegamento alla radio, POR, installazione o scrittura
eMMC; L01-L04 non iniziate. Git iniziale pulito, revisione `13c483b`:
i documenti del live precedente erano gia committati.

Il nuovo [replay offline](../../../tools/ram-test-6.18/dab/replay-evidence.py)
verifica i manifesti delle sette catture r5/reconnect, r8/r9, r9 UI e dei tre
log `r07-pending-live-20261104-01-{console,fast,candidate}`, oltre agli
artefatti r5/r8/r9 e al bundle candidato. Accoppia TX/RX per seriale e ricava
famiglia/opcode attesi dalla richiesta. Ricodifica le **risposte decodificate**
storiche e le passa byte per byte al parser/transazione corrente: 4.291
risposte, cinque totali 57, e 4.291 controlli negativi con seriale errato.
Host, ARM/QEMU e ASan/UBSan PASS; nessuna risposta orfana nelle coppie
selezionate. Non e una cattura elettrica UART, ne un replay dei tempi RF.
I log del 4 novembre non contengono quei payload RX: contribuiscono
all'audit e ai marker, non alle 4.291 risposte riprodotte.

Report e sorgente esatto del replay (`firmware/ui-prototype/r07-dab-audit-20261104-01-delivery/replay/report.json`, archivio locale).
Gli esiti intermedi `dab-replay-20261104-01`..`-06` restano conservati;
`-07` e il giro finale, con confronto dei pin e delle tabelle ELF boardctl.
Il dossier e una raccolta di evidenze, **non un bundle installabile**.

| Livello | Confronto verificato | Limite / differenza residua |
| --- | --- | --- |
| Provenienza | UART, frame e transazioni correnti hanno gli stessi hash registrati da r5/r8/r9. Sorgente diagnostica r9 e harness correnti coincidono con r9. | Le diagnostiche r5/r8 hanno hash diversi; non si assume identita dell'intero programma. |
| Binario r9 | Due ricompilazioni con ricetta canonica e strip coincidono con l'ELF storico: `0b70584d8b9f4e8714e06f9f5e963492aaec9fe74741c01206dd121441c35ed0`. | L'identita binaria non rende uguali unita, kernel, antenna o RF. |
| App candidata | Due ARM canonici riproducono `91a32e5027dd8ef10a757d0cdf54590c5cb368a8fb227f5cbec51bf15cbf73e5`, gia provato il 4 novembre. Scanner, runner, board port e UART coincidono con l'archivio sorgenti di quel bundle. | Nessuna nuova release funzionale. |
| Sistema | Entrambi i DTB hanno UART5 `okay`, senza DMA; stessi pin UART5/testcontrols risolti, stessi clock/IRQ UART. Entrambi i config hanno `CONFIG_COMPAT_32BIT_TIME=y`. | Kernel, DTB complessivo e initramfs sono diversi; il confronto non esclude ogni regressione di sistema. Phandle diversi da soli non significano pin diversi. |
| GPIO | Dai due ELF boardctl: enable `20a0000.gpio/5`, power `/25`, reset `20b4000.gpio/12`, iniziali 0/0/1. | Gli ELF boardctl differiscono; sono confrontate le tabelle tuner, non dichiarata equivalenza di tutto il gestore. Nessuna misura elettrica nuova. |
| Apertura UART | Stesso adattatore PIO, 115200 8N1, esclusione `TIOCEXCL`, correlazione seriale/famiglia/opcode/lunghezza. | Scanner app apre prima della sequenza GPIO; r9 dopo power-on e attesa. Prima differenza operativa identificata, non causa dimostrata. |
| Reset e attese | Stessi livelli enable/power/reset, Reset software payload `00`, attesa 1 s, Ready e MCU `0.0.8.10`. App attende realmente 100/100/5000 ms dopo readback. | Harness r9 aggiunge `sleep 0.1` in ogni `set_level`: reset basso/alto hanno circa 200 ms nominali ciascuno e power circa 5100 ms, piu overhead. Non sono misure dei fronti reali del live. |
| Ready e timeout | App ritenta Ready dopo NAK, non dopo timeout; nessun retry mutante. | r9 prova fino a 40 volte con deadline 1 s; app finestra 4 s e transazione 4 s. Nei percorsi conclusi Ready/versione sono superati; questa differenza non spiega da sola il successivo zero. |
| Prima differenza di protocollo dopo versione | r9 legge totale memorizzato `01/13`; app invia volume 2 `01/22`. Entrambi inviano poi AutoSearch `01/04`, due byte `00 28`. | Effetto di ordine/pausa/volume da discriminare, senza aggiungere comandi in produzione per ipotesi. |
| Searching | Entrambi interrogano stato `01/10`, attesa nominale 250 ms e watchdog reale 180 s; Sorting/Reconfiguring non sono terminali. | r9 interroga anche `01/14` durante Searching; app no. Cambiano traffico e cadenza effettiva, non misurabili completamente dai marker attuali. |
| Prima divergenza funzionale registrata | r8/r9: contatore 16 a 11.060 ms, 42 a 15.600, 54 a 27.880; stato 2 a 40.120, Playing a 41.920, totale 57. App con antenna estesa: Searching, Stop a 36.422 ms, totale zero. | Il contatore app manca: non si puo datare il primo istante di divergenza RF. Unita/luogo/RF diversi impediscono attribuzione causale al software. |
| Totale e catalogo | BE32 a quattro byte, 57 entro capacita 64. App richiede stato stabile e due enumerazioni concordi, senza Play; zero e distinto da errore/incompleta. | r9 usa singolo totale e il suo catalogo storico esegue Play per indice; non e equivalente alla rilettura app. Il replay non prova metadati `0x49` assenti dalle catture storiche. |
| Ownership e rilascio | Runner acquisisce lease tuner/audio, scanner chiude UART prima di dichiarare rilascio; player differito attende reaping/rilascio. Contratti scanner/player/Stop PASS. | r9 usa preflight processi/fd e lock di harness, app arbitro interno; nessun secondo proprietario dimostrato nella scan negativa. |

Il replay non riproduce un errore che trasformi 57 in zero. Le fixture
esistenti riproducono il comportamento **quando il tuner risponde zero**,
non la causa per cui lo risponde. Nessun test FAIL-prima/PASS-dopo di un
fix viene dichiarato: non e stato trovato quel fix. Anche PTY diagnostica
(inspect, zero, positivo, stored, catalog, terminale precoce, timeout,
signal e argomenti invalidi), harness GPIO e FIFO hanno esito PASS.
Non cambiano dominio, cache, dati, FM/audio, Stop/cancel o cleanup.

### Prossimo test discriminante, solo dopo nuova autorizzazione

1. Identificare unita, ELF e sistema effettivi, layout/recupero e boot salvato
   come nel [preflight canonico](../../../tools/ram-test-6.18/corrective-r07/pending-live.txt).
   Antenna estesa, posizione e alimentazione annotate e ferme. Ricevitore
   indipendente nello stesso punto/momento, con multiplex e ascolto annotati,
   idealmente prima e dopo ogni prova. Le scansioni con antenna ritratta
   restano conservate ma escluse dal giudizio RF.
2. Prima coppia A/B sullo **stesso sistema e sulla stessa unita**: scanner
   del candidato verificato contro ELF r9 esatto in RAM. Separare i proprietari,
   verificare rilascio e stato sicuro fra le prove, registrare ogni differenza
   di mount/servizi attivi; harness r9 richiede storage interno smontato.
   AutoSearch ricostruisce DB: consenso esplicito a ogni prova, mai ClearDB.
   R9 dopo totale positivo tenta Play fresco indice 0 con amp disabilitato:
   e parte della diagnostica storica, non un gate di ascolto o selezione app.
3. **Prerequisito osservabilita ancora da preparare/validare offline:**
   traccia dell'unico proprietario UART con timestamp monotono, byte TX/RX
   completi, seriale e stato transazione, inclusi tutti i poll `0x10`, NAK,
   timeout e frammenti; timestamp richiesta/readback GPIO e lease. Un secondo
   lettore UART sottrarrebbe risposte e non e ammesso. I soli marker attuali
   e la stampa del totale non soddisfano questa acquisizione. Registrare il
   costo del tracing: se altera i tempi, anche il confronto con tracing spento
   resta necessario. Nessun binario di tracing live e qualificato da questo audit.
4. Se RX contiene `00000039` ma l'app pubblica zero, estrarre quella sequenza
   come fixture e correggere parser/coordinamento responsabile. Se RX app e
   `00000000` e r9 ottiene servizi, ripetere A/B in ordine invertito e cambiare
   **una sola** differenza alla volta: ordine UART/alimentazione, pause,
   inventario/volume iniziale, contatore durante Searching. Non cambiare
   kernel e app insieme. Se entrambi danno zero con riferimento positivo,
   restano sistema comune, modulo/antenna e RF locale: non e ancora prova di
   guasto hardware. Senza riferimento positivo, esito RF NON CONCLUSIVO.
5. Solo con servizi freschi: doppia enumerazione, identita, selezione attuale,
   revalidazione prima di Play, Playing e ascolto utente separati; poi Stop,
   DAB->FM golden e cleanup. FIC/FIB, ECC, codec e frame audio restano n/d.

La nota storica del 24 ottobre su r9 negativo nella nuova unita resta sotto:
il presente audit non ha riacquisito quel live e non lo conta fra le sette
catture verificate. Non attribuire quella prova alla sessione del 3 novembre.

## Live 4 novembre con antenna estesa

Sul candidato `p4-6588a40f203526c6`, la prima serie di scansioni della
sessione e stata eseguita per errore con antenna ritratta: non discrimina
il segnale RF. Ripetuta con antenna completamente estesa, rilettura DB senza
RF: 0, due passate concordi. AutoSearch esplicita `0..40`: Searching visto,
stato terminale dopo 36,4 s, `DAB_DB_TOTAL count=0`, doppia enumerazione
zero, nessun ClearDB. Cancel durante Searching: Stop T4B con `cancel=1` e
`FM_SCAN_CLEANUP safe=1 complete=0 cancelled=1`. Power lungo durante un'altra
Searching: UI cleanup, GPIO sicuri, rilascio prima degli umount e halt.
Senza ricevitore indipendente nello stesso punto, zero non attribuisce la
causa a RF o software; servizi freschi, Playing e audio DAB+ NON CONCLUSIVI.
Nessuna qualifica nazionale. [Sessione](application.md#collaudo-live-del-4-novembre-2026-candidato-p4-6588a40f203526c6).

## Successore offline del candidato Browser/MMC

Consegna 4 novembre **`p4-6588a40f203526c6`**, gate offline PASS
([risultati e hash](application.md#successore-bluetooth-writer-e-dab-consegna-offline-del-4-novembre-2026)).
Fixture host/ARM: DB zero dopo RF, Ready NAK, timeout, risposta corta,
Sorting, riordino/cambio identita, omonimi, cancel e Stop; audit dei manifesti
storici e della tabella vendor riuscito. Nessuna nuova misura RF/audio:
causa del DB vuoto, ricezione DAB+ e copertura nazionale restano aperte.

Riesame del 3 novembre: il conteggio zero della nuova unita non ha una causa
dimostrata. App R07 e diagnostica r9 autonoma hanno entrambe completato una
scan con zero; le ricezioni fresche storiche e Radio1 appartengono a un'altra
unita/condizione RF. Il log collettivo del 3 novembre contiene
`DAB_ENUM_COMPLETE count=0 rf_scan=1`; non contiene la traccia completa delle
risposte T4B per discriminare tutti gli stati. Zero non dimostra antenna
guasta, assenza di copertura o difetto del parser.

Confronto sorgenti `dab/dab-diagnostic.c`, `platform/fm_scan.c`, API vendor
`Module1.vb`, `oceanus.h` e prove richiamate sotto: stesso Reset 00,
Ready/versione, AutoSearch `01/04` con due byte `00 28`, stato `01/10`,
totale BE32 `01/13`. La diagnostica attende Ready con interrogazioni ripetute;
il worker app aveva una sola interrogazione. La patch DAB ritenta soltanto
Ready dopo NAK esplicito, per un intervallo limitato; timeout/errore trasporto
resta failure. Non ritrasmette Reset/AutoSearch mutanti. La rilettura DB
attende fino a 5 s Sorting/Reconfiguring, poi richiede ancora due enumerazioni
identiche. Sono correzioni di robustezza, non diagnosi risolutiva del DB zero.
Golden FM, UART5 PIO 115200 8N1, audio e sequenza power restano invariati.

Eventi `DAB_TRANSACTION` includono monotono, seriale, famiglia/opcode, esito,
lunghezza, NAK e cancel; `DAB_RF_STATE/COMPLETE` distinguono Searching e
terminale; `DAB_DB_TOTAL` non dichiara metadati/audio verificati. Enumerazione,
identita, selezione e guard prima di Play restano quelli R07, con fixture
aggiuntive per Ready NAK, Sorting, timeout, watchdog, omonimi e zero dopo RF.
Mai ClearDB, Play nascosto o deduplicazione per nome. Un indice del DB non e
identita stabile e non viene rimappato implicitamente dopo riordino.

Allegato valutato: `DAB_DABplus_Italia_specifica_agente_sviluppo.md` v1.0,
SHA-256 `272b65af1292f37f6aaf1fb69ee975fb59e51ee04050c31ccab81b49f5e9d758`.
Il [piano versionato](../../../app/src/services/dab-plan-v1.json)
conserva 32 centri 5A-12D e suggerimenti Roma come dati forniti, non nuove
assegnazioni normative verificate indipendentemente o ricezione. Nessuna
stazione viene precaricata. Roma non e nel dominio; senza profilo/rete/GPS
resta AutoSearch completa 0..40. Il riesame del 4 novembre trova `freqindex`
nel demo vendor `Form1.vb`: i 32 centri sono tutti presenti nell'intervallo
0..34, ma gli indici 21/26/31 sono centri aggiuntivi 210096/217088/224096 kHz.
12B/12C/12D sono quindi 32/33/34, non 29/30/31. Fino a 40 la tabella arriva
a 239200 kHz. Il piano conserva questa mappa come evidenza del demo, non
conferma live della MCU T4B-6D60CDB-1.2. AutoSearch 0..40 e compatibile come
superset a livello di quella fonte; restringere a 0..31 perderebbe blocchi.
Sintonia individuale, ricerca non distruttiva cumulativa e ordine arbitrario
non sono qualificati: quick scan territoriale non abilitata. La dichiarazione
DLL `DABAutoSearchNoClear` non ne prova il contratto sulla MCU corrente.

Capacita reali: DB, SCIdS/SID/EId secondo payload vendor, label/ensemble,
Play/Stop/stato e qualita raw. FIC/FIB con CRC, ECC, codec, flusso MSC/frame
audio non sono esposti/verificati dall'adattatore corrente: `n/d`, non
`fic_verified`/`audio_verified` sintetici. L'impronta locale include byte 0
non interpretato e versione MCU; non e un identificatore globale ECC risolto.
Il vendor dichiara `GetServCompType` (opcode 0x40 in oceanus.h) e GetDataRate:
sono piste per una futura misura raw, non prova corrente di codec o frame
decodificati. Non trasformare una dichiarazione API in `audio_verified`.
Playing e audio udibile restano prove distinte. Il TSV storico e i dati
personali non vengono migrati/cancellati; la cache corrente non e uno storico
permanente. Preferiti e storico cross-regione completi restano F07, non sono
gia implementati da questo aggiornamento. Non introdurre riferimenti per nome
o indice in quella futura persistenza.

[Piano live separato](../../../tools/ram-test-6.18/corrective-r07/pending-live.txt):
confronto RF indipendente quando disponibile, servizi freschi e metadati,
Playing/ascolto DAB+, Cancel e shutdown durante Searching, ritorno FM.
Nessuna qualifica nazionale o chiusura R07 sulla base del solo offline/Roma.


<a id="collaudo-del-3-novembre-e-prossimo-contratto"></a>
<a id="live-correttivo-del-30-ottobre-2026"></a>
<a id="bundle-correttivo-successivo-al-live-r07"></a>
<a id="prototype-1-r07-live-nuova-radio-29-ottobre-2026"></a>
## Controllo DB e cleanup sulla nuova unita

R07 29 ottobre: rilettura e scan esplicita DB=0, Cancel safe, cache 2/0
riletta dopo restart; lista vuota e Play bloccato confermati. Il 30 ottobre
due riletture senza RF e restart conservano DB=0 e UI reattiva. Il 3 novembre
scan completa `DAB_ENUM_COMPLETE count=0 rf_scan=1`. Queste prove non
qualificano ricezione/audio e non avevano una cattura TX/RX completa.
Il 4 novembre sopra aggiunge antenna estesa e shutdown realmente pendente;
la scan del 29 ottobre era gia finita prima dello stop.

La diagnostica storica `--catalog` include sintonie: non e una rilettura
innocua. Mai ClearDB. Catture e varianti nei [collaudi di sistema](application.md).
I collaudi hardware restano sospesi; i piani sotto richiedono autorizzazione
separata dalla sola indagine offline riaperta in testa al documento.

## Contesto delle prove precedenti

Radio1 e stata ascoltata sulla radio precedente. Sulla nuova radio scroll7
Play ha ricevuto NAK fe; il catalogo ereditato non prova identita dei servizi.
F01 richiede diagnosi startup/servizio e catalogo verificato, senza ClearDB implicito.

Collaudo storico R07: [roadmap](../../roadmap.md) e la
[matrice periferiche](../../qualification.md) distinguono obiettivi e prove.
Le procedure e gli artefatti sotto conservano il proprio perimetro storico;
non autorizzano nuove connessioni o promozioni hardware.

La T4B ha trovato tre servizi freschi in due scansioni a Roma e 57 nel nuovo
luogo: DABVatic 3, DAB+ RAI 12, SPACEDAB 16, EMMEDAB 26. Sono conteggi e
metadati, non 57 ascolti. Radio1 e stata ascoltata dalla UI RAM e persistente,
con volume, mute/unmute e Stop; FM verificata nello stesso percorso.

4 RADIO/EMMEDAB non ha dato audio riconoscibile. Le frequenze per servizio
sono inaffidabili: r9 riportava 229072 kHz per tutti gli indici dopo Stop.
Il catalogo persistente usa quindi frequenze zero. Margine RF e altri
multiplex restano aperti. Le vecchie scansioni negative non annullano FM
ne spiegano la causa RF; nessuna modifica hardware e giustificata.

## Ricostruzione della pipeline storica dei 57 servizi

Riesame solo offline del 5 novembre 2026. Recuperati in directory separata
WSL i sorgenti Git `933814ddf59e787458d6908779c1b4541c38b6e2` (r9) e
`64b59c7276abaf068f5bd2aac9c7bffae73bf0b9` (app persistente).
Non e un rollback del prodotto corrente. Fra questi commit l'app cambia
soltanto il default del percorso catalogo in `platform/linux_main.c`, oltre
a un commento in `dab_catalog.h`: in modalita persistente legge
`/persist/app/dab-catalog.tsv`, altrimenti `/run/dab-catalog.tsv`.

### Provenienza e verifica

La ricompilazione della diagnostica da `933814d`, con la ricetta GCC ARM
statica e strip del builder storico, riproduce byte per byte
`0b70584d8b9f4e8714e06f9f5e963492aaec9fe74741c01206dd121441c35ed0`.
Otto casi PTY storici PASS: inspect, zero, positivo, stored, catalog,
terminale prematuro, timeout e segnale; PASS anche gli argomenti invalidi.
Questa verifica riguarda la diagnostica e il protocollo sintetico, non RF.

Il manifesto r9 identifica la UI RAM con `aea5a7fe...`; il binario
persistente conservato e `2a00a4b4...`. Non e stata ripetuta la build
completa delle due UI in questo riesame. Il manifesto sorgenti non va
confuso con il commit: alcuni hash differiscono dalla rappresentazione Git
(UART coincide convertendo LF in CRLF; il file diagnostica del working tree
coincide esattamente col manifesto e, normalizzati i fine-riga, col commit;
resta da riconciliare il player). La ricerca nelle revisioni Git del player
non ha trovato l'hash atteso, ne in LF ne in CRLF. L'identita binaria dimostrata sopra riguarda
specificamente `dab-diagnostic`, non tutta l'app.

Sorgenti estratti, binari ricompilati, `report.json` e `pty.log`:
`/home/lucap/radionovelli-6.18/dab-history-20261105-02/`, in WSL Ubuntu 24.04,
con `RADIONOVELLI_BUILD_ROOT=/home/lucap/radionovelli-6.18`.
Gli originali in `firmware/` sono rimasti invariati.

### Tre percorsi distinti

```text
init RAM -> boardctl -> dab-test.sh -> dab-diagnostic --scan
                                      -> totale fresco 57 -> Play indice 0 -> Stop
                    -> dab-diagnostic --catalog
                                      -> Play/Stop per indice -> TSV
TSV -> linux_main/dab_catalog -> UI -> player -> linux_audio
    -> fm_linux/fm_sequence -> T4B -> codec analogico -> amplificatore
```

La UI r9 non conteneva lo scanner DAB attuale. La ricerca era un comando
diagnostico esplicito; il catalogo veniva generato separatamente e caricato
all'avvio dell'app. Il percorso audio non decodifica DAB in C e non porta
un flusso PCM DAB dalla UART: il tuner gestisce ricezione/decodifica,
l'app controlla il tuner e il percorso analogico INB1/INB2.

### Boot, ownership e accensione

L'`init` conservato monta proc/sysfs/devtmpfs/devpts/debugfs, avvia
`boardctl /run/board.fifo` e apre la shell. Non monta eMMC e non avvia UI.
Il kernel/DTB storico usa UART5 PIO; la console di cattura e una UART
diversa. `rx.bin` della sessione e la cattura console, non una registrazione
elettrica diretta di tutti i byte della UART tuner.

`dab-test.sh` esige root, FIFO e debug GPIO, un solo boardctl, taint zero,
nessun mount `/dev/mmcblk`, nessun processo noto UI/tuner/audio e nessun FD
gia aperto su `/dev/ttymxc4`; acquisisce `/run/dab-test.lock` con mkdir.
Questi controlli storici non sono il lease cooperativo introdotto dopo:
il controllo dei processi/FD non elimina tutte le gare fra processi.

Stato iniziale e finale: `amp_unmute=0`, `amp_fault=1`, `amp_power=0`,
`speaker_l/r=0`, `dab_power=0`, `dab_enable=0`, `dab_reset_n=1`.
Ogni scrittura FIFO usa `dab-fifo`, attende 100 ms e verifica il readback.
Poi reset basso, pausa 100 ms, reset alto, pausa 100 ms, power alto,
pausa 5 s. Con la pausa interna di set_level sono nominalmente circa
200/200/5100 ms, piu overhead. `dab_enable` resta zero: il nome non
autorizza a invertirne il livello. Readback GPIO non misura le rail.

### UART, framing e transazioni

La diagnostica apre la UART dopo le attese GPIO: nonblocking, TIOCEXCL,
115200 8N1 raw, senza RTS/CTS, flush iniziale. Frame:
`FE type message serial length_hi length_lo payload FD`; lunghezza BE,
payload massimo 512, nessun checksum aggiunto dal codec di frame.
Una sola transazione pendente, seriale a otto bit, risposta correlata per
seriale/famiglia/opcode/lunghezza. ACK generico `00/01` senza payload;
NAK `00/02` con un byte >= F8. Le altre risposte vengono ignorate.

`t4b_uart_poll` gestisce scritture parziali e fino a quattro read da 256
byte per poll; `command` ripete poll con pausa 10 ms. Timeout rende il
trasporto failed e fa flush: non ritrasmette automaticamente un comando
mutante. Il ciclo Ready ha 40 tentativi da 1 s piu pausa 100 ms, ma dopo
un timeout del trasporto gli ulteriori begin falliscono: non equivale
a 40 nuove transazioni riuscite. Un NAK non rende failed il trasporto.

Limiti storici: nessuna epoca oltre al seriale (wrap e riapertura), nessuna
coda per i byte dopo la risposta accettata nella stessa read, prefissi
incompleti di lunghezza ammessa possono assorbire la risposta successiva.
I test recenti sopra dimostrano limiti sintetici, non la causa del DB zero live.

### Sequenza RF e cronologia effettiva

| Fase | Comando o controllo r9 |
| --- | --- |
| Reset software | `00/01`, payload `00`, ACK; pausa reale 1 s, nessun ClearDB |
| Ready e versione | `00/00` ACK, poi `00/02`, quattro byte MCU; la diagnostica stampa la versione |
| Inventario | `01/13`, totale BE32; etichetta `fresh=0` |
| Ricerca | `01/04`, payload `00 28`, ACK; watchdog 180 s |
| Avanzamento | `01/10` stato; in Searching=1 anche `01/14` contatore a un byte; pausa 250 ms |
| Completamento | Deve avere visto Searching, poi Playing=0 oppure Stop=3; stati 2/4/5 non sono terminali |
| Totale fresco | `01/13`, esattamente quattro byte BE32; un solo totale finale |
| Positivo | Stereo `01/20=01`, volume `01/22=02`, Play `01/00` con modo DAB 0 e indice BE32 0 |
| Verifica Play | Stato Playing, query strength best effort, modo `01/11=0`, indice `01/12=0`; audio ancora non verificato |
| Uscita | Stop `01/02`, ACK distinto dal cleanup GPIO; chiusura UART, stato sicuro e rilascio lock |

Nel log `2026-10-09T-dab-r8-r9-live/readable.log`: Searching a +60 ms,
contatore 0 a +100 ms, 16 a +11060, 42 a +15600, 54 a +27880;
stato 2 a +40120 e Playing a +41920. Segue
`RESULT fresh_dab_total=57 search_counter=54`, poi Play di verifica e
`R9_SCAN_RC=0`, cleanup GPIO sicuro, taint zero e storage non montato.
Il contatore intermedio 54 non e il totale finale 57. Il Play per indice
avviene dopo il totale: non spiega causalmente il primo risultato positivo.

### Catalogo, UI e ascolto

`--catalog` ripete startup e inventario, accetta 1..64 servizi. Per ogni
indice legge nome `0x2d` e info `0x49` best effort, fa Play, attende Playing,
verifica modo e indice, legge frequenza `0x46` ed ensemble `0x41` (con
fallback del payload), scrive TSV e fa Stop. I nomi sono decodificati
UTF-16BE, con controlli sui surrogate e caratteri di controllo; se il nome
manca usa `DAB N`. Non e una enumerazione passiva e non controlla SID/EId
come il prodotto attuale. Rimuove il TSV precedente prima di scrivere il
temporaneo: in caso di errore non conserva il catalogo precedente.

La frequenza osservata era inaffidabile (229072 kHz ripetuti); il catalogo
riutilizzato/persistente contiene quindi frequenze zero. `dab_catalog_load`
esige quattro campi TSV, righe complete, indici consecutivi da zero,
massimo 64 e frequenze zero oppure 174000..240000 kHz. Un file invalido
svuota la lista. Il file viene letto all'avvio, senza una nuova scansione.

Touch su una riga -> `player_request` -> porta audio ->
`linux_audio.start` -> `fm_linux_start_dab(index)` -> `fm_sequence`.
Il player separa richiesta e completamento con un request ID, ferma la
sorgente precedente prima della successiva e attende rilascio. Il controllo
DAB storico e per indice/count; manca la verifica moderna dell'identita
del servizio. Aprire la pagina non provoca autoplay.

La sequenza audio esegue safe audio, tuner off, reset/power con attese,
apertura UART, Reset/Ready/versione (qui MCU attesa esattamente 0.0.8.10),
stereo 1, volume tuner 2, Play DAB indice, verifica Playing/modo/indice.
Solo dopo inizializza MAX98089 via apertura/chiusura ALSA 48 kHz stereo
S16_LE, **zero frame riprodotti**: serve ad attivare il codec tramite
hw_params. Disabilita i mixer DAC, abilita INB1 sinistro/INB2 destro,
imposta volume speaker, power amp +2 s, rilascio fault +1 s, unmute.
Il volume UI scala percentuale a raw 0..16; mute porta raw a zero.
Il valore 16/16 del gate audio esplicito non e ogni posizione del volume UI.

Stop passa da safe audio/mixer, Stop tuner, chiusura UART e tuner off.
La versione storica considera lo step Stop concluso senza ACK se UART e
gia failed/chiusa, affidandosi al power-off successivo: e diverso dalla
traccia diagnostica `stop_ack=1`. Un timeout del player non certifica
rilascio. Il gate separato `dab-audio-test.sh` acquisisce anche PCM quiet/
playing, ma le anomalie del quiet impediscono di usarlo come misura SNR;
la qualifica di Radio1 viene dalla conferma di ascolto.

### Conclusioni e prossimo discriminante

La baseline utile e una catena composta da sistema RAM, diagnostica,
catalogo esterno e UI/player. Ripristinare il solo vecchio ELF UI non
ripristina lo scanner che trovo 57 servizi. Le differenze da confrontare
sono ordine/tempi startup, totale prima della scan, poll del contatore,
criterio terminale e rilettura finale, tenendo separata l'enumerazione
con Play storica da quella attuale senza Play.

La r9 non fornisce un contratto qualificato di inizializzazione interna
DSP/RF; Ready/versione attestano il protocollo MCU. Mancano byte UART
tuner grezzi e una condizione RF equivalente fra vecchia e nuova unita.
Il prossimo discriminante resta una timeline dell'unico owner tuner con
TX/RX e tempi prima/durante/dopo Searching, confrontabile con questa
sequenza. Nessun risultato offline attribuisce oggi lo zero al software
o giustifica un rollback live.

## Protocollo e vincoli

T4B-6D60CDB-1.2, MCU `0.0.8.10`, antenna seguita fino a CON2 FM/Band III.
UART5 PIO 115200 8N1, Reset payload `00`, attese Ready/versione e livelli
T4B 2/speaker raw 16/16 della [baseline audio](audio.md).

AutoSearch 0..40 ricostruisce il database interno anche senza ClearDB.
Non avviare scansioni senza scopo; mai ClearDB automatico. I nomi gia
memorizzati non provano ricezione attuale. J63 forza l'alimentazione,
non seleziona RF; R666 non montata, non alimentare ANT_V/TP212.

La diagnostica correla seriale/famiglia/messaggio/lunghezza, separa notifiche
asincrone e non ritrasmette comandi mutanti dopo timeout di trasporto.
L'ID a otto bit lascia il limite teorico di risposta tardiva identica dopo wrap.
Searching seguito da Stop o Playing consente conteggio fresco; Sorting e
Reconfiguring sono intermedi. Watchdog 180 s significa prova incompleta,
non zero servizi. Strength in Searching riceve NAK; nessuna scala BER/SNR
o soglia qualita e dimostrata dal valore raw.

## Procedura e artefatto RAM

R9: `firmware/ram-test-6.18/artifacts-dab-r9-final/`, con `SHA256SUMS`.
CRC kernel `513bfb27`, initramfs `f5d95b2d`, DTB `e348d47e`;
initramfs 16863116 byte. R8 esatta e r9 hanno entrambe boot da POR verificato.
Sorgenti: `tools/ram-test-6.18/dab/`.

- `dab-test.sh --inspect`: identita e totale memorizzato, senza scansione.
- Scansione esplicita con `DAB_RF_REFERENCE`, `--scan 0 40 --accept-db-rebuild`.
- `dab-test.sh --catalog`: nomi/ensemble dal database; non e una scansione.
- `dab-audio-test.sh`: gate speaker separato dopo ricezione fresca positiva;
  `--play-stored` resta una riproduzione del database, non nuova ricezione.
- `dab-ui-test.sh 180`: UI finita con catalogo in `/run/dab-catalog.tsv`.

Il test RAM rifiuta eMMC montata, proprietari tuner concorrenti, boardctl
assente/multiplo e taint. Stop ACK e readback GPIO sono controlli separati.
Alla fine nessun player, tuner/amp sicuri, speaker 0/0 Off, `tainted=0`.
Exit: 10 zero dopo scan completa, 11 non Playing, 1 incompleta,
12 Stop non confermato, 130 interruzione, 20 cleanup non confermato.
La vecchia sonda `t4b-dab-probe.c` esegue ClearDB: non lanciarla come inspect.

## App persistente e limiti live

### Enumerazione e identita R07, candidato offline del 29 ottobre

Il candidato implementa rilettura del DB, scansione RF confermata, cache,
selezione e verifica prima di ogni Play, Stop e ritorno FM. Nessuna nuova
prova radio: DB vuoto e ricezione/audio della nuova unita restano da isolare.
Le prove storiche Radio1/57 servizi sopra conservano il proprio valore.

- Home silenziosa. **Rileggi servizi DAB** enumera senza Play; **Scansione
  DAB...** richiede conferma per AutoSearch 0..40, che ricostruisce il DB
  anche senza ClearDB. Nessun ClearDB nel nuovo percorso.
- Scanner/player condividono lease e startup golden. La scan richiede
  Searching seguito da stato terminale; watchdog 180 s significa incompleta.
  Due passate verificano stato/totale, ordine, identita, nome ed ensemble.
  Zero stabile pubblica lista vuota; oltre 64, NAK, timeout, duplicati o
  metadati cambiati/incompleti falliscono conservando la lista precedente.
- Formato ricostruito da `Module1.vb` e corpo IL di `GetProgramInfo` nella
  DLL locale `firmware/reference/keystone/keystonecomm.dll`: richiesta
  `0x49` indice BE 4 byte; risposta 8 byte, byte 1 SCIdS, 2..5 SID BE,
  6..7 EId BE. Byte 0 non interpretato conservato e confrontato; SID/EId
  zero rifiutati conservativamente. Nomi `0x2d` e `0x41`: indice BE piu
  namemode 0, 5 byte, risposta UTF-16BE. Conferma target ancora necessaria.
- Impronta SHA-256 di dominio/versione, MCU 0.0.8.10 e 8 byte informativi;
  indice, nomi e metriche esclusi. Nomi/ensemble confrontati separatamente.
  Nessuna frequenza ricavata dopo Stop e nessun Play nascosto nel refresh.
- Pubblicazione dopo completamento e rilascio; writer transazionale p10
  condiviso con FM, cache v1. Cancel/errore conserva elenco non verificato;
  cache recuperata resta RO. Al boot cache/TSV non autorizzano Play:
  serve rilettura esplicita. Funzione locale senza server/account.
- La selezione porta la revisione visualizzata. Sotto lease, prima di Play
  si confrontano totale, identita, nome, ensemble, ancora identita e totale.
  Differenze bloccano la sintonia senza rimappare indici. Dopo Stop ogni
  nuovo Play ricontrolla il DB. ACK, Playing e audio sono prove distinte.
- Interrompi ricerca drena il comando UART trasmesso, poi Stop e cleanup;
  timeout non equivale a rilascio. Nessuna modifica alla golden audio.

Test mirati: DB vuoto/stabile/RF esplicita, riordino, duplicati, NAK/risposta
corta, cambio totale, cancel/capacita; player con identita/nome cambiati,
NAK e DB vuoto senza Play/unmute, poi recupero FM; runner cache/cancel/lista
vuota, guard revisione e UI conferma/Indietro/Stop. Scanner e identita player
sono due nuovi contratti ARM/QEMU. La diagnostica storica `--catalog`
esegue Play per indice e non viene richiamata dalla UI.

Gate finale `r07-prototype1-dab-20261029-01` PASS su snapshot stabile:
85/85 host, sei ARM/QEMU, 61 risultati R06 e doppio ARM identico.
ELF `d7e47784b0c2234c7763e105a22523deebb06dd6e74f01697184c36030a6f338`.
Bundle/hash completi nel [dossier app-only](application.md#candidato-app-only-prototype-1-del-28-ottobre-solo-offline).
Questi esiti verificano l'implementazione offline, non ricezione o audio DAB.

Prossima prova: rilettura senza scan; se zero, nessun Play. Solo con consenso
alla ricostruzione, scan con riferimento RF nello stesso luogo/antenna.
Con servizi presenti confrontare metadati, cache/reload, selezione, Playing,
audio, volume/mute/Stop, DAB->FM e shutdown durante enum/scan/startup/ascolto.
NAK sui metadati richiede cattura protocollo, non rimozione del controllo.

### Baseline precedente al nuovo candidato

La candidata correttiva del 27 ottobre puo mostrare una cache DAB v1 valida
gia presente al cold start; il TSV storico resta fallback consultabile. In
entrambi i casi Play persistente resta bloccato finche l'identita del DB T4B
corrente non e stata verificata. Non sono ancora implementati nell'app
enumerazione, aggiornamento della lista e verifica dell'impronta del servizio:
il DB vuoto della nuova unita impedisce di qualificare l'ascolto DAB. Nessun
AutoSearch o ClearDB parte implicitamente.
Il riesame cache aggiunge la lettura di `.previous` valida se il file corrente
e invalido, senza autorizzare nuovi commit o Play. L'ordine degli indici T4B
non e un identificatore di servizio stabile; il confronto con software DAB
che conserva ID di servizio ed ensemble e nella
[roadmap](../../roadmap.md).

App SHA-256 `2a00a4b497af04ae8384269af538f8175251077832dfe6386a54f20ccae7f6a7`,
catalogo `/persist/app/dab-catalog.tsv`, 57 nomi con SHA-256
`c97dd039e8504c7adb2e40c71c6ad71edd4feffbf654085b1eaa630c45138ce9`.
Update con previous U12, hash riletto, p10 `ro`, Home senza autoplay.
Radio1 indice 3 e FM 94,2 MHz ascoltate; stop/start ricarica il catalogo.
Il POR dopo questa installazione resta da qualificare.

La riprova RAM usava i 57 nomi della scansione precedente, non un secondo
conteggio fresco: enumerazione momentaneamente bloccata in Sorting/Reconfiguring.
Con alimentatore Radio1 e FM 98,7 MHz udibili e cleanup riuscito.
Un precedente avvio dell'amplificatore a sola batteria ha spento la radio
senza panic/cleanup: causa indeterminata, non attribuita alla UI o alla carica.
Il PCM a tuner spento e anomalo e non fornisce un riferimento SNR.

## Evidenze e prossimo controllo

Catture sotto `firmware/evidence/serial/`:

- `2026-09-17T-dab-clear-db-recheck/` e `2026-09-17T-outdoor-dab-final-2/`:
  distinguono record storici e ricezione; conservate come controprova.
- `2026-10-07T-dab-r5-live/` e `-reconnect/`: prima ricezione/audio.
- `2026-10-09T-dab-r8-r9-live/`: POR, scansione fresca e catalogo.
- `2026-10-09T-dab-r9-ui-repeat/`: ascolto UI RAM e successivo update p10,
  distinti in `NOTES.txt` e coperti dal manifesto.

Confidenza alta su Radio1, metadati e controllo; bassa su frequenze e margine
RF. Prossimi controlli: POR persistente, EMMEDAB con ascolto e stato T4B,
frequenza durante Playing stabile o confronto con ricevitore Band III.

La candidata UI offline interroga periodicamente `STREAM_GetSignalQuality`
(`0x48`, risposta attesa un byte), delimitando la lettura con modo/indice
correnti. Card attiva con valore raw, altre card `n/d`; NAK/errore elimina
la misura e non interrompe l'audio. Zero non significa dato assente. Scala,
formato e comportamento RF non qualificati sul T4B live: niente percentuali
o soglie arbitrarie. Riferimenti di protocollo locali:
`firmware/ram-test-6.18/dab-research/pidab/oceanus.h` e API vendor
`firmware/reference/keystone/demo-source/Module1.vb`. Prova discriminante:
Radio1 udibile, letture ripetute, variazione ricezione e Stop/cambio servizio
senza dati della stazione precedente. [UI](application.md#fm-e-rds).

## Nuova radio: difetto integrato e fix offline repair5

Le qualifiche Radio1 sopra appartengono alla radio precedente. Il 18 ottobre
sulla nuova unita Play DAB riceve NAK fe dopo Reset/Ready/versione/stereo/volume
confermati; Stop riceve ACK. Nessun ascolto qualificato. Il catalogo p10 da 57
nomi non prova il database interno corrente. Repair5 attende rilascio sicuro
dello scanner FM anche per DAB; test host passato, causa live del NAK non
dimostrata. Antenna condivisa, ownership UART e stato T4B sono distinti.
Prossimo gate: inspect database senza scansione, indice presente, poi confronto
avvio da silenzio e FM->DAB. Nessun ClearDB. [Piano](application.md#bundle-integrato-repair5-offline).

Il 24 ottobre 2026 sulla nuova unita, con R07 fermata, p4/p10 smontate e
diagnostica r9 verificata in `/tmp`, `--inspect` ha confermato MCU `0.0.8.10`
ma `stored_total=0`. Con antenna FM/Band III collegata in zona Roma, una
scansione esplicita `0..40 --accept-db-rebuild` e terminata con
`fresh_dab_total=0`, exit 10. Reset/Ready/versione, Stop ACK, GPIO sicuri e
`tainted=0` sono confermati; nessun ClearDB o speaker attivato. Il TSV da 57
nomi resta storico e non puo essere usato per abilitare Play sulla nuova unita.
Il prossimo discriminante riguarda ricezione/antenna/condizioni RF; il dato
non giustifica la modifica del guard DAB nella sola app.

## Misure elettriche al banco del 7 dicembre 2026

Con FM in ascolto, 3V3_RTC_DAB dopo L87 e 3V3_DAB dopo Q74 misuravano
entrambe 3,26 V stabili. Un punto verificato in continuità con l'uscita
1V2_DAB di U70 misurava 1,20 V in FM, nel passaggio FM → DAB e per tutta
la scansione, senza cali visibili al multimetro. La ricerca ha restituito
zero servizi. La prova è stata fatta al chiuso senza ricevitore DAB di
riferimento. Restano da confrontare le rail da 3,3 V durante la ricerca e
la ricezione in un luogo con copertura confermata. La stabilità letta dal
multimetro non esclude disturbi brevi o un difetto RF.

## Servizi DAB e ritorno a FM segnalati dall'utente

In una prova successiva alle misure del 7 dicembre, l'utente ha visto
comparire servizi dopo la ricerca DAB. Tornando a FM, ha osservato un
errore di sintonia. Numero di servizi, versione, testo dell'errore,
ascolto DAB e seriale della transizione non sono disponibili.
Conservare il catalogo. Il prossimo confronto è fra FM da avvio e FM
sulla stessa frequenza dopo DAB e Stop esplicito, con traccia del
rilascio del tuner e del primo errore FM.

## Percorso di regressione

La golden DAB ascoltata e Radio1 su unita precedente, artefatto r9 e app
identificati sotto; non trasferire l'indice 3 come identita universale.
Sulla nuova unita prima inspect non distruttivo, stato startup e identita
servizio; separare NAK fe, lock tuner e database ereditato da problemi RF.
Qualsiasi ricostruzione database richiede una prova esplicita. FM ram6b e
il controllo audio indipendente; una scansione negativa non lo invalida.
