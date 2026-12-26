# FM e RDS

Ascolto e riconoscimento su C3. Ripetere RDS, scansione, Cancel e ripresa dopo video.

## Fonte FM AGCOM lato server

La pipeline Django conserva gli export e prepara revisioni AGCOM indipendenti. Il replay Playwright usa dati sintetici. Il portale ha risposto HTTP 403 da Ubuntu e dalla VPS Radio4G il 3 dicembre 2026. L’export pubblico originale Lazio / RM è stato importato offline: 323 impianti, 159 frequenze, portanti da 87,6 a 107,9 MHz. Un singolo impianto può precompilare una scheda FM; i suoi dati tecnici vengono inclusi nello snapshot schema 1 dopo il salvataggio editoriale. PI, PS e ricezione effettiva restano evidenze distinte. Resta aperto il confronto fra export regionale e provinciali originali. [Collaudo del Catasto FM](../../../server/README.md#catasto-fm-agcom)

## Riscontro utente con connected-11, 3 dicembre 2026

L'utente conferma che Virgin rimane nel catalogo. Dopo un aggiornamento
silenzioso da Impostazioni in un altro luogo, l'elenco aveva leggermente
meno stazioni. Durante l'ascolto, quattro stazioni hanno mostrato il nome
dopo pochi secondi, tra cui GLOBO e VINTAGE. Circa quindici altre frequenze
sono rimaste senza nome dopo circa 30 secondi di ascolto ciascuna. Le card
non mostravano loghi, coerentemente con lo snapshot editoriale FM vuoto
documentato sulla VPS. Il riscontro visivo non include frequenze e log RDS
per tutte le voci né una rilettura seriale del file. Per distinguere
ricezione e validazione del nome, confrontare nello stesso luogo una
frequenza con PS e alcune senza, acquisendo PI, esito di GetProgramName,
stabilità del PS e corrispondenza con il titolo a display.

## Collaudo sulla nuova radio, 30 novembre 2026

Con antenna estesa, 98,7 MHz a Roma e stata riconosciuta dall'utente come
Virgin Radio, con audio buono. Nei primi ascolti il pannello mostrava solo
la frequenza e il log ripeteva `FM_RDS_UNAVAILABLE`. In un ascolto piu lungo
sono arrivati campioni `FM_RDS_VALID` successivi; `FM_CATALOG_NAME khz=98700
pi=5241 generation=4` ha aggiornato la card a `VIRGIN`. Il catalogo
persistente e passato da SHA-256 `30e73ca7...` a `58759f45...` e contiene
`VIRGIN`. Il nome va ancora riletto dopo un nuovo avvio dell'app. Selezionare
97,9 MHz dalla lista ha dato `FM_STEP_FAILED phase=startup step=2`; il
successivo ascolto di 98,7 MHz e riuscito, con Stop sicuro. Cattura COM8:
`firmware/evidence/serial/media-audio-20261130-raw.log`.

## Diagnosi offline del catalogo FM, 30 novembre 2026

Nella baseline RAM a 87,6 MHz sono documentati PI `0x5201` e PS `R1`
([prova audio](audio.md#percorso-qualificato)). In ottobre, su 87,6 e
101,9 MHz la lettura del PS è stata rifiutata dal T4B. Le due prove
appartengono a sessioni diverse. Nel binario archiviato di connected-7,
SHA-256 `99d082e8…`, il parametro di `GetProgramName` è già
`ff ff ff ff 01`. Manca una cattura equivalente dell'ultimo ascolto.

I test host verificano che due campioni distinti e coerenti aggiornino la
voce della frequenza corretta e che la cache conservi il nome alla rilettura.
Il simulatore SDL legge il testo effettivo delle schede LVGL: sulla sintonia
corrente appare il PS live, con PS assente o riferito a un'altra frequenza
appare il nome salvato. La voce senza nome mostra la frequenza.
Una nuova scansione completa ricostruisce il catalogo dai campioni
appena raccolti: se ritrova una frequenza senza confermarne il PS, la nuova
voce ha il solo valore di frequenza. Questo è distinto dal riascolto di una
voce già nominata senza eseguire una nuova scansione.

Nel sorgente corretto il thread audio pubblica una copia sincronizzata di
RDS e ricezione per catalogo e UI. Prima questi leggevano direttamente le
strutture modificabili dal worker. Durante la scansione `FM_SCAN_RDS` ora
distingue il rifiuto della richiesta, un PS variabile e un campione scartato
per sintonia, PI o decodifica. Per la verifica live confrontare sulla stessa
frequenza `FM_SCAN_NAME` o `FM_RDS_VALID`, il titolo a display e la voce
riletta dopo il commit. In ascolto `FM_CATALOG_NAME` indica il nome accettato
prima del completamento della scrittura.

La schermata di ascolto FM recupera il titolo dal catalogo per frequenza
anche durante l'attesa del PS. Un PS valido sulla sintonia corrente ha priorità.
Il test host verifica PI, frequenza e decodifica del nome. La verifica su
radio richiede una stazione con PS leggibile e il riascolto dalla cache.

Per la data via FM resta da identificare sul T4B Z23 una lettura del gruppo
CT 4A o un'indicazione che l'orologio del modulo si sia sincronizzato con
l'emittente corrente. Una data plausibile letta dal solo RTC non dimostra
la ricezione di CT.

## Lettura del nome FM nel client connesso

Il ramo FM di `GetProgramName` nella DLL Keystone fornita richiede
`ff ff ff ff 01` per il comando `0x2d`. Il demo richiama il selettore
nome 1. Ascolto, scansione e sonda ora usano gli stessi cinque byte.
La fixture controlla la richiesta e simula PS stabile, instabile e NAK.
Il gate offline R07 `connected-rds-20261126-01` è passato con 101/101
test host. Per distinguere il difetto di richiesta dalla disponibilità
del segnale, sul target occorre osservare PI e due letture PS coerenti a
frequenza confermata. In seguito confrontare la card con una miniatura
pubblicata in staging, anche in presenza di un alias condiviso.

## Prototype 1 R07 live, 29 ottobre 2026

App `d7e47784...`: cache iniziale generazione 2/64, scansione completa con
50 frequenze e commit generazione 3, Cancel dopo 8 candidate senza commit
parziale, reload 3/50 dopo stop/start e POR. Utente conferma audio udibile,
selezione e Stop durante startup/ascolto. `FM_SCAN_CLEANUP safe=1` in entrambe
le scan; stop app RC0 con cleanup e GPIO sicuri. RDS PS ha dato NAK sulle
frequenze provate, nessun nome attribuito; 0x15 resta sospesa. Prossimo
discriminante RDS: osservazioni PI/PS coerenti sulla stessa sintonia o
cattura protocollo per il NAK. Cattura `r07-prototype1-live-20261029`.

Collaudo storico R07. Le prove sotto appartengono alle unita e agli artefatti
indicati, non qualificano automaticamente il refactoring. Prima di una riprova
seguire il [contratto comune](README.md#contratto-comune), identificare target,
artefatto e recupero; nessuna operazione live e autorizzata da questo documento.

## Hardware e percorso live

Riesame offline Prototype 1 del 28 ottobre: la Diagnostica permette Cancel
touch; Stop annulla refresh accodati e non riavvia scansioni interrotte.
Il mancato avvio del thread scanner lascia il tuner rilasciato, senza GPIO
acquisiti. Un intervallo RDS invalido azzera la conferma candidata PI/PS:
non si uniscono campioni separati da Stop/cambio sintonia. Test runtime,
runner, UI e fault PTY; [gate e limiti](application.md#candidato-app-only-prototype-1-del-28-ottobre-solo-offline).
La nuova revisione non aggiunge nomi RDS live; preserva la sospensione 0x15.

Antenna -> CON2 FM/Band III -> Keystone T4B Z23 su J59/J60 -> LOUT/ROUT
-> MAX98089 INB1/INB2 -> TPA3116D2 -> speaker. UART5 tramite R694/R695;
opzione I2C non montata. MCU osservata 0.0.8.10. Non cambiare alimentazione
antenna o interpretare strength come SNR. [Audio ram6b](audio.md) conserva
hash, configurazione, livelli e cleanup della baseline condivisa.
Sulla nuova radio scroll7 ascolti 90,7/101,8/101,9 MHz, volume e Stop sono
confermati; la lista vuota dopo POR riguarda il catalogo, non annulla la RF.
Cache e fix cancel sono offline: [integrazione e RDS](application.md#fm-e-rds).

Il 24 ottobre 2026 R07 ha riprodotto il problema FM osservato in scroll7:
cache assente, scansione automatica all'avvio, `FM_SCAN_STOP_UNCONFIRMED` e
nessun audio nella selezione durante la scansione. Il cleanup della UI e
rimasto incerto, pur con GPIO audio/tuner sicuri; non e una conferma di rilascio.
Una nuova app ARM, SHA-256
`0d02ce40877ea819cf9856739308e11f5d1cc101d8e0c5fb563ac24997b47f92`,
disabilita soltanto la scansione automatica quando manca la cache: la sintonia
da slider e la scansione esplicita da Info restano disponibili. Suite host 84/84
e test mirato passati. App aggiornata live in R07: utente conferma FM udibile,
Stop riuscito e UI reattiva; il log registra ricerca forward da 87,5 a
87,6 MHz, Playing, poi shutdown senza errore. Il rilascio dello slider usa
una ricerca locale entro 500 kHz, quindi la frequenza ascoltata puo differire
da quella selezionata. L'utente ha confermato il secondo Stop dopo una nuova
sintonia a 100,3 MHz, ancora con UI reattiva. Il successivo stop dell'app ha
impiegato circa sei minuti ed e terminato RC1 con cleanup audio incerto:
il primo fix marcava `scan.released=false` per uno scanner mai avviato. Una
seconda correzione con test mirato e build ARM e stata trasferita solo in
`/tmp`, senza installazione. Restano da provare live la chiusura confermata,
scan esplicita/cancel, cache/commit e reload dopo POR.
[Dettagli transazionali](application.md#r07-live-e-fix-fm-del-24-ottobre-2026).

La candidata correttiva del 27 ottobre, allora solo offline, inizializza il
rilascio del tuner quando lo scanner non parte. Una scansione fallita non rende
incerto lo shutdown se il worker e terminato e il rilascio hardware e confermato.
La scansione esplicita prova ad associare PS e PI RDS alla frequenza osservata;
la lista usa il nome solo con verifica same-tune, altrimenti mostra la frequenza.
Il PS valido raccolto durante l'ascolto aggiorna la voce e avvia un commit di
nuova generazione. Restano da misurare sulla radio tempi RDS, commit e ascolto
da lista dopo cold start e aggiornamento in corsa.
Nel riesame successivo, anche la lease runtime e l'adattatore audio ignorano
l'esito funzionale della scansione quando il tuner e stato realmente rilasciato:
una lista fallita non deve impedire un ascolto FM. La cache `.previous` valida
puo essere mostrata in sola lettura con errore esplicito se la corrente e
corrotta. Queste modifiche richiedono un nuovo gate e un nuovo ELF.
L'audit successivo richiede due cicli RDS distinti con PS/PI/frequenza uguali
prima di salvare un nome appreso durante l'ascolto; poll ripetuti dello stesso
snapshot non contano. Una NAK RDS durante scan esplicita conserva il fallback
alla frequenza e lascia completare la scan. Il PS puo comunque essere usato
dinamicamente dall'emittente: la stabilita del nome va misurata live.

**Live 28 ottobre 2026.** Il bundle R07 ha completato una scansione esplicita
di 62 frequenze, salvato la cache FM generazione 1 e ricaricato la lista al
riavvio app senza scansione automatica o autoplay. La selezione 101,9 MHz
ha prodotto audio, UI reattiva e Stop sicuro; un rescan interrotto dallo
shutdown app non ha sostituito la lista. La scansione non ha trovato PS validi.
Con il probe `f5ba82dd...`, la query opzionale di ricezione 0x15 andava in
timeout e lasciava la UART T4B in `failed=1` prima dei tentativi RDS. Il
bundle successivo `683b1484...` ha dato precedenza a PI/PS: su 101,9 e
87,6 MHz il T4B ha risposto ripetutamente NAK alla lettura PS (stage 3),
pur con audio e Stop riusciti. Non e dimostrato un nome corrente per alcuna
voce; il fallback alla frequenza e l'esito corretto. Dopo circa 30 s la
query opzionale 0x15 ha ancora prodotto timeout: un ulteriore candidato
offline la sospende su FM per consentire i retry RDS senza UART avvelenata.
Il primo gate di tale candidato e rimasto `OPEN` soltanto per documenti
modificati durante lo snapshot (`source-stable`); la ripetizione
`r07-rds-retry-safe-20261028-02` e **PASS**. Due ELF ARM identici hanno SHA-256
`f3bad9e78e5a90c6aff6e81300a14f9985142f48da2446b5931edfbf0b119c84`.
Aggiornamento app-only live RC0, precedente `683b1484...` conservato,
p10 RO, `tainted=0`, nuova Home senza autoplay e cache valida riletta
come generazione 2/64 frequenze. La prova FM prolungata dell'ultimo ELF
e riuscita su 101,9 MHz: utente conferma audio, UI reattiva e Stop. Il log
mostra nove tentativi PS NAK con UART sempre `failed=0`, nessun
`FM_RECEPTION_UNAVAILABLE` e nessun nome validato. Stop app RC0 in circa
2 s, cleanup audio confermato e shutdown UI 1230 ms; al nuovo start cache
generazione 2/64 riletta senza autoplay, p10 RO. La baseline storica RDS
a 87,6 MHz non prova che il PS sia disponibile oggi. Per ottenere nomi
serve una risposta PI/PS valida da una stazione corrente o una diagnosi
del comando/protocollo T4B; non associare etichette del vecchio catalogo
alle frequenze.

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
