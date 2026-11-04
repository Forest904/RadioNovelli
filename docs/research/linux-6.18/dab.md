# DAB

**Decisione utente, 4 novembre 2026: chiusa operativamente fino a nuovo
avviso.** Indagine software e collaudi DAB sospesi; nessuna ulteriore attivita
DAB va avviata implicitamente. Ricezione/audio e causa del DB zero restano
NON CONCLUSIVI, senza trasformare la sospensione in qualifica tecnica.
I prossimi test descritti sotto sono conservati per un'eventuale riapertura.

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

I 437 file non Markdown sotto `tools/prototype-ui` coincidono con lo snapshot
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
provati. [Report regressioni e tempi](../../../firmware/ui-prototype/dab-startup-followup-20261104-01-delivery/dab-followup-20261104-02/report.json),
[matrice worker](../../../firmware/ui-prototype/dab-startup-followup-20261104-01-delivery/dab-startup-worker-20261104-04/report.json),
[inventario sistemi](../../../firmware/ui-prototype/dab-startup-followup-20261104-01-delivery/dab-system-20261104-03/report.json).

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

[Report e sorgente esatto del replay](../../../firmware/ui-prototype/r07-dab-audit-20261104-01-delivery/replay/report.json).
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
Il [piano versionato](../../../tools/prototype-ui/services/dab-plan-v1.json)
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
L'indagine resta sospesa; i piani sotto valgono solo dopo riapertura esplicita.

## Stato corrente e lavoro di prodotto

Radio1 e stata ascoltata sulla radio precedente. Sulla nuova radio scroll7
Play ha ricevuto NAK fe; il catalogo ereditato non prova identita dei servizi.
F01 richiede diagnosi startup/servizio e catalogo verificato, senza ClearDB implicito.

R07 e in collaudo live: [roadmap](../prototype-roadmap.md) e
[matrice periferiche](../peripheral-status.md) distinguono obiettivi e prove.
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
[roadmap](../prototype-roadmap.md#piano-storico-del-bundle-di-regressione-r07-27-ottobre).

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

## Percorso di regressione

La golden DAB ascoltata e Radio1 su unita precedente, artefatto r9 e app
identificati sotto; non trasferire l'indice 3 come identita universale.
Sulla nuova unita prima inspect non distruttivo, stato startup e identita
servizio; separare NAK fe, lock tuner e database ereditato da problemi RF.
Qualsiasi ricostruzione database richiede una prova esplicita. FM ram6b e
il controllo audio indipendente; una scansione negativa non lo invalida.
