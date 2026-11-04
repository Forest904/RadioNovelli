# Stato delle periferiche

**Approfondimento DAB offline:** lo schema distingue POWER_ON dalle rail
e dai bypass J55/J63; power-cycle non provato dal readback. Riprodotta con
input sintetico l'accettazione di ACK seriale 0 gia accodato prima del Reset
(host/ARM/sanitizer). Presenza nel live e nesso con DB zero **NON DIMOSTRATI**;
nessuna patch speculativa. [Risultati e misura discriminante](linux-6.18/dab.md#approfondimento-alimentazione-e-coda-uart-4-novembre).

**Audit DAB 4 novembre, solo offline:** nuovo gate R07 PASS (89/89 host,
61 risultati R06, ARM/QEMU, sanitizer, confini, fault e riproducibilita).
Replay di 4.291 risposte storiche PASS; diagnostica ricostruita identica a r9
e app identica al candidato gia provato. Nessun bug causale dimostrato,
nessuna patch/release installabile nuova. Ricezione/audio e R07 live
**NON CONCLUSIVI**; startup/polling e RX mancanti richiedono A/B sulla stessa
unita. [Confronto e test discriminante](linux-6.18/dab.md#indagine-offline-del-4-novembre-confronto-riproducibile-r5r8r9).
Nessun accesso hardware; L01-L04 non iniziate.

**Live 4 novembre `p4-6588a40f203526c6`:** staging e boot temporanei PASS;
selezione salvata R07 invariata, ritorno R07 e halt finale sicuro. Bluetooth
reconnect pendente: cancel/raccolta `release_confirmed=1` prima degli umount,
bond e reconnect al boot successivo PASS. Microfono: cancel in acquisizione,
writer `shutdown-accepted phase=4`, commit/reaping, quattro WAV con sidecar
validi e record 4 udibile dopo POR PASS. Camera 14 record, zero corrotti.
DAB con antenna estesa: DB senza RF zero, AutoSearch 0..40 completa con DB
zero, Cancel e Power lungo durante Searching con cleanup sicuro PASS;
ricezione/Playing/audio **NON CONCLUSIVI** senza ricevitore indipendente.
Le prime scansioni della sessione erano con antenna ritratta e non valgono
per la diagnosi RF. [Evidenze e hash](linux-6.18/application.md#collaudo-live-del-4-novembre-2026-candidato-p4-6588a40f203526c6).

**Consegna 4 novembre `p4-6588a40f203526c6`: PASS offline** — 89/89 host,
ARM riproducibile, otto contratti QEMU, R06, fault transazionali e doppio
bundle sistema identico; [report/hash](linux-6.18/application.md#successore-bluetooth-writer-e-dab-consegna-offline-del-4-novembre-2026).
Bluetooth pendente, writer/ACK con controllo dopo POR e DAB RF/audio
richiedono ancora live; R07 non chiusa.

**Successore offline Bluetooth/writer/DAB:** prodotto sulla base
`p4-2437d4cf858088d6`, nessun nuovo live. Reconnect ora ha cancel/raccolta
supervisionati prima di umount, con rifiuto se incerto; Microfono espone
generazione/fasi e prova con transazione WAV realmente pendente; DAB attende
Ready NAK e Sorting limitati, registra transazioni/stati e conserva guard
identita/Stop. DB zero e DAB nazionale NON RISOLTI. CD e Camera mantengono
i gate acquisiti (traccia 03 >=180 s; dieci cicli su due boot, 14 record e
zero corrotti); Browser funzionante nel perimetro concordato, follow-up F06.
[Piano futuro](../../tools/ram-test-6.18/corrective-r07/pending-live.txt).


**Follow-up live Browser/MMC `p4-2437d4cf858088d6`, 3 novembre:**
cinque altri cicli Camera sul secondo boot candidato riusciti (anteprima,
scatto, Galleria, uscita/rientro); record `00000010`-`00000014`, poi 14
record riletti senza corrotti. Reconnect Beats non disponibile riprodotto:
`radio4g-app shutdown` ha rifiutato p10 busy mentre `--bt-run` era attivo;
dopo i quattro retry ha completato smontaggi e halt. Arresta dalla UI subito
dopo l'avvio di una registrazione Microfono di 10 s ha completato cleanup,
sync, smontaggi e halt. Al POR R07 successivo nessun nuovo WAV o file parziale;
i due WAV precedenti coincidono con i sidecar SHA. La seriale non espone lo
stato interno del writer all'ACK: gate writer pendente non conclusivo.
DAB RF rinviato. R07 salvato invariato; radio in `System halted` sicuro.

**Live Browser/MMC `p4-2437d4cf858088d6`, 3 novembre, boot temporaneo:**
staging p10 e shutdown ordinario riusciti, boot salvato R07 invariato.
Browser **funzionante nel perimetro corrente** (Home, Back, Google e Wikipedia),
runtime montato RO; restano due chiusure iniziali da diagnosticare e la
fluidita UX da riprendere nella roadmap;
poi navigazione leggera riuscita secondo l'utente, con falso avviso «Pagina
occupata» su Google. CD **PASS mirato**: TOC 14, traccia 03 >=180 s con audio
continuo confermato, 01/08 e comandi riusciti, Eject solo comandato. Il
monitor MMC a power stabile ha osservato soltanto lettore vuoto: nessuna
diagnosi dell'inserimento che falliva in precedenza. Camera **PASS parziale**
per cinque cicli nel primo POR e scatti `00000005`–`00000009`; secondo POR
non provato. DAB RF **BLOCCATO** senza riferimento; shutdown con writer
pendente **NON ESEGUITO**. POR finale: R07 salvato ripristinato, nove record
Camera riletti e SHA dei 20 file nuovi invariati. Shutdown R07 ha rifiutato
due volte p10 busy per helper di reconnect Bluetooth; dopo i retry, cleanup,
smontaggi e `System halted` riusciti. Radio lasciata in halt sicuro.
[Evidenza e limiti](linux-6.18/application.md#correttivo-browsermmc-del-3-novembre-2026-offline).

**Successore Browser/MMC `p4-2437d4cf858088d6`, PASS offline 3 novembre:**
87/87 host, R06 61 risultati, ARM/QEMU, sanitizer, transazioni e due build/
payload identici. Al momento della consegna, live **NON ESEGUITO**. Dimostrata la
perdita di runtime start/idle/API nel gestore confezionato, rispetto a
scroll7/R07; ripristino nel gestore canonico. CD conserva power/fd anche dopo
deadline not-ready, con snapshot di attesa e monitor MMC esplicito. Causa
iniziale del Pioneer prima del TOC ancora aperta; CD-DA/PCM invariati dal
30 ottobre. Bundle app+sistema, nessuna nuova qualifica live. Camera cicli/POR,
DAB con riferimento RF e shutdown con writer pendente restano gate.
[Diagnosi, consegna e piano](linux-6.18/application.md#correttivo-browsermmc-del-3-novembre-2026-offline).

**Collaudo collettivo 3 novembre, boot correttivo temporaneo:** app CD buffer
`62d79ae7...` confermata sullo slot candidato; boot salvato ancora R07.
CD **FAIL prima del TOC** (`drive_status` tray open/not ready) anche dopo
reinserimento; Browser **FAIL** (ritorno spontaneo a Impostazioni secondo
l'utente). Camera **PASS mirato** per anteprima/scatto salvato/rientro;
DAB scan RF completata con DB vuoto, senza qualifica di ricezione/audio;
shutdown UI **PASS** per cleanup, sync, p4/p10 smontate e halt, senza
poweroff elettrico o writer pendente.
[Dettagli](linux-6.18/application.md#collaudo-collettivo-correttivo-3-novembre-2026).

**App CD buffer `62d79ae7...`, live 30 ottobre: PASS CD mirato e UI shutdown
durante FM.** Sul boot correttivo temporaneo il Pioneer ha trattenuto il CD,
letto TOC 14 e riprodotto tracce 01/08 con Seek, Next, Pausa/Riprendi e
Stop; l'utente conferma musica fluida. Eject solo su comando. App stop da
Home e Arresta UI durante FM hanno cleanup confermato; sync, p4/p10
smontate, GPIO sicuri, `tainted=0` e kernel halt. Dopo POR e tornato R07
salvato: app `d7e47784...`, Home silenziosa, p4/p10 RO. Restano aperti
traccia 03 lunga, Browser correttivo, Camera post-POR, DAB RF senza
riferimento e shutdown con writer/operazioni pendenti.
[Dettagli](linux-6.18/application.md#app-cd-buffer-live-30-ottobre-2026).

Nel follow-up precedente sul correttivo, doppia rilettura DAB senza RF e
reload dopo stop/start hanno lasciato DB vuoto e Play bloccato (**PASS**
controllo, RF **BLOCCATO**). Browser **FAIL**: ritorno ripetuto a Impostazioni
dopo pochi secondi anche con Wi-Fi; causa aperta.
[Evidenza](linux-6.18/application.md#follow-up-dab-e-browser-sul-correttivo-30-ottobre-2026).

**Correttivo `p4-7d80062f36a80506`: FAIL CD live il 30 ottobre.** Staging
p10 e boot temporaneo riusciti, Home silenziosa; Pioneer DVR-K06 ha trattenuto
il disco e letto TOC 14 tracce, ma traccia 03 udibile solo a tratti secondo
l'utente. Stop/cleanup e rollback al boot/app R07 riusciti; CD espulso durante
il POR di rollback. DAB RF BLOCCATO senza ricevitore indipendente; Camera e
shutdown con writer/operazioni pendenti NON ESEGUITO. App R07 `d7e47784...`
di nuovo in esecuzione, candidato solo staged. [Dettagli e hash](linux-6.18/application.md#correttivo-r07-live-30-ottobre-2026-rollback-dopo-fail-cd).

**Gate offline del correttivo: PASS** host 86/86,
R06/ARM-QEMU/fault, doppia build e payload identici. CD polling senza cicli
power, modulo Camera con riferimenti PM bilanciati, teardown runtime Browser
prima di p10. Questi esiti non qualificano audio CD, Camera o durabilita eMMC.
[Consegna e gate offline](linux-6.18/application.md#bundle-correttivo-successivo-al-live-del-29-ottobre-solo-offline).

**Prototype 1 R07 live, 29 ottobre 2026:** app-only
`d7e47784b0c2234c7763e105a22523deebb06dd6e74f01697184c36030a6f338`
installata sulla nuova radio; POR, rollback app-only e ripristino riusciti.
Home/controlli, FM scan/cache/audio/Cancel, Wi-Fi/NTP, Web su stazioni
funzionanti, Bluetooth/Web in cuffia, microSD, Camera/scatti, Microfono,
Browser pagina/Back/riapertura/cambio e persistenza hanno prove live riuscite
nei percorsi indicati nel [dossier](linux-6.18/application.md#prototype-1-r07-live-29-ottobre-2026).
DAB funziona come controllo DB: rilettura, scan RF confermata e Cancel con
cleanup sicuro; DB e rimasto vuoto e Play correttamente bloccato, quindi
ricezione/audio DAB non sono qualificati. CD espelle il disco subito e fallisce
prima del TOC. Browser funziona nei percorsi provati, con i limiti video gia
noti; clip locale e YouTube non sono stati eseguiti. Shutdown UI ha confermato
cleanup ma ha richiesto smontaggio manuale del runtime Browser prima di p10;
un primo tentativo era stato impedito anche dalla console dentro p4. Dopo POR
la Camera ha mostrato underflow Runtime PM/CSI e il servizio ha disabilitato
nuovi scatti. Questi sono i discriminanti per il prossimo bundle e per Linux;
un risultato DAB/RF non annulla FM/audio.

La roadmap ora copre il prodotto: completamento Linux/hardware, app e server.
Le funzioni desiderate non cambiano questa matrice di evidenze; LTE e limiti
residui restano aperti. Le prove live R07 del 28 ottobre sono riportate
nelle righe FM/RDS e nel documento applicazione. Le note dei bundle
precedenti sotto conservano il loro contesto.

**Fase corrente: collaudo live R07 aperto dopo il gate offline.** Le
milestone architetturali e funzionali, con gate di uscita, sono nella
[roadmap](prototype-roadmap.md). Le prove R07 live hanno copertura limitata;
la tabella seguente conserva anche i risultati storici di scroll7 e altre baseline.

Il riesame offline Prototype 1 del 28 ottobre corregge Cancel/Stop FM,
avvio scanner fallito e continuita RDS; aggiunge progresso di shutdown.
[Copertura per funzione e candidato app-only](linux-6.18/application.md#candidato-app-only-prototype-1-del-28-ottobre-solo-offline).
Il candidato del 29 ottobre implementa enumerazione/verifica DAB, cache,
scan confermata e Play controllato; RF/audio restano da qualificare. Nessuna riga live promossa, nessuna connessione
alla radio o modifica del sistema in questa sessione.

Gate finale del candidato `r07-prototype1-dab-20261029-01`: **PASS**, 85/85
host, 61 risultati R06, sei ARM/QEMU e doppia build identica. Hash completo
e bundle app-only nel documento applicazione. Nessun nuovo esito live;
il percorso DAB implementato resta da collaudare con servizi reali.

**R07 chiusa come gate offline, collaudo live aperto:** snapshot CD/SD e catalogo separati
dalle strutture pthread, runner spostati in `platform/` e teardown Browser
reaped nel worker servizi. Il controllo dei confini segue gli header
transitivi; il gate riproducibile in `tools/prototype-ui/r07/verify.py`
richiede suite host, regressioni R06, Chromium locale, audit scritture,
ARM/QEMU, transazioni, sanitizer e doppio payload. Il report
`r07-gate-20261023-03` e `PASS`: 84/84 host, 56 risultati R06 senza failure,
15/15 manager, 16/16 script e due payload identici. Candidata offline
`p4-3f959fb2970a4564`; questi esiti non promuovono le righe live
della matrice. R07 e stata poi installata: Home silenziosa, Wi-Fi automatico,
standby, FM, cache e gli shutdown app provati sono riusciti; altre superfici
restano aperte. Hash, limiti e stato installato nel
[sistema/UI](linux-6.18/application.md#r07-revisione-architetturale-e-candidata-chiusa-solo-offline).

La prima candidata correttiva del 27 ottobre ha passato il gate offline;
il suo ELF app-only e ora storico. FM cache e shutdown hanno anche prove
live del 28 ottobre; i nomi RDS restano senza esito positivo. DAB persistente
resta consultabile ma non riproducibile senza identita DB attuale.
Il riesame successivo modifica ancora FM/lease e recupero cache: quel PASS e
l'ELF non coprono i nuovi sorgenti e servono nuovo gate e nuovo artefatto.
Il gate sostitutivo `r07-cache-review-gate-20261027-01` e `PASS` offline;
app-only SHA-256 `123cd79bf4464db9e62d7e388aeb8bce087bd3c60bfb23a87778e122e827f532`.
Nessuna riga live della matrice cambia per effetto del gate.
Un audit RDS successivo cambia ancora il sorgente: l'ELF di quel gate e
storico e serve un nuovo gate prima di usarlo sulla radio.
Il gate profondo `r07-deep-cache-gate-20261027-02` e `PASS` offline; il suo
ELF app-only `e29e210b2a1f09eb82042873b04844724538a3ce951200974d109a9ce0cc623e`
e storico. Il gate corrente `r07-rds-retry-safe-20261028-02` e `PASS`;
ELF app-only installato SHA-256
`f3bad9e78e5a90c6aff6e81300a14f9985142f48da2446b5931edfbf0b119c84`.
DAB resta non qualificato; shutdown app inattiva, dopo FM e durante scan
interrotta sono riusciti live con cleanup confermato.

**Risultati R07 live del 24 ottobre:** primo POR e Home silenziosa riusciti;
timeout, standby e manopola volume reattivi; Wi-Fi connesso automaticamente
secondo l'utente. L'originale R07 ha mostrato elenco FM vuoto, scansione
automatica bloccante ed errore; Stop ha tolto la barra senza audio. Lo stesso
`FM_SCAN_STOP_UNCONFIRMED` e apparso con scroll7 avviata temporaneamente.
Il primo fix app installato ha reso FM udibile; due Stop hanno lasciato la UI
reattiva. Il successivo `radio4g-app stop` ha impiegato circa sei minuti,
restituito RC1 e lasciato il cleanup audio formalmente incerto: nel fix il
runner marcava non rilasciata una scansione mai avviata. Correzione sorgente
e test mirato esistono, ma il relativo ELF non e installato. DAB sulla nuova
unita ha DB T4B vuoto prima e dopo scansione esplicita con antenna a Roma;
nessun audio DAB R07 e stato provato. La radio e stata infine arrestata con
p4/p10 smontate e `tainted=0`. Copertura per tutte le superfici e piano della
prossima candidata app nel [sistema/UI](linux-6.18/application.md#r07-live-e-fix-fm-del-24-ottobre-2026).
Le righe storiche sotto non equivalgono a un collaudo R07 delle stesse funzioni.

**R05 chiusa solo offline:** il packager emette il manifesto v2 e include
Camera, Microfono e recupero esplicito dei temporanei p4/p10. I fault su
rename/sync/RO trattengono il lock dopo commit incerto. Suite host 81/81,
manager 15/15, script di staging/attivazione/rollback 16/16, QEMU e doppia
build/payload identici. Stage, switch e launcher derivano da template espliciti.
Nessuna misura di durabilita eMMC o nuova prova radio.

**R06 completata solo offline:** scanner/player FM→DAB con UART/PTY simulato,
prove cancel e matrice delle transizioni ampliate, con diagnostica locale
limitata. Suite host 84/84, 37 contratti
isolati entro i budget dell'harness, Chromium e ARM/QEMU passati; doppia build
ARM e doppio payload identici. Budget del simulatore UI e scritture dei figli
Camera/Microfono/Web/Chromium versionati e verificati in WSL. CD→Web→CD usa
HTTP, decoder e worker reali su server locale; un ciclo integrato attraversa
SD→Web→SD, Microfono, Camera e Browser→Web→Browser con Chromium host,
controllando cleanup e scritture dei figli. La matrice delle otto funzioni
supera il gate offline; restano da qualificare hardware, prestazioni target e
durabilita p4.
Nessuna nuova prova o qualifica sulla radio.

**R01 chiusa solo offline il 20 ottobre:** contratti, confini, inventario delle risorse e
procedura di riproduzione della baseline consolidamento9 sono descritti in
[sistema/UI](linux-6.18/application.md#r01-contratti-confini-e-baseline-offline).
61/61 test host, 12/12 transazioni, tre test ARM/QEMU e doppia build/payload
superati. I controlli host/ARM non aggiungono risultati live alla matrice.

**R02 chiusa solo offline:** arbitro comune e gate per player/scanner,
Camera/Microfono, rete, writer p10, Galleria e microSD. Suite host, build ARM,
ARM/QEMU e transazioni isolate verificate; nessuna nuova qualifica live.

**R03 chiusa solo offline:** il coordinatore riceve le intenzioni UI e conserva
l'arbitro R02 come unica autorita sui lease. Lo shutdown percorre nel runner
servizi, audio, rete, Camera, storage e display; continua il cleanup dopo un
errore ma non emette conferma se una fase, un rilascio o un commit resta
incerto. Gli archivi p4 Camera/Microfono usano runner dedicati. Per
`CAM_DELETE`, l'ACK RPC non vale come commit: il lease resta trattenuto durante
`CAM_SAVE` e un esito d'errore resta incerto. Preferenze e cache FM non
confermano piu il lease se l'avvio o il join del writer fallisce. Le snapshot
CD/microSD sono copiate con tentativi non bloccanti; Camera pubblica stato e
pixel prima dell'ACK e Browser ritira il frame solo dopo il refresh LVGL.

Suite host 74/74, build ARM con identita della nuova radio, runtime/runner FM,
writer preferenze/cache e shutdown runner su ARM/QEMU, confini transitivi e
simulatore 1024x600 superati. Touch ed encoder ripetono Stop, standby e wake
senza autoplay. Sono prove offline: nessuna nuova misura sulla radio, nessuna
prova R03 con Chromium reale e nessuna release candidata. Il lifecycle di
ioctl/join non interrompibili sul target e la qualifica hardware restano
nelle prove live successive.

**R04 chiusa solo offline:** il supervisore distingue cleanup confermato
e incerto; writer p10, worker e figli hanno attese limitate e il salvataggio
finale preferenze usa un gate dedicato. I worker Linux supervisionano gli
adattatori servizi, audio, rete, Camera e storage; il fault audio trattenuto consente
la quiescenza Camera ma blocca rete, storage, display e conferma finale.
Stop/snapshot Browser e `player_poll()` sono supervisionati in worker;
scanner/Microfono chiudono nel worker audio e i lease sono osservati dopo il
reaping. Un passo trattenuto lascia proseguire Camera, conserva lease e buffer
e nega storage/display e successo. 80/80 test host, 12/12 regressioni
transazionali, build ARM con identita nuova radio e contratti lifecycle/shutdown
ARM/QEMU superati. Chromium host reale 155.0.8059.84 ha superato chiusura,
crash e riapertura. Gli errori di chiusura
vista/Browser, Camera, touch e framebuffer negano la conferma finale; il
contesto Browser resta posseduto quando il figlio non ha cleanup confermato.
Nessuna nuova prova live o release candidata; prossimo test discriminante:
ioctl trattenuta sul target RAM con cattura seriale e verifica stato sicuro.

**Consolidamento9, solo offline:** successore di triage8 con fix scanner
UART/cancel, ownership FM/CD, cache non bloccante, preferenze asincrone e
trap transazionali che tentano RO anche dopo sync fallito. TSV DAB persistente
consultabile ma ascolto sospeso finche manca identita verificata del servizio.
Nessuna nuova qualifica live; baseline installata scroll7 invariata.
[Difetti, pipeline, matrice e variante](linux-6.18/application.md#consolidamento9-offline).


Risultati delle prove gia svolte, non una nuova verifica della radio.
**Verificato** vale per il percorso indicato; test PC, probe e inclusione
in un bundle non promuovono una funzione. I dettagli tecnici e le catture
sono nei documenti di modulo collegati sotto.

Il simulatore PC e accessibile da Windows tramite Task VS Code/WSL:
[avvio e test](../../tools/prototype-ui/README.md#comandi-principali).
La disponibilita del launcher non aggiunge qualifiche live alla matrice.
L'ambiente editor WSL dispone di profili C/C++ host/ARM; anche questi sono
strumenti offline e non cambiano i risultati delle periferiche.

**Unita corrente dal 15 ottobre 2026:** CID eMMC
`150100384753443452137d1358903400`. Stato attuale: scroll7 sulla geometria
p10 2 GiB/p4 3616 MiB, foto e WAV riusciti nei percorsi sotto. Triage8
aggiunge offline gate DB DAB, correzione cancel/Stop scanner FM e diagnostica
Browser; cache FM implementata offline, formato DAB separato senza importazione
del TSV ereditato. Nessuna nuova qualifica live.
[Ipotesi e test discriminanti](linux-6.18/application.md#triage8-dab-elenco-fm-e-browser-dopo-scroll7).

**Stato iniziale del 15 ottobre, superato dai collaudi scroll7:** CID
`150100384753443452137d1358903400`. Linux 6.18/v15 e Home avviano
automaticamente da p10; l'utente ha confermato il display. Anteprima Camera
funziona, ma scatto e registrazione Microfono sono bloccati dalla verifica
dell'archivio p4: nessun nuovo file osservato. I risultati v14/v15 di foto
e WAV nelle tabelle seguenti appartengono alla radio precedente. Identita,
stato e prossimo test della nuova unita sono in
[sistema/UI](linux-6.18/application.md#nuova-radio-in-uso-dal-15-ottobre-2026).

**Bundle finale `p4-dfda89df0e10fa3c` sulla nuova radio, 18 ottobre:**
trasferito, verificato e installato transazionalmente su p10; boot temporaneo
e Home riusciti. FM, Web radio, microSD e Web->Bluetooth udibili secondo
l'utente. Browser si chiude dopo `Caricamento interrotto` (timeout CDP,
nessun OOM/PID limit); DAB mostra errore; CD audio non legge TOC ed eject
fallisce. Dopo microSD, salvataggio preferenze fallisce e ritenta ogni 2 s
con remount p10 RW/RO: bundle non qualificato, UI fermata e radio arrestata
in stato sicuro. Fix del limite `music_tab` preparato solo offline. Camera e
Microfono non provati su p4; rollback v15 effettivo osservato nel POR del
19 ottobre.
[Comandi, misure e limiti](linux-6.18/application.md#bundle-integrato-finale-offline).

Candidata integrata r7 `p4-f18f3d3cd80c5b95` (`v1-wifi-r7`),
continuazione offline della r6 con sicurezza Wi-Fi estesa; nomi Bluetooth/Wi-Fi leggibili e NTP
automatico su uplink Wi-Fi/LTE, con retry e rinnovo. R5 conservata.
Include i fix gia verificati offline:
identita p4 coerente, stato Bluetooth, bias FM/DAB e cleanup aggiornati.
Non installata; nessun nuovo risultato live. [Verifiche e gate](linux-6.18/application.md#candidata-integrata-v1-per-la-nuova-radio).
Include fix Microfono da temporanei residui, selezione Wi-Fi a modem spento,
avvio PPP con ownership atomica e diagnostica volatile senza segreti.
52/52 CTest, configurazioni Wi-Fi/importatore ARM e riproduzione del bundle verificati;
nessuna nuova qualifica live. Le precedenti r4/r5/r6 restano conservate.

**Repair5, stato storico precedente a scroll7, solo offline:** fix preferenze microSD, attesa scanner per DAB,
riapertura CD per Eject e diagnostica Browser/CD. Nessuna nuova qualifica
hardware. Il precedente bundle resta installato; v15 resta il boot salvato.
Rollback/POR e capacita p10 sono i primi gate; [piano revisionabile](linux-6.18/application.md#bundle-integrato-repair5-offline).

**YouTube6/scroll7, variante 2 GiB installata:** successore di repair5 con runtime/kernel invariati,
frame adattivi, recupero timeout e barra laterale al posto di Su/Giu. Test PC e bundle riprodotto; YouTube 144/240p
resta da collaudare sulla radio. [Hash e gate](linux-6.18/application.md#youtube6-con-barra-laterale-scroll7-offline).
Variante identificata `p4-e26bcf787feff28d` per p10 2 GiB/p4 3616 MiB:
build ARM, manifesti e QEMU verificati offline. POR read-only ha riconfermato
il boot ponte, geometria, mount RO, hash runtime e `tainted=0`. Il 20 ottobre
staging e scambio boot sono riusciti con hash, sync, mount RO e arresto sicuro;
il primo POR ha avviato scroll7 da p10 con p4/p10 RO e `tainted=0`; l'utente
ha confermato Home leggibile e touch. Probe Browser `pipe`/`local` riusciti;
`light` senza Wi-Fi ha dato `unreachable` con cleanup. Wi-Fi ha poi ottenuto
IP/DNS/ora NTP e le preferenze risultano salvate. Browser/YouTube6 e DAB
hanno fallito due gate distinti; FM/audio, CD, Web radio, microSD WAV e un MP3,
foto e WAV Microfono hanno risultati live descritti nella matrice. La
ripetibilita dell'anteprima Camera dopo POR resta aperta. Il rollback sulla
nuova geometria e il ponte, non v15 originale.
La prima apertura YouTube dalla UI ha mostrato il frame, poi «pagina lenta»
e infine `Pronto`: consenso visibile, scroll funzionante e consenso chiuso
secondo l'utente. Contenuti e video ancora da verificare; scroll7 provato
solo sulla pagina consenso. Poi Browser si e chiuso spontaneamente, con
cleanup sicuro e ritorno alle Impostazioni: gate YouTube6 fallito, causa
ancora da discriminare. La seconda apertura diagnostica ha riprodotto
`BROWSER_BRIDGE_FAILURE type=ProtocolError`, senza OOM; UI normale
ripristinata. Un probe separato senza Wi-Fi e risultato `unreachable` e non
qualifica la pagina.

## Sistema, display e controlli

**Storage/release, 19 ottobre:** la nuova radio ha ora p10 ext4 da 2 GiB
e p4 ext4 ricreata da 3616 MiB, con UUID conservati. Dopo due POR il boot
ponte `p4-497eb99b5e6c3249` ha montato entrambi i volumi RO e avviato
UI/Camera; i file di prova su p10/p4 conservano gli SHA dopo spegnimento.
P10 ha 1605487 KiB liberi, p4 3369400 KiB; `tainted=0`. Boot areas, p6
e partizioni non coinvolte hanno SHA invariati. I contenuti p4 precedenti
sono stati sacrificati con l'autorizzazione dell'utente, senza backup esterni;
l'inversa puo ricreare la geometria ma non i dati non esportati. Il rescue
RAM indipendente da p10 e stato provato anche dopo il resize: boot senza
mount eMMC, CID/geometria/UUID corretti, `e2fsck -fn` p4/p10 puliti.
Qualifica funzionale Camera/Microfono ancora aperta. Gestore release con
14 test host, non integrato nel boot ARM.
[Piano e limiti](linux-6.18/application.md#spazio-p10-e-gestore-delle-release-preparazione-offline).

SSH e aggiornamenti remoti sono una [feature pianificata per v2](prototype-roadmap.md#server-e-app-servizi-connessi):
non implementata, nessuna prova live e nessuna modifica al bundle v1 corrente.

| Periferica | Risultato live | Limite residuo |
| --- | --- | --- |
| Console J62/UART4 | U-Boot/Linux, `ttymxc3`, 115200 8N1 | Nessuno nel percorso provato |
| Boot RAM | YMODEM, CRC, Linux/initramfs/DTB senza mount eMMC | Conservare il contratto RAM |
| eMMC U26/U28a | Vecchia radio: update/rollback app; nuova radio: p10 2 GiB, p4 3616 MiB, boot ponte e dati di prova riletti dopo POR; recupero RAM provato dopo resize | P6 non contiene rescue Linux; v15 originale richiede geometria precedente |
| Dati U27 | Preferenze/reti/bond integri dopo POR; Wi-Fi IP/DNS e reconnect Beats, Home silenziosa; dati assenti/corrotti e rollback U25 | Password errata, Dimentica e fault eMMC non indotti live; Italia fissa v1 |
| Display LVDS | 1024x600 RGB565 e barre stabili da POR | Altri profili non qualificati |
| Backlight/U23 | Quattro livelli percepibili; timeout conserva FM, standby sicuro, primo touch consumato e wake senza autoplay | Zero resta acceso al minimo; Web/CD/BT non riascoltati su U23 |
| Touch | `edt_ft5x06`, I2C3 0x38, bordi/cinque punti, LVGL bersagli/liste/scroll | Carico integrato rete/audio da qualificare |
| Manopole | Due rotary-encoder nei due versi; volume speaker FM/CD verificato | Copertura completa di tutte le pagine/sorgenti |
| Power/mute | KEY_POWER/KEY_MUTE, press/release; volume/mute FM dalla UI | Arresto in tutte le combinazioni sorgente/servizi |
| LED | PCA9685 I2C3 0x60, canale 0 ed entrambi gli anelli, ripristino OE/registri | Altri canali/colori |
| Arresto U24 | Pressione lunga durante FM, cleanup, sync, p10 smontata e halt; autoboot persistente | Poweroff elettrico non disponibile secondo kernel; Web/CD/BT e fault aperti; un POR con errore PMIC |

Riferimenti: [sistema/UI e recupero](linux-6.18/application.md),
[display e controlli](linux-6.18/display.md),
[baseline RAM](linux-6.18/README.md).

## Audio e sorgenti

| Periferica/funzione | Risultato live | Limite residuo |
| --- | --- | --- |
| MAX98089 | ALSA playback/capture 48 kHz, mixer speaker e cuffie | Solo route provate; cleanup bias microfono dopo FM/DAB aperto |
| TPA3116D2 | Power/fault/unmute, ascolto e cleanup inverso | Potenza/distorsione strumentale |
| Speaker interni | Toni e FM, CD/Web/DAB nei rispettivi gate | Separazione stereo con sorgente adatta |
| Speaker esterni | RL2/J34 sinistro e RL1/J33 destro separati | Coppie UI non automaticamente qualificate |
| Cuffie cablate | Scale L/R e T4B INB1/INB2 udibile | Jack automatico bloccato: JACK_SENSE_OLD separato dal codec; transizione da verificare sulla nuova unita |
| Microfoni | Nuova radio scroll7: duale J18+J19 registra WAV stereo 48 kHz di 10 s su p4, sidecar SHA concorde, playback udibile dagli speaker; WAV riascoltato dopo POR con UI reattiva | Bias dopo FM/DAB e lati fisici da verificare |
| FM U10-U12 | Nuova radio scroll7: T4B conferma 90,7/101,8/101,9 MHz, audio reale speaker, volume e Stop; R07 live 28 ottobre: scan esplicita 62 frequenze, commit e reload cache, selezione 101,9 MHz udibile, Stop e shutdown app confermati; ultimo reload 64 voci/generazione 2 senza autoplay | POR fisico, Camera/Microfono->FM e altri shutdown da provare. Cache distinta dalla ricezione live; SNR non disponibile |
| RDS | Baseline storica same-tune 87,6 MHz; R07 live: PI/PS provati su 101,9 e 87,6 MHz, PS NAK ripetuto; ultimo ELF mantiene UART `failed=0` dopo nove retry e audio/Stop corretti | Nessun nome positivo UI o cache validato; indagare risposta PS T4B su stazione corrente prima di assegnare nomi |
| DAB | Sulla radio precedente: Radio1 udibile e 57 servizi ricevuti; sulla nuova con scroll7: `DAB_START index=3`, NAK T4B `status=3 nak=fe` allo startup, UI «Errore DAB» senza audio | Gate fallito sulla nuova; niente ClearDB; isolare startup/servizio prima di una nuova release |
| Catalogo Web U14 | 1617 voci Italia/2 Roma, selezione, scroll e stati assente/vuoto/invalido | Roma non esaustiva; elenco non garantisce stream funzionanti |
| Web U15 | Nuova radio scroll7: stream MP3 decodificato 44,1→48 kHz, audio speaker e Stop confermati; `WEB_CLEANUP safe=1 failed=0`, con periodi di buffering; catalogo locale presente | Una stazione provata, non l'intero catalogo; HE-AAC con campioni finiti, HLS intermittente |
| Browser r8/YouTube6-scroll7 | Nuova radio scroll7: probe pipe/local riusciti, consenso YouTube visualizzato e scroll funzionante; due chiusure spontanee durante caricamento/resize, la seconda con `BROWSER_BRIDGE_FAILURE type=ProtocolError` e cleanup sicuro | Gate Browser/YouTube6 fallito: nessun video/audio qualificato; isolare ProtocolError, poi clip controllata e prove video. [Piano](linux-6.18/application.md#youtube6-con-barra-laterale-scroll7-offline) |
| CD U16/U17 | Nuova radio con scroll7: TOC 14 tracce, Play tracce 1 e 4 con audio speaker confermato, cambio traccia e `CD_EJECT ok=1` con espulsione fisica | Dopo Eject TOC a vassoio vuoto fallisce a `drive_status=2` come atteso; ripetizione dopo POR ancora aperta |
| Web/CD->BT U22 | Beats Fit Pro: ascolto, volume/mute/Stop, perdita senza fallback e ripresa; Web anche con link durante Play | Switch CD speaker->BT durante Play non osservato; latenza/errori persistenti aperti; FM->BT richiede PCM T4B |

Riferimenti: [audio/FM/microfoni](linux-6.18/audio.md),
[DAB](linux-6.18/dab.md), [matrice audio UI](linux-6.18/application.md#matrice-audio).
Le riprese FM e CD da 180 s con manopola destra sono verificate separatamente;
la candidata integrata `ram11l-video-knob` attende ancora il proprio cold boot.

## Rete, storage e camera

**Bluetooth:** segnalazione di intermittenze audio chiusa il 15 ottobre 2026
sulla conferma dell'utente: ultimo ascolto fluido. Resta aperto il testo di
stato nelle Impostazioni non aggiornato con cuffie connesse.
[Dettagli e verifica](linux-6.18/bluetooth.md#bug-attuali-segnalati).
Nessuna nuova misura in questa sessione; la conferma non estende la qualifica
alle coppie FM/DAB->BT, il cui routing resta da verificare.

| Periferica | Risultato live | Limite residuo |
| --- | --- | --- |
| Wi-Fi WL1837 | SDIO/wl18xx, WPA2/DHCP/DNS/IP/HTTP; UI U13; salvataggio e autoconnect U27 | R7 Personal/Enterprise/Open/OWE/legacy costruita e verificata offline; nuovi metodi, RF/throughput e POR da collaudare. Captive portal esclusi. [Bundle e gate](linux-6.18/wifi-network.md#candidata-r7-costruita-offline) |
| Bluetooth/BLE | UART3 PIO RTS/CTS 3 Mbit/s, HCI BR/EDR+LE; ram13q A2DP stereo, reconnect, Wi-Fi simultaneo e regressione FM | Solo A2DP Source/Beats Fit Pro; altri profili e RF non qualificati |
| Pairing UI U21 | Discovery, pairing, link, disconnessione/reconnect, perdita, Dimentica e nuova associazione | Cancel/rifiuto durante Pair, secondo bond e helper indisponibile; POR/bond qualificati separatamente in U27 |
| microSD J7 | Nuova radio scroll7: exFAT RO, 54 file indicizzati senza scarti, WAV e un MP3 di 30 s udibili dagli speaker, Stop funzionante; `U27_PREFERENCES_SAVE committed=1` e `loaded=1` dopo POR | Secondo `item=3` non decodificato (zero frame), formato da identificare; valori specifici preferenze dopo POR non confrontati |
| Indice/WAV/MP3 U18-U20 | Nuova radio scroll7: reader enumerato, mount exFAT RO, indice 54 file, WAV e un MP3 udibili con Stop sicuro | Altro `item=3` fallito, seek e rimozione durante playback da provare |
| Lettore J8 | Initio 13fd:1140, MATSHITA UJ-85JS FWR7, `/dev/sr0`; CD-DA, eject/reinserimento, WAV PC e speaker | DVD dati/video e masterizzazione non qualificati |
| Camera OV5640 | Nuova radio scroll7: OV5640 VGA 640x480, anteprima, scatto `00000001`, salvataggio p4 verificato con SHA; foto visibile in galleria anche dopo POR | Un nuovo tentativo di anteprima dopo POR ha dato `Runtime PM usage count underflow` e `pipeline start failed -6`; servizio in stato sicuro, causa da isolare. Audit `CSI_SENS_CONF` aperto |
| p4 dati | Nuova geometria: foto Camera `00000001` e WAV Microfono con SHA invariati dopo POR, riaperti visivamente/acusticamente dall'utente; file di prova SHA invariato | Nessun backup esterno p4/p10; quote ed errori indotti non qualificati |

Riferimenti: [Wi-Fi](linux-6.18/wifi-network.md),
[Bluetooth](linux-6.18/bluetooth.md), [storage/media](linux-6.18/storage.md),
[Camera](linux-6.18/camera.md).

## Ora, alimentazione e periferiche residue

Dossier dedicati: [RTC](linux-6.18/rtc.md), [alimentazione](linux-6.18/power.md),
[INA226](linux-6.18/ina226.md), [batteria](linux-6.18/battery.md),
[Ethernet](linux-6.18/ethernet.md). L'[indice completo](linux-6.18/README.md)
collega ogni modulo alla propria baseline e ai limiti, anche quando non qualificato.

| Periferica | Risultato | Limite residuo |
| --- | --- | --- |
| RTC PCF85063 | I2C0 0x51, hctosys valido e rifiuto power-loss; RTC/Linux concordi a radio accesa su batteria | Retention a radio davvero spenta non verificata; fallisce POR/WDOG senza batteria |
| Ora/diagnostica U25 | Salva e rilettura, Italia/UTC coerenti, NTP richiesto dall'utente, HTTPS/Web e FM | SNTP non autenticato; titolo finale non rivisto live; recupero dopo esaurimento batteria da qualificare |
| INA226 | Letture 3,2825 V e 5,0125 V | Accuratezza da confrontare con multimetro |
| LTC2944 | Progetto/bus/indirizzo documentati | Scaling, sense resistor e letture live; integrazione batteria rinviata esplicitamente |
| Telit LE910-EU V2 | Servizio/UI v1 SIM/APN/PPP, esclusione Wi-Fi/LTE e cleanup implementati offline | Identita/power/SIM, rete e dati instradati su ppp0, cleanup e regressioni ancora da provare |
| Ethernet | MAC presente, porta/MagJack assenti | Eventuale adattatore USB non qualificato |

Riferimenti: [ora e arresto](linux-6.18/application.md#display-standby-ora-e-arresto),
[LTE](linux-6.18/cellular.md), [hardware](hardware-baseline.md).
Il prossimo lavoro e nella [roadmap](prototype-roadmap.md); U26/U28a non e
piu una milestone futura. Nessun nuovo risultato hardware e attribuito
alla sola riorganizzazione documentale.
