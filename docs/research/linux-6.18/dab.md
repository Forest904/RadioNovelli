# DAB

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


## Collaudo del 3 novembre e prossimo contratto

Scansione esplicita completata: `DAB_ENUM_COMPLETE count=0 rf_scan=1`,
lista vuota e Play bloccato, senza ClearDB. Ricezione/audio restano aperti;
il successore Browser/MMC non cambia protocollo o criteri RF. Servono un
ricevitore indipendente nello stesso punto e servizi freschi verificati prima
di qualificare Play/audio. Shutdown durante scan vale solo se Searching e
ancora osservato all'accettazione, non se il lavoro e gia concluso.
[Dossier](application.md#correttivo-browsermmc-del-3-novembre-2026-offline).

La sessione app-only CD buffer del 30 ottobre non ha esercitato DAB; il
ricevitore indipendente resta assente e la discriminazione RF **BLOCCATO**.
Nessun ClearDB. [Stato finale](application.md#app-cd-buffer-live-30-ottobre-2026).

## Live correttivo del 30 ottobre 2026

Un follow-up temporaneo sul candidato `817316e3...` ha eseguito due
**Rileggi servizi DAB** dalla UI, entrambi `DAB_ENUM_COMPLETE count=0
rf_scan=0`; la lista e rimasta vuota e la UI reattiva. Dopo stop/start app,
lista ancora vuota e Play bloccato. **PASS** controllo DB/ownership senza
RF, nessun ClearDB; servizi, ricezione e audio ancora **BLOCCATI**.
[Cattura](application.md#follow-up-dab-e-browser-sul-correttivo-30-ottobre-2026).

**BLOCCATO** per discriminazione RF: l'utente non disponeva di un ricevitore
DAB indipendente nello stesso punto. Nessuno scan, ClearDB o test audio sul
candidato; protocollo T4B non acquisito. Il boot temporaneo e terminato con
rollback dopo FAIL CD. Il DB resta documentato dal live R07 precedente;
nessuna nuova qualifica di ricezione o servizi.

## Bundle correttivo successivo al live R07

Protocollo, enumerazione, identita e UI DAB invariati; regressioni offline
PASS. RF e causa del DB vuoto BLOCCATO fino a ricevitore indipendente nello
stesso punto e cattura T4B TX/RX. Niente ClearDB o criteri allentati. Servizi,
doppia enumerazione/cache/reload, Playing e ascolto utente, volume/mute/Stop,
DAB->FM, Cancel e shutdown realmente pendente NON ESEGUITO sul
[candidato](application.md#bundle-correttivo-successivo-al-live-del-29-ottobre-solo-offline).
La diagnostica storica `--catalog` include sintonie: non e rilettura innocua.

## Prototype 1 R07 live, nuova radio, 29 ottobre 2026

App `d7e47784...`: rilettura DB senza RF (`count=0`), scan RF esplicita con
antenna collegata (`count=0`), Cancel (`safe=1 cancelled=1`), cache 2/0 riletta
dopo stop/start. L'utente conferma lista vuota e Play bloccato; p10 torna RO
e GPIO sicuri. Il percorso app funziona per controllo, scansione e sicurezza,
ma ricezione e audio DAB restano non qualificati. Nessun ricevitore RF di
riferimento era disponibile. Prossimo discriminante: confronto nello stesso
punto con ricevitore DAB noto, poi cattura protocollo T4B se il DB resta vuoto.
Nessun ClearDB. Shutdown durante scan pendente non eseguito: la scan era
terminata prima dello stop. Cattura `firmware/evidence/serial/r07-prototype1-live-20261029/`.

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
