# Roadmap del prodotto Radio4G

<a id="priorita-del-pilota"></a>

## Priorità del pilota

R01–R07 sono chiusi offline. Linux, app e servizi Django sono già integrati
per parte dei percorsi. La [matrice](peripheral-status.md#qualifica-del-prodotto)
indica le prove mancanti. L'ordine proposto per il consolidamento è il seguente.

La [riorganizzazione](../../app/ARCHITECTURE.md) di `stabilization-1` è
consolidata in `aa22fc9`. La candidata `equalizer-1` ha superato R06/R07.
Il prossimo collaudo audio parte dal [confronto Web sugli speaker interni](linux-6.18/audio.md#equalizzatore-del-pilota).
La matrice separa prove simulate e live.

1. **Fissare il riferimento**. Confrontare [installato e candidata](linux-6.18/application.md#orientamento-e-identita-corrente), eseguire l'audit offline e associare ogni difetto a versione, livello e prova riproducibile.
2. **Chiudere le regressioni audio**. Verificare riconoscimento CD e DAB, EQ, DVD e interruzioni Web. Separare errori del servizio, assenza di risultati e problemi PCM.
3. **Verificare la continuità**. Ripetere cambi sorgente, Stop, perdita rete e indisponibilità server. Registrare durata, memoria, processi, errori e ritorno allo stato sicuro sulla stessa build.
4. **Verificare il recupero**. Provare aggiornamento interrotto e rollback manuale con conservazione dati e ritorno RO. Distinguere rollback app e rescue di sistema.
5. **Decidere il rilascio**. Riesaminare i criteri delle milestone incluse, le eccezioni e la compatibilità app-server sulla stessa candidata. Documentare ciò che resta escluso.

Le prove sulla radio richiedono autorizzazione esplicita. Le sezioni datate
seguenti conservano la sequenza storica. Le milestone descrivono requisiti
e criteri di chiusura, anche quando una prima implementazione esiste già.

## Stato della radio di sviluppo al 6 dicembre 2026

La sola unità di sviluppo avvia lo slot compatibile con p10
da 2,5 GiB. `openssl-pthread-2` è stata installata tramite OTA firmato da
`openssl-pthread-1`: R07 PASS, salvataggio preferenze e cleanup verificati,
FM e Stop confermati dall'utente, boot dopo POR con Wi-Fi/NTP/HTTPS riusciti.
Il rollback manuale della sola app resta disponibile. Questo risultato
chiude il collaudo dell'OTA app-only su questa unità;
non qualifica DVD, DAB, LTE prolungato, video o altri gate di produzione.
[Identità, prove e recupero](linux-6.18/application.md#stato-corrente-della-radio-di-sviluppo-6-dicembre-2026).

## Esplora Web del 3 dicembre 2026

Il server f48abbb è attivo sulla VPS. Il primo import Radio Browser ha
registrato 1.817 candidate italiane, ancora da approvare per la
pubblicazione. Gli endpoint Esplora espongono le otto stazioni già
pubblicate. Il sync di connected-11 ha restituito gli stessi byte prima e
dopo il deploy. Backup della VPS con ripristino PostgreSQL in un database
separato e verifica dell'archivio di stato riusciti prima della migrazione.
[CI e deploy](https://github.com/Forest904/RadioNovelli/actions/runs/46998337878).

Il client Esplora è preparato offline per il futuro bundle cumulativo.
Verificati collegamento HTTP a PostgreSQL di staging, filtri combinati,
conteggi e logo su host e su ARM in QEMU. Due build ARM hanno prodotto
lo stesso ELF (SHA-256 `f05e5547…`). Suite host 102/102. Il simulatore ha verificato
filtri durante la riproduzione e Stop. La cache delle pagine resta in RAM
durante la sessione. Restano da qualificare la fluidità delle nuove
candidate e l'interazione sulla radio quando sarà preparato il bundle.
[Catalogo e procedura editoriale](../../server/README.md#esplora-web-e-radio-browser).

## Servizi connessi: collaudo live del 29 novembre 2026

Ricerca YouTube tramite la pagina leggera dello staging, primo risultato nel
player ufficiale, audio/video e Indietro verso la ricerca verificati sulla
radio. L'utente accetta il percorso funzionale a 480p; restano frequenti
pause di buffering, quindi la fluidità non è qualificata. Il correttivo
DNS app-only `connected-7` ha superato R07 host/ARM/QEMU/R06 offline ed è
stato installato sulla baseline `connected-6` con preflight concorde;
`current` è `connected-7`, `previous` conserva `connected-6` e p10 è RO.
Il primo avvio ha ricevuto il catalogo Web ampliato a 14 stazioni; l'utente
ha confermato la lista sul pannello e audio pulito da Radio Rock 106.6.
Le altre nuove voci restano da qualificare. Durante il test iniziale
il Wi-Fi risultava associato senza traffico verso il router; la
riassociazione lo ha ripristinato.
Il controllo esteso delle 14 voci ha mostrato molti URL irraggiungibili.
Lo staging espone ora una selezione completa di dieci emittenti, tutte
raggiungibili e decodificabili dal PC. Il sync sulla radio è riuscito e la
copia precedente è conservata; il conteggio sul pannello e la verifica
individuale degli stream sul target sono il prossimo gate live.
Il giro completo ha poi confermato cinque stream puliti e cinque con
buffering. Lo staging e la radio hanno ricevuto la revisione Web da otto
voci con loghi ufficiali, mantenendo la copia precedente; i tre sostituti
AAC richiedono ancora ascolto sul target. La produzione dei marchi richiede
verifica dei diritti di redistribuzione.
La revisione Web 12 sostituisce Otto FM, che ha mostrato buffering, con
Radio Easy Network. Il sync live è riuscito con copia precedente conservata;
l'utente ha confermato logo e audio pulito di Easy Network, oltre alle altre
sette voci. La selezione da otto è congelata sullo staging per questo
collaudo. Restano fuori dalla qualifica la continuità di lungo periodo e i
diritti di redistribuzione dei loghi in produzione.
Proseguono catalogo e miniature Web/FM, sync durante l'ascolto, riconoscimento
per sorgente, diagnostica e aggiornamenti firmati. La prova discriminante
per YouTube è una sessione più lunga con rete stabile e misure dei buffering.
[Dettagli, hash e recupero](linux-6.18/application.md#client-connesso-stato-live-del-29-novembre-2026).

## Stato live del 21 novembre 2026

Boot salvato R07 invariato; app-only di osservabilita `76f8c59d...`
installata dopo backup corrente 95/95 file verificato. DAB con antenna
estesa: 130 campioni sempre zero, DB/enumerazione zero, UART/GPIO e
rilascio osservati; FM 98,7 MHz udibile e Stop riuscito. F01 resta aperta
per ricezione/audio DAB e causa dello zero. CD Pioneer si ferma prima del
TOC con espulsione fisica riferita dall'utente; Browser primo avvio
fallito, poi Home/pagina leggera/Back riusciti due volte. I residui CD e
Browser restano F02/F06. Il candidato integrato L01-L04 e stato staged e
avviato temporaneamente, senza promozione persistente; il collaudo ha
identificato il FAIL dell'helper GPIO LTE. Il fix sorgente ha superato il
gate mirato e la prova solo RAM, ma richiede un nuovo bundle. La prova SIM,
registrazione e PPP e bloccata dall'assenza dell'adattatore SIM. Backlight
fisicamente acceso a livello software zero, retention RTC, poweroff elettrico,
recupero completo e freeze restano aperti.
[Evidenza e identita](linux-6.18/application.md#ripresa-live-del-21-novembre-2026).

## Implementazione offline L01-L04 avviata il 6 novembre 2026

Il nuovo incarico autorizza progettazione, implementazione e test offline
L01-L04; supera i precedenti divieti di avvio della fase L limitatamente
al software. La consegna originale era solo offline; il successivo
collaudo live e registrato sopra.
Contratti energia/backlight/RTC, osservabilita LTE e strumenti di inventario
sono implementati e verificati offline nel candidato `p4-fac40b728d90e0a2`.
Consegna integrata riproducibile e staging con fault PASS; recupero live,
qualifica L01-L03 e freeze restano aperti. Hash e riesame nel documento
[sistema/app](linux-6.18/application.md#blocco-l01-l04-preparazione-offline-e-protocollo-live).
[Strumenti e limiti](../../tools/ram-test-6.18/system-contract/README.md),
[matrice requisiti](../../tools/ram-test-6.18/system-contract/requirements.json).


<a id="piano-del-prossimo-bundle-di-regressione-r07"></a>
<a id="stato-corrente-r01-r07-e-decisione-dab"></a>

## R01-R07 e decisione DAB di novembre

Nuovo incarico del 4 novembre: app-only DAB verificata con gate R07/R06 PASS,
preflight live R07 concorde, scansione zero servizi, Cancel sicuro e FM
udibile/Stop confermati. Play/ascolto DAB non eseguiti senza servizi freschi;
non si avviano L01-L04 o misure fisiche. Il boot salvato R07
e il candidato temporaneo `p4-6588a40f203526c6` restano distinti.
[Dettagli e limiti](linux-6.18/application.md#aggiornamento-app-only-dab-del-4-novembre-2026).

Decisione precedente del 4 novembre 2026: **riaperta la sola indagine
DAB offline**. Collaudi hardware sospesi; nessuna connessione radio o avvio
L01-L04 in questo incarico. Patch offline di ownership UART/GPIO dopo
collisioni riprodotte fino a DB zero su PTY; non dimostra la causa live e
non qualifica ricezione/audio. Candidato e bundle invariati. Prossime
diagnosi solo software interne, senza multimetro o oscilloscopio.
Le prove e le ipotesi restano nel [documento DAB](linux-6.18/dab.md).
Questa decisione supera la sospensione software precedente; i richiami
storici sotto non autorizzano collaudi hardware DAB.

**R01-R07 non hanno lavoro di refactoring offline ancora da chiudere.**
Contratti, confini, ownership, lifecycle, persistenza, test e revisione
architetturale hanno superato i rispettivi gate. Il successore del 4 novembre
ha anche il gate completo R07/R06 PASS. Le liste di difetti e prove nelle
sezioni datate descrivono lo stato di allora, non una nuova lista cumulativa.

Il collaudo integrato successivo al refactoring resta distinto:

- Acquisiti: FM/scan/cache/Stop, controlli/Home, Wi-Fi/ora, percorsi Web e
  microSD provati, persistenza e rollback app-only; successivamente CD,
  dieci cicli Camera su due boot, Browser nel perimetro corrente. Il 4 novembre
  sono passati anche shutdown con reconnect Bluetooth pendente e writer
  Microfono attivo, con dati riletti dopo POR. Non riproporli come mancanti.
- Copertura live residua: nome RDS positivo, attribuzione Web per formato,
  CD->Bluetooth e transizioni non provate, caso microSD storico zero-frame,
  rollback di sistema scroll7 non eseguito. Sono limiti di qualifica da
  distinguere da nuovi difetti dimostrati; non riaprono da soli R01-R06.
- Il candidato `p4-6588a40f203526c6` e stato provato con boot temporanei;
  il boot salvato resta R07 con app `d7e47784...`. L'eventuale adozione
  persistente del candidato e una decisione separata, non gia effettuata.
- Poweroff elettrico, retention RTC, cause hardware residue e completamento
  Linux appartengono alla fase L; Browser avanzato/YouTube e nuove funzioni
  alla fase F. Non sono refactoring R01-R07 rimasto da implementare.

Non si dichiara qui una qualifica integrata completa o di produzione.
Nessuna nuova prova hardware, promozione del candidato o attivita L01-L04
e autorizzata da questo aggiornamento. [Evidenze correnti](linux-6.18/application.md#collaudo-live-del-4-novembre-2026-candidato-p4-6588a40f203526c6).

## Direzione del prodotto

Linux 6.18 su hardware originale, app C/LVGL con backend locale e frontend,
server pilota Python/Django nella stessa repository. Funzioni locali indipendenti
da server/account; aggiornamenti ordinari della sola app scelti dall'utente,
rollback manuale e cataloghi aggiornati durante l'uso connesso.
Percorso attuale di consolidamento e qualifica integrata. Nessuna installazione o bring-up da rifare.

<a id="direzione-e-stato-corrente"></a>
<a id="prossimo-ciclo-dopo-il-collaudo-live-del-29-ottobre"></a>
<a id="candidato-correttivo-prototype-1-preparazione-offline-del-28-ottobre"></a>
<a id="piano-storico-del-bundle-di-regressione-r07-27-ottobre"></a>
Le precedenti liste datate del collaudo R07 sono sostituite dallo stato
corrente sopra e dalle [prove per candidato](linux-6.18/application.md).
Contratti permanenti: cataloghi senza autoplay, cache distinta da ricezione,
identita verificata prima di Play, Stop prioritario, nessuna falsa conferma
di cleanup/commit. Prove host e bundle riproducibili non qualificano hardware.
Le procedure di sviluppo restano nel [README app](../../app/README.md).

## Metodo e ordine delle milestone

R01-R07 sono chiuse come contratti offline. Il primo boot R07 e le prove FM
del 24 ottobre sono evidenze live circoscritte, non una qualifica integrata.
R01-R07 costituiscono il percorso obbligatorio offline;
i test di R06 accompagnano ogni migrazione, non arrivano solo alla fine.
Le feature F01-F06 si preparano offline sui nuovi contratti; U29 e la parte
hardware di U30 vengono dopo il gate R07 e una successiva fase live concordata.
I contratti di aggiornamento e catalogo si definiscono nel percorso R05/S01;
R06 copre solo diagnostica locale. Il contratto remoto della telemetria e
rinviato a S01/S03;
il server si implementa dopo la fase app. L01-L04 chiudono la base Linux prima
del suo congelamento; L05 e opzionale. Le F esistenti restano percorsi funzionali,
F07-F10 ampliano il prodotto. U29 qualifica gli incrementi integrati; P01 chiude
la release commerciale, senza promuovere automaticamente tutto il backlog.

Ogni incremento deve dichiarare responsabilita e dipendenze del modulo,
invarianti preservate, difetto o accoppiamento rimosso, regressioni e limiti.
Separare cambi strutturali da nuove funzioni; evitare framework generici
senza un secondo uso concreto. Conservare API/versioni e rollback dei dati.
Misurare dipendenze, blocchi sul thread UI, risorse e transizioni coperte:
numero di file o test verdi da soli non dimostrano qualita architetturale.
Log, fixture derivate e manifesti restano in `firmware/`; aggiornare i
soli documenti canonici di modulo e la matrice, senza diari paralleli.

## Refactoring offline prima della radio

### R01 - Contratti, confini e baseline riproducibile

Chiusa offline il 20 ottobre: snapshot/confini, 61/61 host, 12/12 transazioni, tre ARM/QEMU e doppia build/payload. UI ARM identica a consolidamento9.

**Lavoro:** mappa delle dipendenze fra UI, dominio, coordinamento, servizi e
adattatori hardware; contratti di avvio/Stop/cancel/error e inventario delle
risorse. Registrare profili audio, formati persistenti e copertura per unita.
**Chiusura offline:** build baseline riprodotta, test di caratterizzazione
eseguibili, direzione delle dipendenze esplicita e nessuna dipendenza da LVGL
nel dominio. La golden baseline resta requisito, non materiale da riscrivere.

### R02 - Proprieta delle risorse e coordinamento dei servizi

Chiusa offline il 20 ottobre: arbitro comune, lease/generation e rilascio incerto per player, scanner, acquisizioni, rete e storage; lock fra processi conservati.

**Lavoro:** autorita comune per risorse condivise, acquisizioni identificabili,
ordine di rilascio e conflitti espliciti; distinguere tuner/UART, audio,
Camera/Microfono, rete e storage. La cache non acquisisce il tuner.
**Chiusura offline:** nessun doppio proprietario nelle transizioni simulate,
richieste obsolete rifiutate, Stop prioritario e rilascio idempotente; ogni
servizio usa lo stesso contratto senza ricopiare esclusioni nella UI.

### R03 - Applicazione separata dalla UI e stato osservabile

Chiusa offline: intenzioni e snapshot per valore, code limitate, Stop/Cancel prioritari; nessun I/O hardware/storage o join nelle viste. Camera/Browser conservano i frame fino all'ACK; commit e reaping precedono il rilascio. 74/74 host, ARM/QEMU e UI 1024x600 verificati.

### R04 - Lifecycle, errori e arresto ordinato

Chiusa offline: deadline monotone, commit/rilascio distinti e shutdown per dipendenze. Timeout non termina syscall o worker e non libera ownership; risorse incerte bloccano storage/display e marker di successo. 80/80 host, 12/12 transazioni, ARM/QEMU e Chromium host reale verificati.

**Lavoro:** esiti distinti per successo, errore con rilascio, rilascio incerto
e commit incerto; deadline, cancellazione, join/reaping e dipendenze di
shutdown comuni. Valutare isolamento in processi per operazioni non interrompibili.
**Chiusura offline:** fault/timeout in ogni fase, avvii parziali e Stop ripetuti
non lasciano proprietari software; nessun successo dichiarato dopo cleanup
incerto. Documentare le attese kernel non limitabili, senza inventare timeout efficaci.

### R05 - Persistenza e release con contratti comuni

Chiusa offline il 21 ottobre: identita/UUID/spazio, lock, temporanei, sync/RO e compatibilita dati nei manifesti v2. Letture assenti/corrotte/future/estranee distinte; record corrotto preservato, nessun retry RW continuo. 81/81 host, manager 15/15, script 16/16 e doppia build/payload. Il gestore release resta host; nessuna durabilita eMMC dedotta.

### R06 - Test delle transizioni e osservabilita

Chiusa offline: PTY UART e worker reali, NAK/cancel/risposte tardive, transizioni player/arbitro, Chromium locale, fault dei writer, budget CPU/RSS/latenze e scritture con strace. Dopo recupero: nessun figlio, thread, descrittore o lease residuo nei casi coperti. ASan/UBSan PASS; TSan WSL non fornisce evidenza per errore di mapping prima dei test. Diagnostica locale distinta dalla telemetria S01/S03.

### R07 - Revisione architetturale e gate di uscita offline

Chiusa offline il 23 ottobre: revisione include e percorsi dinamici, UI disaccoppiata, runner in platform, packaging e recupero riproducibili. Gate storico r07-gate-20261023-03 PASS; successore del 4 novembre: 89/89 host e 61 risultati R06, ARM/QEMU, sanitizer, fault e doppia produzione. Nessun passo mancante/fallito puo essere contato PASS.

**Lavoro:** revisione completa dei confini R01-R06, dipendenze residue,
contratti e documentazione corrente; packaging riproducibile e recupero.
**Chiusura offline:** UI disaccoppiata, ownership unica, esiti coerenti,
regressioni delle baseline e transazioni superate, matrice delle feature con
limiti espliciti e candidato distinto. Nessun difetto critico di ownership,
corruzione dati o falsa conferma di cleanup noto e lasciato senza trattamento.
Solo dopo questo gate si prepara il piano live minimo, non un ritorno automatico alla radio.

## Completamento del sistema Linux

Questa fase segue R07 e comprende preparazione offline e prove target concordate.
Non spostare indiscriminatamente logica applicativa nel kernel: per ogni limite
registrare livello responsabile, comportamento atteso, prova minima e regressioni.
L'obiettivo e il controllo hardware completo ottenibile a cablaggio invariato;
una capacita non dimostrata resta aperta, anche se attesa dal progetto.

**Preparazione comune L01-L03:** prima delle nuove prove di sistema,
registrare baseline e hash installati, backup dei dati, boot salvato e
procedura di recupero compatibile con le modifiche previste. Distinguere
rollback app-only, rollback completo di sistema e rescue indipendente da
p10. Scroll7 non e automaticamente compatibile con ogni stato futuro:
verificare layout, dati e componenti prima di selezionarla come ritorno.
La verifica completa del recupero e un requisito di chiusura L04.

Le lacune live successive a R07 sono assegnate sotto a L02, L04, F01 e F02:
non devono essere tutte chiuse prima di iniziare L01-L03 e non riaprono
R01-R07 offline. La prova app-only DAB autorizzata sopra e conclusa; nuove
prove hardware seguono i gate della fase pertinente. Lo zero servizi non
chiude RF/audio.

### L01 - Alimentazione, standby, display e batteria

**Lavoro:** completare driver/DTB e servizi per poweroff elettrico, standby/wake,
backlight realmente spento e livelli utili; INA226/LTC2944 con scaling,
calibrazione e validita. Distinguere policy applicativa da meccanismi Linux.
**Chiusura:** misure di tensione/corrente e consumi nei diversi stati, cicli
ripetuti di wake e spegnimento, cleanup audio/storage e comportamento a batteria
bassa. Halt e PWM zero non bastano. Eventuali limiti del cablaggio vanno
esplicitati e risolti nel perimetro di prodotto prima del freeze. F05 usa queste
misure per la presentazione e le policy, senza inventare percentuali.

### L02 - RTC, Camera e percorsi audio

**Lavoro:** retention RTC a radio realmente spenta e recupero ora invalida;
Runtime PM/CSI e preview Camera ripetibile; routing, bias microfoni, mute,
uscite e PCM T4B per valutare FM/DAB verso Bluetooth.
Per il residuo CD->Bluetooth, verificare qui i prerequisiti di sistema:
stack Bluetooth/audio, routing PCM, esclusivita e rilascio delle risorse
nei cambi uscita e in Stop. Conservare evidenze separate da quelle storiche
Web->Bluetooth; la qualifica applicativa di comandi, transizioni e reconnect
si completa in F02 sul sistema fissato.
**Chiusura:** cicli cold boot/acquisizione/Stop, foto e WAV verificabili,
transizioni FM/DAB/Microfono senza correzioni manuali, regressione golden audio;
RTC verificato dopo perdita alimentazione. Risoluzione Camera superiore e
percorsi audio aggiuntivi richiedono prove proprie; vedere F02/F03/F09.

### L03 - LTE e connettivita affidabile

**Lavoro:** completare il percorso LE910-EU V2 da alimentazione/USB/AT a SIM,
registrazione e PPP/IP/DNS; gestione uplink, disconnessione e cancel con F04.
**Chiusura:** dati effettivamente instradati su LTE, perdita e ripresa rete,
cleanup modem, nessun segreto nei log e regressione Wi-Fi/audio. Le sole UI,
risposte AT o inclusione degli helper non qualificano il 4G.

### L04 - Contratto e congelamento del sistema

**Lavoro:** inventario riproducibile di kernel/config/patch, DTB, firmware,
runtime/librerie e servizi; separare manifesti sistema e app, ABI e profili
hardware supportati. Verificare prima del freeze i prerequisiti di tutte le
feature pianificate: Bluetooth Sink, Camera oltre VGA, DVD e Browser compresi.
Definire quali dipendenze userspace possono appartenere al bundle app senza
cambiare l'OS. Nessun cambio di distribuzione implicito.

**Requisiti residui da risolvere prima del freeze:**

- Web: inventariare librerie, codec e supporto dei protocolli necessari ai
  formati previsti da F02. Per ciascuna dipendenza fissare versione/ABI e
  appartenenza al sistema o possibilita di distribuzione nel bundle app.
  La disponibilita della dipendenza non vale come prova di riproduzione:
  la copertura live per formato resta F02.
- microSD zero-frame: identificare il file storico (`item=3`, formato e hash
  quando recuperabile), riprodurre il caso e attribuirlo a storage/driver,
  runtime/decoder o app. I problemi di sistema vanno trattati prima del
  freeze; quelli applicativi passano a F02 con fixture ed evidenze. Se il
  file non e recuperabile o la causa resta indeterminata, registrare il
  limite e decidere esplicitamente il perimetro compatibile con il freeze,
  senza dichiarare il difetto risolto.
- Recupero: verificare il rollback completo verso la baseline selezionata
  e compatibile (scroll7 se confermata tale), preservando dati e rescue
  indipendente da p10. Il rollback app-only gia provato non sostituisce
  questa verifica. Conservare manifesti, procedura e risultati di ritorno
  a boot/app funzionanti, dati leggibili e storage nello stato previsto.

**Chiusura:** L01-L03 qualificati, limiti residui espliciti e compatibili con il
perimetro concordato, recupero verificato, app ricostruibile contro il runtime
fissato e aggiornabile separatamente. Un requisito irrealizzabile non si chiude
come superato: richiede una decisione sul prodotto. Gli aggiornamenti ordinari
non aggiornano kernel/DTB/OS; futuri difetti di sistema richiedono una decisione
di manutenzione dedicata, non un payload app che li modifichi di nascosto.

### L05 - Bluetooth ricevente opzionale

Da affrontare a fine fase Linux se sostenibile, senza ritardare i problemi
fondamentali L01-L03. Obiettivo A2DP Sink: telefono o altro trasmettitore invia
musica alla radio, riprodotta dagli speaker.
**Lavoro:** verificare supporto stack/runtime, discovery/pairing, routing PCM,
volume, esclusione con altre sorgenti e ruoli Source/Sink.
**Chiusura:** ascolto target, Stop, perdita/reconnect, coesistenza Wi-Fi e
cleanup ripetibili. Nessuna ricezione automatica o supporto dedotto dalle prove
A2DP Source. Se rinviato, registrare prerequisiti nel freeze L04 e stato aperto.

## Funzioni dell'app e completamento del prodotto

### F01 - Cataloghi FM/DAB, ricezione e avvio prevedibile

FM scroll7 e udibile; RDS ha una baseline same-tune distinta dai nomi UI.
DAB Radio1 e stato ascoltato sulla vecchia radio, mentre sulla nuova Play
ha ricevuto NAK fe dopo startup riuscito; il TSV ereditato non identifica i servizi.

**Lavoro/offline:** catalogo separato dalla ricezione, cache FM e ultimo completo,
rescan esplicito, freschezza ignota e nome PS solo con PI valido sulla stessa
sintonia; frequenza come fallback. DAB: identita/metadati, enumerazione e
invalidazione DB, cache della lista corrente, senza ClearDB o scansioni
distruttive implicite; Play legacy resta bloccato. In entrambi i casi lista
aggiornata nell'app in funzione tramite snapshot/generation e riletta dopo
riavvio, update app e POR, secondo il
[gate del prossimo bundle](#piano-del-prossimo-bundle-di-regressione-r07).
**Chiusura:** fixture verificano identita, cambi DB, cache vuota/corrotta,
nomi/assenza nomi, cancel, selezione e Play della voce valida; poi live
cold start, refresh, commit/reload, ascolto FM e DAB solo con servizio fresco
verificato, cambi FM-DAB e Stop. Totale DB non prova identita; strength non e
SNR e non giustifica soglie RF inventate.
Il residuo RDS positivo si chiude qui, dopo la fase Linux: acquisire un PS
valido con PI coerente sulla stessa sintonia e verificarne la presentazione
nella UI, la freschezza dopo cambio frequenza e il fallback in assenza di
nome. Il solo NAK o una fixture positiva non qualificano il nome live.
Il fallback alla frequenza consente di procedere con L01-L04 senza questa
prova; il collaudo hardware DAB richiede una riapertura esplicita separata.
[Riferimenti](linux-6.18/application.md#fm-e-rds).

### F02 - Audio coerente, media e uscite

FM analogico, CD S16 stereo 44,1 kHz, Web decodificato e microSD hanno ascolti
validati nei percorsi della matrice; Web/CD verso Beats hanno prove dedicate.
Guadagni e conversioni differenti non vanno uniformati senza misure.

**Lavoro/offline:** contratti PCM/backpressure/underrun, routing/volume/mute e
cleanup; test WAV/MP3, seek/rimozione, CD/eject e perdita BT. Identificare
`item=3` microSD prima di attribuirne il fallimento al decoder; stato Bluetooth
UI e autorita del volume devono riflettere il backend.
Completare qui, dopo L04, i residui applicativi del collaudo R07:

- Web: matrice di prove attribuite a trasporto/protocollo e codec effettivi
  (HTTP/HTTPS, HLS; MP3, AAC-LC, HE-AAC nei profili previsti), con sorgenti
  identificate, esito decoder, ascolto, Stop e perdita/ripresa rete distinti.
  Un singolo stream udibile non qualifica tutti i formati; separare stream
  indisponibile, errore di rete e difetto di decodifica.
- CD->Bluetooth: sul routing verificato in L02, provare selezione uscita,
  passaggio speaker->BT, pausa/ripresa, Stop, perdita link e reconnect,
  distinguendo stato UI, audio udibile e cleanup. Registrare anche le
  transizioni incrociate ancora non provate, senza ereditarle da Web->BT.
- microSD: chiudere il caso zero-frame se attribuito in L04 ad app/decoder,
  usando il file identificato o una fixture riproducibile della stessa causa;
  verificare riproduzione, seek, Stop e rimozione/reinserimento. Un file
  alternativo funzionante non chiude automaticamente il difetto storico.

**Chiusura:** test transizioni e segnali noti; poi misure/ascolti di clipping,
livelli e latenza, CD speaker->BT e reconnect. FM/DAB->BT richiede prima PCM
T4B riconoscibile; jack automatico subordinato a segnale fisico dimostrato,
attualmente non attestato dal cablaggio. Nessuna nuova uscita abilitata per sola simmetria.
[Audio](linux-6.18/audio.md), [media](linux-6.18/storage.md),
[Bluetooth](linux-6.18/bluetooth.md).

### F03 - Camera, galleria e Microfono

Sulla nuova radio foto VGA e WAV stereo 10 s sono stati salvati e riaperti
dopo POR. Una successiva preview ha fallito Runtime PM/CSI: persistenza dei
file e ripetibilita del sensore sono risultati distinti.

**Implementato offline:** scatto dalla diretta VGA con salvataggio in background,
swipe fra le foto e rotazione persistente di foto e miniatura. Zoom ed Elimina
con conferma sono disponibili. L’orientamento è salvato separatamente dai RAW.
La candidata `camera-portal-1` ha superato 103 test host, le prove nel simulatore
e le verifiche Camera su ARM/QEMU. Risultati e obiettivi di latenza sono nel
[dossier Camera](linux-6.18/camera.md#scatto-con-diretta-continua-e-galleria-avanzata).

**Prossimo bundle cumulativo:** integrare UI e componenti Camera abbinati,
eseguire il gate integrato R06/R07 e concentrare sulla stessa release le prove
live F03 e F04. Per F03 misurare latenza e continuità dell’anteprima e verificare
swipe, rotazione, rilettura dopo POR e integrità dell’archivio.

**Chiusura:** contratti servizio/archivio e UI testati; poi preview ripetibile,
scatto e WAV integri, bias dopo FM/DAB senza correzione manuale, associazione
J18/J19 ai lati fisici. Nessuna qualifica automatica autofocus/5 MP.
[Camera](linux-6.18/camera.md), [Microfono](linux-6.18/microphone.md#microfono).

### F04 - Rete Wi-Fi/LTE e ora

WPA2, DHCP/DNS e NTP hanno prove live; profili Wi-Fi estesi e servizio LTE
sono inclusi offline. La retention RTC a radio realmente spenta resta aperta:
ora che avanza mentre la radio e accesa a batteria non la dimostra.

**Lavoro/offline:** lifecycle rete e scelta uplink separati dai player;
SAE/PMF, OWE, EAP/certificati e legacy espliciti, reconnect/persistenza;
SIM/APN/PPP e cancellazione senza segreti nei log, policy ora attendibile.
**Chiusura:** parser/worker/fault testati; poi WPA2 prima dei metodi estesi,
LTE PWRMON/USB/AT prima di SIM/PPP/DNS/Web, regressione audio e cleanup;
retention e recupero dopo perdita alimentazione con prova dedicata.

**Implementato offline:** dopo DHCP il controllo vincolato al Wi-Fi rileva
il captive portal, apre la pagina di accesso nel Browser su richiesta e
verifica Internet al rientro. Il login su un portale sintetico è stato provato
con Chromium e gli endpoint sono stati verificati con Caddy in locale.
Pubblicazione degli endpoint e collaudo con AP reale
restano nella finestra del prossimo bundle cumulativo.
[Accesso alle reti con captive portal](linux-6.18/wifi-network.md#accesso-alle-reti-con-captive-portal).

[Wi-Fi](linux-6.18/wifi-network.md), [LTE](linux-6.18/cellular.md).

### F05 - Batteria, energia e stati di alimentazione

INA226 ha fornito letture di tensione; LTC2944 e documentato ma scaling e
letture utili non sono qualificati. Luminosita/standby hanno prove, mentre
backlight zero non significa pannello spento e halt non significa poweroff.

**Lavoro/offline:** modello telemetria con unita/calibrazione/validita, parametri
da schema e stati UI per dato assente; separare misura, stima di carica e policy.
**Chiusura:** conversioni/limiti testati; successivamente confronto INA226 con
multimetro, sense resistor/LTC2944 e consumi nei diversi stati. Percentuali,
autonomia e arresto per batteria non si deducono da sole tensioni nominali.
[Stato hardware](peripheral-status.md#ora-alimentazione-e-periferiche-residue).

### F06 - Browser/YouTube isolato e sperimentale

Pipe/local e scroll della pagina consenso sono riusciti; chiusure con
ProtocolError e nessun video qualificato impediscono di considerarlo maturo.
Il suo errore deve restare confinato, senza compromettere il sistema radio.

**Lavoro/offline:** adattamento ai contratti R02-R04, limiti processi/memoria,
crash/timeout/Back e cleanup audio/rete; nessun rifacimento Browser nel core.
**Chiusura dell'isolamento:** guasti isolati e ritorno UI sicuro nei test.
**Ricerca nativa.** Sulla pilota `connected-13` l'utente ha confermato
audio e video dopo Play e ha percepito una ricerca più rapida. Restano
buffering, scatti e una schermata nera al tocco nel player. Misurare
Cerca → riproduzione stabile su più tentativi. Verificare pausa,
ripresa, Stop e Indietro durante il collaudo.
[Evidenze del 3 dicembre](linux-6.18/application.md#assistenza-remota-per-il-collaudo-youtube).

La pilota `connected-14` ha superato la prova offline di navigazione
tardiva e il ciclo del player con server locale. Il profilo 854×480 e il
report con codice iframe, andamento del media, PCM e refresh sono pronti
per la prova sulla radio. [Correttivo e gate live](linux-6.18/application.md#correttivo-youtube-connected-14).

**Dal riconoscimento brani.** Mostrare una scheda con titolo, artista
e gli altri metadati disponibili. Il pulsante «Cerca su YouTube»
riusa l'apertura nativa già collegata alla barra di ascolto. Per
cercare il brano riconosciuto, usare titolo e artista come query.
Aprire YouTube al tocco sul pulsante e tornare alla scheda con
Indietro. Verificare questi passaggi sulla radio con un match reale.

**Obiettivo video.** Riprodurre in tempo reale sul display della radio prima
la clip scaricata e poi un video YouTube selezionato dal Browser. File e
stream devono condividere il player e il percorso video dal demux al display.
Conservare il percorso audio validato, Stop, Indietro e ritorno alla radio.

1. Usare come riferimento la clip H.264/Opus da 19,03 s, 320x240 a 15 fps.
   Ripetere con uscita simulata e DRM. Correlare PTS e clock audio con tempi
   monotoni di lettura/demux, invio e restituzione CODA, copie, conversione
   colore, scaling, richiesta e completamento del page flip. Distinguere
   tempo CPU, attese e code. Contare frame decodificati, presentati e scartati.
2. Progettare la patch sul costo misurato. Provare una modifica per volta
   sulla stessa clip, compresi formato e dimensioni di uscita se conversione
   o scaling dominano. Se cresce il ritardo, verificare pacing e gestione dei
   frame tardivi rispetto al clock audio. Valutare GPU Chromium con una prova
   comparativa se il Browser partecipa al percorso video online.
3. Verificare offline la patch con build host e ARM, test di riproduzione,
   EOF, Stop, Indietro ed errore sorgente. Dopo il superamento dei test creare
   un unico bundle candidato con il builder canonico e verificarne il contenuto.
4. Trasferire e collaudare quel bundle sulla radio con recupero verificato.
   Sulla clip misurare separatamente avvio e durata dal primo all'ultimo frame,
   cadenza, scarti e deriva A/V. Richiedere durata coerente con i PTS, cadenza
   prossima a 15 fps, audio continuo e assenza di ritardo crescente.
5. Sullo stesso bundle selezionare dal touchscreen un video pubblico YouTube
   a 144/240p. Registrare codec, decoder, attese di rete e le stesse misure
   del file locale. Verificare Stop, Indietro e un nuovo ascolto radio.
   Chiudere F06 solo dopo la prova in tempo reale da entrambe le sorgenti.
[Gate](linux-6.18/application.md#youtube6-con-barra-laterale-scroll7-offline).

### F07 - Uso quotidiano e cataloghi

Prima priorita delle nuove funzioni: preferiti/preset FM/DAB/Web, coda musicale
modificabile ed editor del catalogo Web. Modelli e persistenza nel backend,
interazioni nel frontend; separare dati personali locali e catalogo distribuito.
**Chiusura:** ordine/duplicati, sorgenti non disponibili, riavvio, migrazione e
rollback dei dati verificati; aggiornamento catalogo non cancella preferiti o
URL locali e mantiene l'ultima copia valida senza rete. Il trasporto remoto
si completa con S01/S02.

L'incremento [Preferiti ed Equalizzatore](linux-6.18/application.md#preferiti-ed-equalizzatore)
implementa le liste FM/DAB/Web e aggiunge i preset delle curve EQ. L’utente
conferma l’installazione di `favorites-eq-1` e il funzionamento dei
preferiti. Restano aperti la rifinitura UI, le prove per sorgente, inclusa
la ricezione di un servizio DAB identificato e udibile, la coda musicale
e l’editor Web.

### F08 - Sveglie, multilingua e temi

Seconda priorita: sveglie affidabili, localizzazione e temi coerenti.
**Chiusura:** policy esplicite su ora invalida, fuso/cambio ora, sorgente assente,
volume, snooze e Stop; nessuna promessa di accensione da spento senza supporto
qualificato L01/L02. Test delle traduzioni, layout 1024x600, focus/contrasto e
persistenza. Lingue e temi iniziali saranno scelti prima dell'implementazione.

### F09 - Estensioni audio, Camera e DVD

Terza priorita, dopo le funzioni quotidiane: FM/DAB verso Bluetooth e Camera
oltre VGA; DVD dati/video dopo aver verificato lettore, decoder e risorse.
Galleria avanzata resta in F03. Bluetooth ricevente segue L05.
**Chiusura:** PCM T4B identificabile prima dell'invio BT; risoluzioni/formati
Camera realmente acquisiti e ripetibili, autofocus solo se dimostrato; DVD con
media controllati, lettura/playback, eject/cancel, audio/video e carico misurati.
Funzioni desiderate, non compatibilita gia attestata. Masterizzazione non e
implicita nella richiesta DVD e resta da definire separatamente.

### F10 - Completamento multimediale e priorita di rilascio

Browser/YouTube F06 viene dopo stabilita e funzioni locali, per dipendenze
esterne e budget di risorse. Tutte le funzioni F07-F09 e Browser/YouTube sono
obiettivi di prodotto; non sono escluse dal backlog come nella vecchia v1.
Non sono pero tutte automaticamente bloccanti per la prima release commerciale:
il perimetro effettivo si fissa con evidenze di fattibilita e qualifica in P01.
Nessuna feature incompleta viene mostrata come funzionante per aumentare il
numero delle funzioni. Le dipendenze OS si verificano prima di L04, anche quando
l'interfaccia applicativa viene realizzata dopo.

### U30 - Design e interazione coerenti

Home e touch scroll7 sono confermati; tema e componenti LVGL dell'app,
verificati nel simulatore 1024x600, sono il riferimento visivo mantenuto. Le pagine Camera/Microfono e i nuovi stati di errore
richiedono la stessa cura, senza introdurre logica hardware nelle viste.

**Lavoro/offline:** componenti coesi, navigazione e feedback uniformi,
confronto schermata per schermata a 1024x600, nessun testo troncato o controllo
inaccessibile. Conservare focus distinto da ascolto e assenza di autoplay.
**Chiusura:** simulatore e confronto visivo, poi RGB565/touch reali e approvazione
visiva dell'utente; non basta compilare. [Criteri](linux-6.18/application.md#u30-polishing-ui-del-prototipo-v1).

### U29 - Qualifica integrata dopo il refactoring

U26/U28a/U27 e gli ascolti precedenti dimostrano che i percorsi sono possibili;
non certificano tutte le combinazioni nella nuova release. La qualifica
integrata deve usare la stessa variante e identificare sempre l'unita.

**Prerequisiti:** R07 chiuso; parti offline delle funzioni incluse e U30 pronte,
profilo sistema identificato e copertura dichiarata. U29 puo qualificare un
incremento intermedio; non sostituisce L04 o P01 e non esclude piu batteria,
energia e servizi remoti dal percorso di prodotto.
**Chiusura live futura:** preflight/recupero, boot, transizioni ripetute,
errori/Stop, persistenza, update/rollback e arresto con hash, mount e cleanup
osservabili. Bug Camera, DAB e microSD restano gate espliciti; una funzione
bloccata non va conteggiata come completata. Nessuna nuova connessione in questa fase.

## Server e app: servizi connessi

### V2.1 - SSH e trasferimento sulla LAN

L'aggiornamento seriale con verifica hash e rollback ha gia funzionato;
SSH serve a ridurre il costo operativo del trasferimento, preservando la
seriale e il rescue come percorsi indipendenti. Feature pianificata, non implementata.

**Lavoro:** server ARM verificabile, autenticazione con chiavi, identita host
persistente, IP visibile e privilegi/revoca definiti; preparazione offline
dopo R05/R07. **Chiusura:** test autenticazione e trasferimento interrotto,
poi misura LAN senza installazione implicita; accesso esterno solo tramite VPN.

### V2.2 - Aggiornamenti di rete verificati e recuperabili

**Collaudo live del 2 dicembre 2026:** dopo il provisioning iniziale,
la radio ha eseguito da Diagnostica l'aggiornamento firmato
`connected-8` → `connected-9` con avvio a freddo, seriale scollegata
e server HTTPS raggiunto via Internet da una rete distinta. Il primo
sync di `connected-9` ha restituito HTTP 200. Dopo il provisioning
del dominio definitivo, la stessa radio ha eseguito anche
`connected-9` → `connected-10` dal pannello su hotspot e senza seriale.
Il rollback manuale provato in questa sessione usa ancora la console.
[Evidenze live](linux-6.18/application.md#avvio-a-freddo-e-aggiornamento-da-reti-separate).

Il launcher corrente offre staging/scambio/rollback; il gestore release host
non e qualificato nel boot ARM. Il trasporto remoto non deve aggirare
identita, spazio, compatibilita dati o recupero.

La pulizia live del 4 dicembre ha recuperato 183,9 MiB da 28 vecchie
app. Nella stessa giornata, dopo il backup verificato sul PC, p10
è stata ampliata a 2,5 GiB e i due slot sono stati pubblicati. Il
rollback ha superato Preferiti, FM e Stop. L'arresto ha richiesto la
console dopo un errore in chiusura app. Lo slot video è arrivato a
`UI_READY` e restano aperti gli esiti dei supporti e la selezione di
avvio.
[Migrazione e stato al banco](linux-6.18/application.md#migrazione-p10-da-25-gib-sulla-radio).

**Lavoro:** aggiornamento della sola app; disponibilita/versione visibile in
Impostazioni e installazione scelta dall'utente. Download HTTPS, manifesto
firmato, compatibilita con OS fisso e dati, controllo spazio, staging separato
dall'attivazione e recupero da interruzione. Nessun aggiornamento OS ordinario.
**Chiusura:** fault injection, installazione interrotta, rifiuto payload errato,
rollback manuale alla versione compatibile precedente e qualifica target.
Conservare recupero indipendente e rollback scroll7/ponte dove applicabile,
non v15 originale sulla geometria nuova. Il rollback automatico per errori
funzionali non e un requisito concordato; evitare comunque installazioni parziali.

### S01 - Contratti remoti e server minimo

Verificare i contratti remoti S01/S03 insieme alla diagnostica locale R06. Python
per server, Cloudflare per DNS/dominio, Hetzner per VPS e DB, GitHub Actions
per CI/CD. Il [pilota server](../../server/README.md) usa Django e PostgreSQL, con indice musicale AcoustID locale. Staging locale verificato per rollout compatibile, revisione/ripristino dei cataloghi e restore PostgreSQL con download concorrenti. Sul corpus host con quattro riferimenti controllati il riconoscimento supera i gate numerici (12/12 puliti, 0 card su 1.005 negativi, p95 166 ms). Il campione FM filtrato resta senza match. Copertura del repertorio italiano e qualifica integrata restano aperte.
Il [deploy Docker su VPS](../../server/README.md#deploy-docker-su-vps) è
attivo su `radio.radionovelli.app`, con CI/CD via SSH verificato.
Confermati provisioning della radio pilota, sync Web con loghi e primo
aggiornamento firmato dal dominio definitivo. Resta da provare il
ripristino della VPS di produzione.
**Lavoro:** API versionate per manifesti app, cataloghi/dati e telemetria;
compatibilita client, limiti richieste, autenticazione del dispositivo dove
necessaria senza account utente, gestione chiavi e separazione staging/produzione.
**Chiusura:** contratti provati con client simulato e app, timeout/errori senza
bloccare la UI; server assente non compromette le funzioni locali. Niente
account, associazione personale, controllo da app esterna o pannello flotta
come requisiti impliciti.

### S02 - Distribuzione e dati durante l'uso

**Lavoro:** pipeline riproducibile, test in staging, promozione di artefatti
identificati e distribuzione graduale dopo i test. Cataloghi/dati aggiornati
durante normale uso connesso senza richiedere un update app; cache, versioni,
validazione e sostituzione atomica separati da preferenze e contenuti locali.
**Chiusura:** server indisponibile, download troncato, schema incompatibile e
ritorno alla copia valida; nessuna perdita di personalizzazioni. Pubblicazione
sospendibile su errori segnalati, rollback app manuale e dati retrocompatibili.

### S03 - Salute, crash, prestazioni e poche statistiche

**Lavoro:** diagnostica obbligatoria di prodotto, eventi crash/errori e misure
prestazionali; poche statistiche aggregate sulle funzioni usate. Definire schema,
identita tecnica minima, impostazioni di invio, retention e budget prima di
abilitare la raccolta. Nessuna profilazione personale richiesta.
**Chiusura:** code e retry limitati, invio differito e perdita rete senza impatto
sulla radio, log privi di segreti e contenuti privati, test di rotazione e limiti
storage/banda. Non raccogliere foto, registrazioni o cronologie dettagliate di
ascolto/navigazione. La telemetria non rende il server necessario all'uso locale.

## Qualifica di produzione

### P01 - Release del prodotto

**Prerequisiti:** R07 e L04 chiusi, U29/U30 superati per il perimetro dichiarato,
V2.2 e S01-S03 qualificati. L05 ed estensioni multimediali possono restare aperte
solo con una decisione esplicita sul perimetro di rilascio, non con una falsa
promozione. I risultati delle vecchie unita non certificano la nuova release.
**Chiusura:** stessa release identificata nelle prove di avvio, uso prolungato,
transizioni, perdita rete, spazio esaurito, interruzione alimentazione e update,
rollback manuale, recupero e arresto. Budget di latenza, memoria, CPU, scritture,
consumi e stabilita ricavati da misure target, poi usati come soglie di regressione.
Nessuna scadenza arbitraria o numero di test sostituisce queste evidenze.

## Perimetro e limiti

Golden baseline: CONFIG_COMPAT_32BIT_TIME, UART5 PIO 115200 8N1, TinyALSA
SYNC_PTR, Reset/Ready/versione con attese reali, FM Search Forward, T4B 2,
speaker raw 16/16 per nuovi ascolti, INB1/INB2 e power/fault/unmute con cleanup
inverso. Cambiare architettura non autorizza a reinterpretarla.

Preferiti/preset, sveglie, coda, editor/catalogo aggiornabile, multilingua,
temi, galleria avanzata, Bluetooth ricevente, FM/DAB verso Bluetooth, Camera
oltre VGA, DVD e Browser/YouTube sono obiettivi ordinati nelle milestone sopra.
Capacita non dimostrate restano condizionate alla fattibilita. Ethernet fisica
assente e jack sense non dimostrato non diventano feature tramite refactoring.
Hardware invariato; eventuali impossibilita richiedono una decisione esplicita.

Stato operativo, hash e procedure restano in [sistema/UI](linux-6.18/application.md);
questa roadmap conserva priorita e criteri, non duplica la cronologia dei bundle.
