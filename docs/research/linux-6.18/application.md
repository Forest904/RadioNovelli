# Sistema e applicazione · Dossier tecnico

<a id="orientamento-e-identita-corrente"></a>

Per lo stato corrente consultare il [registro release](../../updates/releases.md),
la [mappa del disco](../../system/storage.md) e il [recupero](#sistema-persistente-e-recupero).
Le sezioni datate riportano condizioni e risultati al momento della prova.

## video-core-1 · candidata offline

Base `6d5345a`. [Sessioni video](../../../app/ARCHITECTURE.md#sessioni-video)
per microSD, DVD, link diretti, YouTube e superficie Camera. R07 PASS,
R06 inclusa, 117/117 test host e due build ARM identiche. Report in
`$RADIONOVELLI_BUILD_ROOT/video-core-1/gate/report.json`. La cartella
adiacente `bench/` contiene la coppia per il banco RAM con manifest e
checksum. Nessuna installazione o modifica della radio durante il gate.

| File | SHA-256 |
|---|---|
| radio4g-ui | `c3f604e62122a0adf7416f504a2f232d9f860082756f14e97b5243e1f021ff79` |
| radio4g-youtube.squashfs | `9e341838a94033da1960543c65a451d6572ac7fd9e32353c33471d2817334fe1` |

Riutilizzata l'immagine Wayland originale di 261873664 byte. Chromium ARM
155.0.8059.84 identificato con QEMU. I tre helper ricompilati coincidono
escludendo le sezioni build-id e comment. [Selezione e compatibilità
JPEG](../../../app/README.md#video-e-banco-wayland). Provati separatamente
mpv ARM in QEMU con clip e DVD sintetici, JPEG e simulatore host con
Chromium e Weston headless in modalità kiosk. Verificati Play, Back,
rilascio e Stop senza screencast sul percorso diretto. La prova host
non esercita la shell ARM sul pannello. Resta prioritario escludere
il blocco del display con uscita 125, ripetere Play dopo Back, controllare
touch e ripresa FM. Fluidità, carico, memoria e stabilità fisica da misurare.

### Offerta OTA pilota del 23 dicembre 2026

Pubblicata la sola app `video-core-1` da `consolidation-3` sul canale
ufficiale. Firma verificata, manifesto e ELF di 9043436 byte riletti
via HTTPS e confrontati con la copia locale. Al primo timeout sul binario
è seguito un download completo con HTTP 200. SHA-256 ELF nella tabella
sopra. Manifesto firmato distribuito con SHA-256
`0bfe1ad19968896d6696f9bc273c469cfd0302241a1cb65beba8aebe4201798b`.
Selettore verificato sulle 100 coorti, offerta solo alla 91.
Il runtime Wayland resta al banco. Ultima app osservata sulla radio
`consolidation-3`, slot di boot `p4-c83dc08d2a0bc106` all'ultima verifica.
Installazione confermata in seguito su dev-03. Collaudo video ancora aperto.

### Estensione OTA a tutte le coorti del 23 dicembre 2026

Dopo il pilota, le dieci offerte Radio4G già in distribuzione sono al
100% senza coorte riservata. Verificati firma, dimensione e hash di ogni
bundle e selettore per tutte le 100 coorti e per richieste senza coorte.
Ogni sync presenta un solo passo compatibile. Da `connected-9` si arriva
attraverso le versioni 10–14 a `favorites-eq-1`. Manca un passaggio firmato
verso `openssl-pthread-1`. Da quest'ultima si passa per `openssl-pthread-2`,
`consolidation-2` e `consolidation-3` fino a `video-core-1`.
`connected-15` resta sospesa. Per dev-02 versione e coorte non osservate.
L'apertura delle offerte non dimostra l'installazione.

### OTA dev-02 da connected-15 del 23 dicembre 2026

Il server conferma `video-core-1` in esecuzione su dev-03 e l'utente
conferma l'aggiornamento. Ultimo slot di boot documentato
`p4-c83dc08d2a0bc106`. Nessuna rilettura seriale dopo l'OTA.

Per dev-02 l'utente riferisce `connected-15`. Ultimo slot documentato
`p4-aa3e6c84d2ac3793` (commit 41191c2), CID
`150100384753443452137d1358903400`, p10 2,5 GiB. La vecchia offerta
verso `connected-15` resta sospesa. Attivato il passaggio diretto da
`connected-15` a `video-core-1-dev02` per tutte le coorti. Il server
seleziona per modello e versione, senza leggere il CID. L'ELF è specifico
dell'unità. Per gli aggiornamenti futuri mantenere le due identità distinte.

Sorgenti f64d9c5, due build ARM identiche con i soli parametri RADIO
di versione e CID diversi da dev-03. SHA-256 ELF
`11e05f002b23787dcb01942911a2fcbbc734d3b8b3fcbdab908699ebf7b94400`.
Manifesto firmato distribuito con SHA-256
`84a872193cb2b6b9057dcc5d3330205bc7318ed33b138951ebc820b3cab62ffc`.
QEMU conferma identità e API Camera, Microfono e Browser corrispondenti
all'ELF originale. Verificati sync, rilettura HTTPS, firma e hash con
il verificatore di 41191c2. Non ripetuto R07 completo per questa variante.
Installazione confermata in seguito dall’utente. Vedere il [registro](../../updates/releases.md) per i limiti della conferma.

## equalizer-1 · candidata offline

Base `aa22fc9`. Nove [preset di fabbrica](../../../app/README.md#equalizzatore)
e richiamo dei preset personali v1. Il formato, la selezione degli speaker e
il volume restano compatibili. Il nuovo DSP opera sui percorsi PCM e lascia
il Browser in bypass. [Prove ed esclusioni](audio.md#equalizzatore-del-pilota).
R07 PASS, inclusi R06 (61 risultati), 115/115 test host e due build ARM
identiche. SHA-256 di `radio4g-ui` in entrambe le build
`14a22c3ba9bf1115c2edcedc71400d15a362a453f44180af586bcd2f4ee40c29`.
Report e manifest locali in `$RADIONOVELLI_BUILD_ROOT/eq1/final/`.
Il pacchetto della sola app è una prova con i parametri storici EQ2.
Verificati archivio e checksum interni. Nessuna pubblicazione o installazione.

## stabilization-1 · candidata offline

Il riferimento prima della riorganizzazione è `bf2bf31` con 109 test host.
Il sorgente canonico è [app](../../../app/ARCHITECTURE.md). R07 registra
anche gli ingressi storici e controlla i sorgenti compilati per host e ARM.
La prova bidirezionale con `c60f4fa` e `bf2bf31` ha verificato volume,
curve e preset sui 13 guadagni v1. Le prove isolate dei servizi comprendono
59 test Django, browser, YouTube e OTA HTTPS su loopback.

S10 ha superato R07 e R06, con 110/110 test host e prove ARM/QEMU.
Evidenze locali in `$RADIONOVELLI_BUILD_ROOT/stab.k2LlSq/refactor/s10/report.json`
e `r06/report.json` nella stessa directory. SHA-256 di `radio4g-ui`
`801570054373a2647a8eb098496e3d5b60ccb1f910f59bac88d412d2abde5ce5`.
Verificati archivio e manifest della sola app con i parametri storici EQ2
come dati di test. Nessuna pubblicazione o installazione.

La radio resta alla versione documentata sotto. Il gestore conserva
`selection.v1` con checksum e riferimenti prima e dopo l'operazione.
Con i lock acquisiti, update e rollback sincronizzano il registro,
poi `previous`, infine `current`. Quest'ultimo decide il commit.
All'avvio o prima della prossima operazione il gestore ripristina
`previous` secondo il valore osservato di `current`. Registro incoerente,
hash errato o errore di sincronizzazione bloccano l'operazione.
Il registro resta disponibile anche dopo il ritorno in sola lettura.

La correzione richiede gestore e `radio4g-recover sync-app` abbinati
nell'initramfs. Il solo payload applicativo lascia il gestore installato
invariato. Restano da qualificare interruzione di alimentazione e durata eMMC.

Per ogni modifica ai dati persistenti verificare lettura e riscrittura
in entrambe le direzioni con la release di rollback. Se un formato non
è rappresentabile, bloccare la promozione fino a una migrazione reversibile
o al mantenimento separato dei dati. Vedi [curve e preset](audio.md).

Per la versione installata e quella di recupero consultare [identità dell'unità](#orientamento-e-identita-corrente).
Le modifiche CD ed EQ descritte sotto sono successive all'ultima OTA documentata.

## Collaudo audio di consolidation-3

Sul pannello sono stati confermati lettura e comandi del CD audio,
equalizzazione con effetto percepito come lieve e riconoscimento FM.
La ricerca YouTube ha composto «titolo artista» e riprodotto il video
atteso. DAB come sorgente di riconoscimento e DVD restano da verificare.

Per il CD la seriale ha registrato HTTP 503. Nei log del servizio
AudD ha restituito un esito senza corrispondenza e l'indice locale
era assente. La correzione risponde 204 in questa combinazione e
acquisisce il PCM CD prima dell'attenuazione e dell'EQ di uscita.
La prova intermedia a ±8 dB è stata ritirata. Resta da verificare il
riconoscimento CD con un brano noto sulla radio.

Per lo stato delle periferiche consultare la [matrice](../../qualification.md);
per priorità e gate la [roadmap](../../roadmap.md). I percorsi nella
build root indicano evidenze locali. Identificare sempre unità, slot e hash
prima di usare un artefatto. Per i dettagli storici delle prove qui
riassunte, consultare anche la revisione Git `c60f4fa` di questo documento.

## Pagina Radio e correzioni successive a consolidation-2

La pagina **RadioNovelli** usa un unico carosello orizzontale per la
sorgente selezionata tra FM, DAB e Web. Il selettore conserva posizione
e focus per sorgente e lascia l'ascolto in corso. Il componente LVGL
riceve il modello della card e restituisce le azioni di ascolto e
preferito, mentre la vista coordina cataloghi e runtime. FM mostra la
scansione locale, inclusa la cache valida, DAB conserva la verifica del
servizio prima di Play e Web usa il catalogo ufficiale disponibile
sull'unità. Le stelle riordinano il carosello e riutilizzano `favorites.v1`.
I servizi assenti conservano il preferito e la stella riappare al
ritorno. Sintonia manuale FM, scansioni e Stop restano disponibili.
L'header usa l'ora locale con il fuso impostato.

- **Riconoscimento.** L'app costruisce la ricerca YouTube da titolo e artista.
  FM e DAB alimentano la clip con campioni INB1/INB2. Con il ramo analogico
  si apre solo la cattura su richiesta. Con PCM attivo si prelevano i
  campioni prima dei filtri. La cattura in ascolto resta da verificare live.
- **Equalizzatore.** Il margine del filtro PCM segue la sovrapposizione
  delle bande. Il tuner applica la curva dell'uscita selezionata e può
  passare al percorso PCM quando si modifica una curva piatta durante
  l'ascolto. Restano da misurare sull'unità livelli analogico e PCM, risposta
  e transizioni in uscita.
- **70 80 90.** Lo snapshot del builder contiene l'ID
  `e81cf293-174e-4936-b3cb-db62decedacd` con URL
  `https://rblive.it:8170/radio.mp3`. La revisione effettiva usata nel
  collaudo va ancora confrontata con il browser. Le tracce `WEB_START` e
  `WEB_DECODE_RESULT` distinguono emittente, apertura, probe e decodifica.
- **CD/DVD.** Le tracce `CD_MEDIA_PROBE` registrano stato drive, tipo
  disco e generazione. `CD_EJECT_REQUEST` identifica il comando esplicito.
  Resta da attribuire l'espulsione osservata con la traccia seriale e
  supporti verificati.

Gate offline R07 PASS sullo snapshot del carosello unico per il CID
`150100384753443452137c5b58fd3400`, profilo `proposed-2p5gib`. Suite host
108/108, simulatore 1.307 verifiche, R06 61/61, ASan/UBSan e ARM/QEMU.
ELF UI riprodotto `72411c98…` e payload riprodotto `22eade4e…`.
Report e schermate in `RADIONOVELLI_BUILD_ROOT/radio-carosello-20261220/`.
Le misure sull'unità restano da eseguire in una sessione autorizzata.

## Diagnosi prima del prossimo OTA, 20 dicembre 2026

Radio di sviluppo con CID `150100384753443452137c5b58fd3400`, ELF
installato `a2e19442…`, Linux `6.18.52-radionovelli-ram6-time32`, ora
attestata, p4/p10 RO ai controlli e `tainted=0`. La UI installata
ha eseguito le proprie transazioni p10 durante la sessione e ha
ripristinato RO. Catture in
`RADIONOVELLI_BUILD_ROOT/diagnosi-pre-ota-20261220/`.

- **70 80 90.** ID della voce ufficiale sulla radio
  `5d7d5b53-1f6a-4aa7-9a00-985cd83d4c5a`, URL
  `https://rblive.it:8170/radio.mp3`. Tre GET dal PC sulla stessa rete
  hanno risposto con MP3 dopo 15,16 s, 5,16 s e 5,09 s. Il player
  installato ha chiuso due tentativi dopo 8,01 s con zero frame e
  «URL non raggiungibile». Il decoder ARM installato invocato a parte
  sullo stesso endpoint ha aperto il flusso MP3 in un'altra prova.
  Il fixture locale ha riprodotto il timeout I/O con header o corpo
  ritardati di 6 s. Il correttivo assegna 18 s all'I/O di apertura,
  22 s all'avvio complessivo e conserva 8 s di inattività dopo il
  primo PCM. Il decoder candidato in RAM ha prodotto il primo PCM
  in tre prove sulla radio (15,90 s, 15,61 s e 15,68 s). Sul PC il
  worker completo con sink simulato ha raggiunto l'ascolto e
  rilasciato la sessione con Stop, con 18,79 s di vita del decoder.
  Una risposta trattenuta dal fixture ha prodotto errore dopo
  18,14 s. La prova in pannello della candidata resta aperta.
- **CD/DVD.** Il CD audio leggibile è stato espulso anche dalla Home,
  mentre il contatore richieste SCSI del Pioneer restava a `0x10e`.
  La riprova dalla schermata CD/DVD ha riprodotto l'espulsione e il
  polling ha continuato a riportare supporto assente `02/3A/00`,
  senza un Eject dell'app nella finestra. La causa fisica specifica
  e la riproduzione DVD restano aperte. [Lettore ottico](optical.md).
- **EQ e riconoscimento.** Restano da qualificare in ascolto i livelli
  EQ e le clip FM/DAB con il candidato. Per la ricerca da Web e tuner
  verificare anche la query titolo-artista a YouTube.

Nella ripresa seriale sulla stessa unità, il riavvio pulito della UI
ha recuperato il CD da 11 tracce, con controlli e Play confermati.
Il rigetto al reinserimento ravvicinato e la riuscita dopo attesa di
almeno 20 s hanno motivato il riarmo del Pioneer dopo Eject. La
candidata espone il messaggio di attesa e sospende le interrogazioni
fino al termine del riarmo. [Prova e limiti](optical.md#ripresa-seriale-del-20-dicembre-intervallo-dopo-espulsione).

Il candidato RAM `d60a9961…` ha superato i cicli CD, inclusi
reinserimento durante riarmo e ritorno dalla Home, secondo seriale e
conferma utente. R07 PASS sullo snapshot del riarmo. Sullo stesso
candidato 70 80 90 ha avviato MP3 e prodotto 529119 frame con Stop sicuro,
ma l'utente ha percepito interruzioni periodiche. Il decoder autonomo
ARM ha prodotto circa 38 s di PCM in 34 s dopo la prima risposta;
il correttivo successivo del worker introduce prebuffer maggiorato
per avvio lento e recupero dopo svuotamento. Da verificare live.

### Preparazione OTA app-only consolidation-3

Il CD audio ha superato Play, Stop, espulsione e reinserimento con il
riarmo Pioneer da 20 s sulla candidata RAM. FM e DAB sono stati
confermati in ascolto dall'utente. Il riconoscimento ha restituito
almeno un HTTP 200 sulla candidata precedente; fonte e corrispondenza
della ricerca non sono state confermate. Il prebuffer Web adattivo
supera il fixture con avvio lento e blocchi intermittenti. Per
**70 80 90** il pannello ha confermato avvio e Stop con il primo
correttivo, con interruzioni udibili. Resta aperto l'ascolto continuo
sulla variante con prebuffer adattivo, insieme a DVD, livelli EQ
e riconoscimento distinto per sorgente.

Il gate R07 dello snapshot con prebuffer adattivo è PASS, 108/108 host,
61/61 R06, ARM/QEMU e payload riproducibili. L'ELF di distribuzione
`consolidation-3` è stato ricompilato due volte dagli stessi sorgenti
con la versione OTA e verificato per identità e API Camera/Browser.
SHA-256 `810deab66d894c1a5a81559555869997bea7b57f7b5e3743c54c49edab3cd91d`.
ELF, manifesto con origine `consolidation-2` e firma ufficiale verificata
in `RADIONOVELLI_BUILD_ROOT/server/bundles/consolidation-3/`.
### Installazione pilota dal canale ufficiale

Arrestata la candidata RAM e riavviata la versione persistente
`consolidation-2` con ELF `a2e19442…`. Pubblicati e verificati
manifesto firmato ed ELF sul server ufficiale. L'offerta per
`consolidation-3` è limitata alla coorte 91; il selettore lato
server ha escluso le altre 99 coorti.

- Download confermato dal server alle 00:45:45 UTC del 20 dicembre,
  con versione in esecuzione `consolidation-2`.
- Installazione da pannello osservata via seriale con rilascio
  della UI, transazione p10 e ripristino RO. Il client di partenza
  non invia un evento server dedicato per questa fase.
- La nuova UI ha raggiunto `UI_READY` con ELF `810deab6…`,
  p4/p10 RO e `tainted=0`. `previous` punta a `consolidation-2`.
  Il server ha registrato `consolidation-3` alle 00:46:45 UTC.
  Il supervisore ha segnalato un errore di riconnessione Bluetooth
  all'avvio. Dopo il riavvio l'utente ha confermato il funzionamento
  del Bluetooth con più sorgenti.

L'utente ha confermato che **70 80 90** si avvia e passa più tempo
in ascolto con il nuovo buffer, con interruzioni ancora udibili.
La voce è stata ritirata dal catalogo ufficiale Web mantenendo il
record sorgente. La pubblicazione è passata da 14 a 13 voci, con
le altre 13 invariate, revisione `00ecf70d…`. La calibrazione
adattiva dei tempi di avvio e del rapporto ascolto/buffering è un
intervento futuro. DVD, livelli EQ e riconoscimento restano da
verificare sulla release installata.

Per un OTA successivo sono stati predisposti percentuale di download,
schermata prima del rilascio del display e ricevute persistenti
`downloaded`, `install_started` e `running`. Il nuovo server
accetta anche i messaggi precedenti e deduplica per dispositivo,
tentativo e fase. Queste modifiche richiedono un collaudo con
perdita e ritorno della rete e verifica sul pannello prima del rilascio.

## Offerta OTA pilota consolidation-2 del 19 dicembre 2026

Il commit applicativo `02dba7b` contiene i sorgenti della candidata R07.
La release app-only `consolidation-2` è pubblicata su
`radio.radionovelli.app` per `openssl-pthread-2` e la sola coorte 91
(filtro server `22aa813`). L'ELF di 9.226.520 byte coincide con quello
del gate. La firma Ed25519 è verificata con la chiave pubblica ufficiale;
il manifesto e il bundle riletti via HTTPS coincidono con gli originali.
Un primo trasferimento HTTP/2 si è interrotto lato server; riletture
complete in HTTP/1.1 e HTTP/2 hanno poi restituito gli stessi byte.
Il test host del nuovo client con il servizio Camera precedente è passato.
L'OTA aggiorna l'ELF UI e usa gli helper già presenti nel sistema.

Via seriale, l'unità CID `150100384753443452137c5b58fd3400` aveva
`openssl-pthread-2` (`737279f2…`), p10 da 2,5 GiB, p4/p10 RO e
`tainted=0`. La riconnessione Wi-Fi ha ripristinato la route.
L'utente ha scaricato e installato dal pannello via Wi-Fi. Il file
scaricato aveva lo SHA-256 previsto. Dopo il ritorno alla Home, la
seriale ha confermato `UI_READY`, il processo attivo dalla release
`a2e19442…`, `previous=737279f2…`, Wi-Fi connesso, p4/p10 RO e
`tainted=0`. L'utente conferma audio FM e visualizzazione del nome
quando trasmesso. La seriale conferma 98,7 MHz e sei campioni RDS validi
con PI `5241` e nome `VIRGIN`. Un ciclo precedente riporta
`PLAYER_RELEASE`; la cattura RDS è avvenuta durante un nuovo ascolto.
L'utente conferma Stop FM e riproduzione e Stop Web. Dopo le prove
la seriale registra `PLAYER_RELEASE`, `WEB_CLEANUP safe=1 failed=0
cancelled=1`, mute attivo, amplificatore e alimentazione DAB spenti,
fault alto, p4/p10 RO e `tainted=0`. Dopo arresto da pannello con
`U24_STORAGE_UNMOUNTED` e `System halted`, il distacco e ripristino
dell'alimentazione ha prodotto `Reset cause: POR`. Il boot automatico
ha caricato Linux 6.18 e verificato l'ELF. La seriale conferma
`UI_READY`, SHA-256 `a2e19442…` del processo, p4/p10 RO,
`tainted=0` e riconnessione Wi-Fi con route attiva. Un secondo ciclo di alimentazione riferito dall'utente ha confermato
la stessa release, p4/p10 RO e `tainted=0`. L'RTC inizialmente
segnalava perdita di alimentazione e l'ora era al 1970. Dopo
l'associazione Wi-Fi, il recupero automatico NTP è riuscito con
`rtc_os_match=1 https_trusted=1`. Questo esito conferma il ripristino
della fiducia HTTPS dopo il boot; la tenuta dell'RTC a radio spenta
resta da qualificare. La prova rollback è rinviata.
Evidenze in `RADIONOVELLI_BUILD_ROOT/consolidation-2-20261219/ota-consolidation-2/`.

### Collaudo funzionale di consolidation-2 sulla radio di sviluppo

Riscontro dell’utente sul pannello dopo l’installazione OTA. La colonna
esito rispecchia la copertura di questa sessione. Le conferme seriali
precedenti per FM/RDS, Web, Stop e POR sono riportate sopra.

| Superficie | Esito sulla radio |
| --- | --- |
| FM | Riproduzione e Stop riusciti. Nome stazione visibile quando trasmesso; la seriale ha confermato nome e PI sulla stessa sintonia. |
| Web | Riproduzione e Stop riusciti sulle voci provate. La voce ufficiale **70 80 90** segnala «URL non raggiungibile» sulla radio mentre l’utente la apre da browser. |
| DAB | Scansione riuscita e audio udibile sui servizi trovati, secondo il riscontro dell’utente. |
| Preferiti | Funzionano per FM, DAB e Web nel collaudo. Persistenza dopo POR non esercitata esplicitamente in questa prova. |
| CD/DVD | Il lettore espelle il CD subito dopo l’inserimento, come osservato in una versione precedente. Riproduzione CD e DVD ancora aperte. |
| MicroSD e SIM | Non disponibili per questa sessione. La copertura offline e le prove storiche restano distinte. |
| Impostazioni | Display, Data e ora, Uscite audio, Wi-Fi, Bluetooth, Diagnostica e Aggiornamenti funzionano nelle prove da pannello riferite. |
| Camera | Funzionamento e salvataggio riusciti, percepiti come rapidi dall’utente. Nessun tempo misurato e helper Camera precedente ancora installato. |
| Microfono | Registrazione e salvataggio audio riusciti secondo l’utente. |
| Cerca su YouTube | Riproduzione video e audio riuscita. Rallentamenti sostanziali e fluidità insufficiente. |
| Browser | Escluso dal collaudo funzionale su indicazione dell’utente. |
| Equalizzatore | Applicando un filtro il livello d’uscita cala drasticamente. La risposta in frequenza effettiva resta da verificare. |
| Riconosci canzone | Riconoscimento da Web riuscito in due prove. Il passaggio a YouTube sembra usare il solo artista. Il pulsante non compare durante FM o DAB. |

#### Difetti e verifiche discriminanti

- **Web · 70 80 90.** Confrontare l’URL della revisione ufficiale effettivamente
  caricata sulla radio con la risorsa provata nel browser. Rilevare catena
  dei redirect, HTTP/TLS e fase di apertura/decodifica sul player ARM,
  usando la stessa rete e un’ora valida. Per ora è nota la divergenza
  percepita; la causa e l’equivalenza degli URL restano aperte.
- **CD/DVD.** Sull’inserimento registrare sequenza kernel/drive e presenza
  del supporto fino al probe. Ripetere con CD audio e DVD noti e confronto
  su altro lettore per attribuire l’espulsione al livello corretto.
- **Equalizzatore.** Con la stessa sorgente, uscita e impostazione volume
  misurare livello e risposta con curva piatta e dopo una modifica,
  separando headroom digitale, filtri e gain dell’uscita. Registrare
  sorgente, uscita, preset e bande per rendere il difetto ripetibile.
- **Riconoscimento → YouTube.** Nel primo caso, brano «Lucky Man» e
  ricerca percepita «The Verve», con riproduzione di «Bitter Sweet Symphony».
  Nel secondo AudD ha mostrato «Once in a Lifetime» dei Talking Heads nella
  barra; la ricerca sembrava contenere solo «Talking Heads». Verificare
  la stringa inoltrata e costruire la query con titolo e artista quando
  disponibili. Qualificare separatamente il prelievo audio da FM e DAB
  e l’azione nel mini-player di entrambe le sorgenti.
- **Fluidità YouTube.** Misurare separatamente ricerca, primo frame e
  riproduzione continua; la riuscita di audio e video non misura gli scatti.

La sessione qualifica i percorsi effettivamente esercitati su questa
unità. Le prove MicroSD e SIM richiedono i rispettivi supporti. La prova
di rollback resta rinviata.

## Secondo consolidamento architetturale offline del 19 dicembre 2026

La candidata `consolidation-2` estende `consolidation-1` sul checkout
`c40a48c`, con profilo `proposed-2p5gib` e CID
`150100384753443452137c5b58fd3400`. Gate R07 PASS sui sorgenti congelati;
108/108 test host, 61/61 verifiche R06, ASan/UBSan, QEMU, due build ARM
e due payload identici, controllo dei lock pthread OpenSSL e transazioni
del gestore release.

- ELF UI `a2e19442a06ef0ca25f0e97a4295f607379489bedbf14a83ebc9ab1aecf0dca5`
- Payload `15bdee0c05e3b26f182fec80e5ffa901e9455fcde368e9da62f37d0071515fd9`,
  slot `p4-0054570c905fe50a`

Il coordinatore registra ID, generazione e profondità delle code possedute
dai runner. Stop è prioritario; gli annullamenti locali hanno slot
indipendenti e conservano le richieste degli altri servizi. L'accettazione
del dispatch, il completamento osservato e il rilascio sono distinti.
Il runtime espone snapshot e intenzioni per player, CD, SD, impostazioni,
preferiti, cattura e ciclo Browser/YouTube. La vista conserva navigazione
e dati di presentazione; il runner di cattura non dipende più dalla UI.
La composizione Linux e simulatore mantiene le porte verso i servizi.
Il controllo R01 rileva anche accessi diretti della vista ai campi del
runtime. Rimangono osservazioni e collegamenti espliciti nel composition
root, da mantenere coerenti quando si aggiungono funzionalità.

Il runner connesso ha worker distinti per scoperta, cataloghi, directory,
riconoscimento musicale, aggiornamento, supporto e YouTube. Gli errori e
i ritardi del catalogo sono separati dalla disponibilità delle release.
Il retry del catalogo usa attesa crescente per errori di rete o contesa
prima della transazione; l'esito di commit resta vincolato al contratto
di persistenza. Un fixture tiene bloccati catalogo e directory mentre
partono download OTA e riconoscimento; verifica inoltre la generazione
del risultato directory e il mantenimento dell'offerta aggiornamento.
Il test aggiuntivo YouTube con Chromium ha superato ricerca, riproduzione,
ritorno, inattività, crash simulato e Stop.

Le evidenze sono archiviate in
`RADIONOVELLI_BUILD_ROOT/consolidation-2-20261219/consolidation-2-qualified/`,
con report R07/R06, hash dei sorgenti e artefatti, log, ELF e payload
riletti e verificati dopo la copia. I budget R06 host/app e gli audit
scritture risultano PASS; i byte dei fixture Camera, Microfono e Web
sono rispettivamente 3.814.776, 11.523.186 e 2.266.800.
Queste misure sono offline. Nessuna connessione alla radio o scrittura
eMMC durante il consolidamento; la release installata resta da identificare
sull'unità prima di ogni prova autorizzata. Il [collaudo successivo](#collaudo-funzionale-di-consolidation-2-sulla-radio-di-sviluppo)
ha verificato i percorsi da pannello indicati. Concorrenza, latenza e
durabilità su eMMC richiedono misure dedicate di lock, RO e cleanup.

## Consolidamento offline del 19 dicembre 2026

Riferimento storico: `openssl-pthread-2` del 6 dicembre, ELF
`09ba3349a021fd004dbbd5bb720f1ce7c18549684114adf456bfdbe424320154`.
Le 535 impronte dei sorgenti e strumenti applicativi del gate archiviato
corrispondono a `8ff38ba`; sette test host già compilati sono stati
rieseguiti con esito positivo. La nuova unità ha un ELF specifico per il
proprio CID (`737279f2…`, stesso nome di release). Vedere le rispettive
prove live; il nome di release da solo è insufficiente per identificare
l'artefatto.

La baseline del checkout `c40a48c` e la candidata offline
`consolidation-1` (snapshot sorgenti delle modifiche locali sullo stesso
commit) hanno entrambe R07 PASS, 107/107 host, due build ARM concordi,
R06 61/61, ASan/UBSan, QEMU, verifiche e fault dei payload e del gestore
release. Gate baseline con profilo standard da 2 GiB; candidata con
`proposed-2p5gib`, CID `150100384753443452137c5b58fd3400`, runtime video.
Hash candidata:

- ELF UI `60845a21aea62e621241fb2071c6ad47d7c1b18035d7ddeda4b50ca7fb52fe6d`
- Payload `463c1a9db47cd763cfc5cb5bd23ccfdc9cfe66b35bd6162e84ec016a0766c2e6`, slot `p4-a2e453c7b7dcfeb2`

Le prove salvate in `RADIONOVELLI_BUILD_ROOT/consolidation-20261219/`
includono i report `baseline-isolated-final/report.json` e
`candidate-isolated-final/report.json`, snapshot sorgenti e hash, log
R06, componenti ARM e payload verificati. Gli output dei gate erano su
tmpfs e sono stati riletti dopo la copia su disco. Gli avvii di gate
precedenti erano OPEN per spazio host esaurito, percorsi temporanei fuori
dal perimetro di audit R06 e concorrenza sul lock Microfono dei fixture.
Le riesecuzioni complete hanno usato `/tmp` privati, mantenendo UID host
e percorsi attesi dagli audit.

Interventi: [transazioni p4/p10](emmc.md#consolidamento-transazioni-offline-del-19-dicembre),
[indice e miniature Camera](camera.md#consolidamento-archivio-offline-del-19-dicembre)
e stato delle richieste di cattura nel runtime. Camera e Microfono
condividono le transizioni con generazione, parametri immutabili,
annullamento delle intenzioni pendenti e attesa del rilascio; le viste
leggono lo stato e i runner adattano i comandi al servizio. Il worker
preferenze conserva esiti distinti dei record preferenze ed EQ e il
debounce di due secondi. Rimossa l'API orfana
`radio_wifi_secret_forget`; il formato Wi-Fi v1 resta leggibile.

R06 misura nei fixture gli stessi byte di scrittura della baseline:
Camera 3814776, Microfono 11523186. Le prove incrociate nuovo client
Camera/helper precedente e viceversa sono passate. Per il percorso
accelerato delle miniature e la nuova chiusura p4 occorrono gli helper
Camera abbinati; il nuovo client conserva il percorso compatibile con
la release precedente. Un aggiornamento della sola UI non sostituisce
il daemon Camera installato.

La misura comparativa ancora aperta riguarda apertura
Galleria, risposta a Stop e finestra RW→RO di p4 con archivio vuoto e
quasi pieno, durante salvataggio preferenze p10. Provare Camera, Microfono,
FM e standby/wake con Home silenziosa e confermare la rilettura dei
record dopo POR. Durabilità e prestazioni della eMMC restano aperte.
Questa sezione riguarda il consolidamento offline precedente all’OTA.

## Prima identificazione dell'unità di sviluppo del 19 dicembre 2026

Autoboot fermato via seriale. U-Boot identifica la scheda LINK con
i.MX6DL rev1.3, 2 GiB di RAM e seriale `0x090C59D4EA9AE1F4`. La eMMC
su `mmc1` è una 8GSD4 con settori da 512 byte e tabella DOS
`8318d797`. p10 parte da LBA 3272704 e misura 716800 settori,
p4 parte da LBA 3997696 e misura 10883072 settori, p6 parte da LBA
2183168 e misura 1048576 settori. U-Boot segnala CRC ambiente non valido,
usa i valori predefiniti e indica `bootcmd=boota mmc1`. Il sistema
presente su eMMC resta da identificare. Il rescue Linux 6.18 avviato da
RAM via YMODEM ha confermato CID `150100384753443452137c5b58fd3400`,
15269888 settori, p4 UUID `436b6660-170a-4ad0-b345-cf950b83b59f` e
p10 UUID `0d52e73e-cf1f-43d0-a574-ae29aab6fb90`. L'hash dei sette
settori MBR/EBR coincide con la tabella legacy usata dal pianificatore.
I volumi eMMC erano smontati, boot0/boot1 in sola lettura e `tainted=0`.
La tabella p10 da 2,5 GiB derivata dalla lettura reale coincide nei
tre settori modificati con il riferimento di dicembre e supera
`sfdisk --verify` su immagine sparsa.
Provisioning autorizzato senza backup. La sessione RAM ha applicato i
tre settori della tabella, verificato la nuova geometria e ricreato p4 e
p10 con gli UUID documentati. Installato lo slot `p4-51c560ed21a04df6`
con due ELF ARM identici `openssl-pthread-2` (SHA-256 `737279f2…`),
helper Camera abbinati e runtime Browser video. Verifiche del payload,
del gate geometria in fixture, rilettura su p10 RO e `e2fsck -f -n` su
entrambi i volumi riuscite. La suite offline R07 ha superato 107/107
test host senza fallimenti. `PROVISION_RESULT rc=0`, p4/p10 smontate.
Il primo POR ha raggiunto U-Boot e letto kernel, initramfs e DTB dallo
slot p10. Il comando manuale `bootz` ha passato a U-Boot la dimensione
decimale dell'initramfs (`30031319`), interpretata come esadecimale:
Linux ha rifiutato la regione sovrapposta e si e fermato al panic per
rootfs assente. Nessuna scrittura o `saveenv` in questo boot. Ripetere
il boot temporaneo con dimensione esadecimale `0x1ca3dd7`; il collaudo
live dell'app e il salvataggio dell'ambiente restano da eseguire. Al POR
successivo l'interruzione autoboot non era armata: il `bootcmd` originale
ha avviato Android da immagine raw e ha montato p4 come `/data` in RW.
Questa e prova che l'immagine Android originale persiste fuori da p4/p10;
richiede nuova verifica dell'integrita p4 prima di promuovere Linux.
L'interruzione del prossimo autoboot e stata armata sulla seriale.
Il terzo POR e stato fermato al prompt e il boot temporaneo con initramfs
`0x1ca3dd7` e riuscito: Linux 6.18 ha montato p10 e p4 RO e verificato
l'ELF dell'app. Il primo `radio4g-app start` ha fallito perche
`/etc/radio4g-device-identity` nell'initramfs conteneva ancora il CID
dell'unita precedente, mentre i tre ELF riportavano quello nuovo.
Corretto il file solo in RAM, `radio4g-app start` ha dato rc=0 e la Home
e stata confermata sul pannello. Il packager canonico ora sostituisce e
verifica anche questa identita; il bundle corretto offline e
`p4-c83dc08d2a0bc106`, con gate payload e geometria PASS. Questo nuovo
slot deve ancora essere trasferito, avviato e collaudato dal vivo; il
boot persistente non e stato selezionato.
Il payload corretto e stato poi trasferito in RAM via Wi-Fi con SHA-256
`35490d8e4c5f451dab5be05ae809e5ff45c7fb0643b9b587fdf755130f3945f3`,
estratto e verificato per file. Il nuovo slot e stato scritto su p10,
con runtime video condiviso via hard link, riletto integralmente con
`STAGE_FIXED_PASS` e p10 tornata RO. `radio4g-app shutdown` ha dato rc=0,
liberato Browser/Camera/Bluetooth e smontato p4 e p10. Il precedente boot
Android aveva popolato p4 con directory `/data` Android: prima della
promozione occorre ricreare p4 in rescue RAM e ripetere il boot del bundle
corretto. Non e stato eseguito `saveenv`.
Il rescue RAM e stato ricaricato via YMODEM (11.616.088 byte, CRC32
`67e2a647` come manifesto), usando kernel e DTB del nuovo slot verificati
con CRC in U-Boot. Il preflight ha confermato CID, geometria, tabella,
boot0/boot1 RO, `tainted=0` e p10 integro. p4 e stata ricreata con il suo
UUID e le sole directory RadioNovelli Camera/Microfono; `e2fsck -f -n`
su p4 e p10 e passato. Completato `app/current` dello slot corretto e
verificati i file su p10 RO. `RESCUE_FINISH_PASS`, volumi smontati.
Serve ancora il boot temporaneo di questo slot, poi la selezione
persistente se il collaudo live riesce.
Al POR seguente U-Boot ha caricato lo slot `p4-c83dc08d2a0bc106`:
kernel 5.245.792 byte, initramfs 30.031.306 byte e DTB 40.185 byte.
`bootz` con dimensione esadecimale `0x1ca3dca` ha raggiunto Linux 6.18;
p10 e p4 sono RO, verifica ELF `radio4g-ui: OK`, runtime Browser
`confirmed=1`, servizio Camera inizializzato senza errore di identita.
Wi-Fi si e associato e p10 e tornata RO dopo la scrittura preferenze.
Utente conferma Home, anteprima e Wi-Fi connesso sul pannello. Scatto,
registrazione e altre funzioni non sono qualificati da questa prova.
Selezione U-Boot persistente ancora aperta.
«Arresta» sul bundle corretto ha confermato cleanup audio, Bluetooth e
controlli, GPIO sicuri, `tainted=0`, sync e smontaggio di p4/p10. Linux ha
riportato `Power off not available: System halted instead`, quindi il
distacco elettrico resta non qualificato. Il prossimo POR serve a salvare
e poi verificare la selezione U-Boot di Linux.
Un successivo ciclo di alimentazione riferito dall'utente non ha prodotto
un nuovo banner seriale: la cattura e rimasta a `System halted`. In
quell'istante non e stato eseguito `saveenv`.
Un secondo distacco con attesa ha prodotto `Reset cause: POR` e il prompt
U-Boot. Ambiente precedente registrato: CRC non valido, valore predefinito
`bootcmd=boota mmc1`, `bootdelay=3`, nessuna variabile RadioNovelli.
Impostati `radio4g_path=/bundles/p4-c83dc08d2a0bc106/boot`, i tre load
e il `bootcmd=run bootcmd_radio4g`, con controllo `filesize=1ca3dca`
prima di `bootz`; il fallback stampa `RADIO4G_BOOT_FAIL` e lascia il
prompt, senza avviare Android. I load e il controllo della dimensione
sono riusciti al prompt. Un solo `saveenv`: `Writing to MMC(1)... done`.
Il comando U-Boot `reset` ha prodotto `Reset cause: WDOG`: senza
intervento seriale, l'ambiente e stato letto senza errore CRC, ha caricato
i tre file del nuovo slot e avviato Linux. p4/p10 RO, hash ELF OK,
runtime Browser `confirmed=1`, servizio Camera inizializzato. Manca
ancora il riscontro visivo sul pannello di questo reset automatico.
Nel checkout i builder ora accettano entrambi i CID di sviluppo con il
profilo da 2,5 GiB; il packager genera e controlla l'identita del
file initramfs e gli helper della stessa build. Per ricostruire per
questa unita passare `-DRADIO_STORAGE_LAYOUT=proposed-2p5gib`,
`-DRADIO_DEVICE_CID=150100384753443452137c5b58fd3400` e
`-DRADIO_MEDIA_UUID=436b6660-170a-4ad0-b345-cf950b83b59f` al
builder ARM canonico; usare `RADIO_R07_CID` con lo stesso CID per R07.
Build e verifica offline del packager sono passate per entrambi i CID.
L'output di verifica del checkout aggiornato non e lo slot installato.

Cattura `serial-new-radio-UoDKuEYG/readable.log` nella build root locale.

<a id="identita-dev-03"></a>

## Identità dev-03 prima di video-core-1

| Elemento | Identità del 19 dicembre e OTA del 20 dicembre 2026 |
| --- | --- |
| eMMC | CID `150100384753443452137c5b58fd3400`, 15.269.888 settori |
| Layout | p10 5.242.880 settori (2,5 GiB); p4 e p10 RO a riposo |
| UUID | p10 `0d52e73e-cf1f-43d0-a574-ae29aab6fb90`; p4 `436b6660-170a-4ad0-b345-cf950b83b59f` |
| Boot | Slot `p4-c83dc08d2a0bc106` |
| Ultima app osservata | `consolidation-3` ELF `810deab6…`, [SHA-256 e gate](#preparazione-ota-app-only-consolidation-3) |
| App precedente | `previous` → `consolidation-2` ELF `a2e19442…`. Rollback da provare |
| Recupero | Rescue RAM via seriale indipendente da p10; p6 senza rescue Linux storico |

La [prova OTA del 20 dicembre](#installazione-pilota-dal-canale-ufficiale)
documenta il passaggio da `consolidation-2` a `consolidation-3` e il ritorno RO.
Il [controllo pre-OTA](#diagnosi-prima-del-prossimo-ota-20-dicembre-2026)
ha confermato il CID del 19. Verificare di nuovo CID, UUID e slot prima di intervenire. Il 19 la precedente era `openssl-pthread-2` ELF `737279f2…`.

L’unità CID `150100384753443452137d1358903400` appartiene alle
prove di ottobre–inizio dicembre e ha un suo ELF di `openssl-pthread-2`.
Il CID e l’hash identificano la compatibilità dei binari e dei bundle.

<a id="audit-dab-offline-del-4-novembre-2026"></a>

Audit DAB del 4 novembre: 89/89 host, 61 R06, ARM/QEMU, sanitizer,
confini, fault transazionali e riproducibilità PASS. TSan limitato da WSL.
Replay di 4.291 risposte senza prova di ricezione RF. Dossier offline
`firmware/ui-prototype/r07-dab-audit-20261104-01-delivery/`.
[Analisi DAB](dab.md).

## Sistema persistente e recupero

L’OTA ordinario aggiorna la sola app via manifesto firmato, con scelta
utente e selettori `current` e `previous`. I bundle di sistema abbinano
kernel, initramfs, DTB e helper all’identità e alla geometria effettive.
Verificare CID, UUID, layout, hash, spazio, boot salvato, stato RO e
recupero indipendente prima di una manutenzione. Conservare ambiente
U-Boot precedente, p6 e dati; usare il rescue RAM in caso di incertezza.
[Contratto RAM](README.md#contratto-comune) · [eMMC e transazioni](emmc.md).

Per l’arresto da pannello attendere cleanup, conferma GPIO, sync,
`U24_STORAGE_UNMOUNTED` e `System halted` prima di togliere
alimentazione. Conservare lock e dati quando il rilascio è incerto.
Lo spegnimento elettrico automatico resta da qualificare.

### Coppia di avvio e recupero per p10 da 2,5 GiB

Pronta offline la consegna
`RADIONOVELLI_BUILD_ROOT/firmware/ui-prototype/storage25-delivery-20261204/`.
Il manifesto SHA-256 di consegna è
`feed252fba37526f71ca4928e9c64ded426c35102d85487df9933031fecae6c3`.
`p4-aa3e6c84d2ac3793` contiene `local-video-1` con il runtime video.
`p4-26e9cafa59fd5836` è il rollback di sistema con `favorites-eq-1`
ricompilata dai sorgenti archiviati e con il runtime Browser LTE.
Entrambi usano il profilo `proposed-2p5gib` e hanno superato R06/R07.
Le prove hanno esercitato il rifiuto della geometria vecchia o mista,
lo staging dei due slot su fixture con ritorno RO e il rifiuto per
spazio insufficiente. Il minimo prima dello staging è 797633 KiB
disponibili su p10, inclusi il prossimo bundle e la riserva.

Il rescue è caricabile via seriale con dimensioni, indirizzi e CRC in
`rescue/manifest.json`. Usa gli strumenti ext4 ARM statici e una LAN
di banco con HTTPS e certificato client. Le prove ARM/QEMU hanno
verificato trasferimento, hash, rifiuto del client senza certificato,
backup a segmenti, crescita e ripristino di un'immagine p10, ricreazione
di p4 e rilegatura delle cache FM/DAB alla nuova geometria conservando
le voci. Il player ARM ha riprodotto H.264/AAC e il titolo atteso di
un DVD PAL sintetico con verifica del caricamento di libdvdcss.

Sul PC, dalla radice del repository, usare la consegna verificata
e una directory privata nuova per i certificati. Sostituire
`IP_PC` con l'indirizzo della rete autorizzata.

```sh
tool=tools/ram-test-6.18/system-contract/storage25_lan.py
python3 "$tool" credentials "$PKI" "$IP_PC"
python3 "$tool" serve --bind "$IP_PC" --backup "$BACKUP" \
  --artifacts "$DELIVERY/lan-artifacts.json" --cert "$PKI/server.pem" \
  --key "$PKI/server.key" --ca "$PKI/ca.pem"
```

Il PC deve disporre di almeno 2 GiB più 128 MiB liberi per il backup.
Caricare il rescue da PC via YMODEM, fermare l'autoboot e controllare i
tre CRC prima del boot temporaneo con `rdinit=/init` e console
`ttymxc3,115200n8`. Nel rescue predisporre in RAM `/run/wpa.conf`
privato e `/run/storage25-net/` con `ca.pem`, `client.pem`,
`client.key` e `origin` contenente `https://IP_PC:9443`. Verificare
l'ora del kernel per TLS e correggerla in RAM se serve. Dopo
`storage25-wifi`, eseguire `storage25-maintenance probe` e
`storage25-maintenance backup` con eMMC smontata. Conservare la ricevuta
e richiedere `STORAGE25_BACKUP_VERIFIED` prima di passare alle scritture.

Le fasi successive sono `storage25-maintenance reshape discard-test-media`
e `storage25-maintenance stage`. Per recuperare la geometria precedente
dal rescue utilizzare la stessa ricevuta e
`storage25-maintenance restore restore-original-p10`. Al termine
dello staging, dopo lo smontaggio e il rilascio del Wi-Fi, eseguire da
U-Boot il ciclo temporaneo video, rollback, video. Verificare p4/p10
in RO, preferiti, play/Stop da microSD e dal lettore, FM e arresto.
L'eventuale selezione persistente richiede i risultati live e
approvazione esplicita. Le prove sulla radio sono registrate
[nella sessione di migrazione](#migrazione-p10-da-25-gib-sulla-radio).

### Migrazione p10 da 2,5 GiB sulla radio

Il 4 dicembre, sull’unità CID `150100384753443452137d1358903400`,
il rescue RAM via J62/YMODEM ha salvato MBR/EBR e p10 smontata
(SHA-256 `05320350a98318d701433e0633c902e208e1999c52a9b6237c43246366c03721`).
Verificati ripristino su immagine, crescita ext4 ed e2fsck.
p10 è passata a 5.242.880 settori; p4 a 6.356.992 settori da LBA
8.523.776. Ricreazione p4 e rimozione dei media di prova autorizzate
per quella sessione. Staging dei due slot verificato al secondo tentativo.

Boot temporanei di `favorites-eq-1` e `local-video-1` con p4/p10 RO
e `tainted=0`. Preferiti e FM/Stop riusciti sullo slot di recupero;
un double free all’arresto ha trattenuto il lock. `local-video-1` ha
riprodotto CD audio e H.264 da microSD (circa 8 fps stimati); HEVC
ha fallito e il DVD commerciale è stato espulso prima del probe.
Un altro avvio ha manifestato corruzione heap dopo Wi-Fi e avvio NTP.
[Prove microSD](microsd.md#prova-video-al-banco-del-4-dicembre-2026) ·
[Prove DVD](optical.md#prova-dvd-al-banco-del-4-dicembre-2026).

### OTA app-only `openssl-pthread-2`: installazione e POR

Il 6 dicembre il correttivo app-only `openssl-pthread-2` ha aggiunto una
breve attesa limitata per il mutex e il lock dati occupati, prima di ogni
remount o transazione. Se il lock resta occupato, il salvataggio fallisce
senza iniziare il commit. Test host di contesa temporanea e timeout superati.
Il gate R07 definitivo è PASS con 107/107 test host, due ELF ARM identici,
payload e R06 superati. Il primo tentativo del gate era aperto soltanto
perché `qemu-arm` mancava da `PATH`; ripetuto con il tool disponibile.
ELF SHA-256 `09ba3349a021fd004dbbd5bb720f1ce7c18549684114adf456bfdbe424320154`.
In RAM sulla radio, volume salvato (`committed=1`), Wi-Fi/NTP/HTTPS riusciti
e cleanup confermato per audio, controlli e Bluetooth; p10 RO, `tainted=0`.
La versione installata `openssl-pthread-1` è stata riavviata prima dell'OTA.

Manifesto e firma Ed25519 verificati con la chiave pubblica configurata
sulla radio; manifesto e ELF riletti via HTTPS con hash identici.
Pubblicazione iniziale a rollout zero, poi offerta pilota 1% per coorte 0
e sola versione sorgente `openssl-pthread-1`. L'utente conferma download,
installazione OTA, FM udibile e Stop funzionante. La seriale conferma
`current=09ba3349…`, `previous=53446e7c…`, `UI_READY`, Wi-Fi/NTP/HTTPS,
p4/p10 RO e `tainted=0`. Dopo Stop FM, mute e alimentazione amplificatore
sono bassi, fault alto e alimentazione DAB bassa. Evidenze in
`RADIONOVELLI_BUILD_ROOT/openssl-stability-20261206/r07-pthread-2-pass/`,
`ota-openssl-pthread-2/` e `serial-pthread-2/`.
Arresto da pannello con cleanup confermato, `U24_STORAGE_UNMOUNTED` e
`System halted`; al POR successivo il boot salvato ha caricato Linux 6.18
e `openssl-pthread-2` con lo stesso SHA-256. CID
`150100384753443452137d1358903400`, p10 5242880 settori,
`previous=53446e7c…`, `UI_READY`, Wi-Fi/NTP/HTTPS riusciti, p4/p10 RO e
`tainted=0`. Cattura `serial-pthread-2-por/` nella stessa build root.

<a id="stato-corrente-della-radio-di-sviluppo-6-dicembre-2026"></a>

## Unità storica del 6 dicembre 2026

Istantanea storica dell’unità CID `150100384753443452137d1358903400`.
Slot `p4-aa3e6c84d2ac3793`, app `openssl-pthread-2` ELF `09ba3349…`.
Il crash intermittente durante Wi-Fi/NTP era stato ricondotto alla
build OpenSSL ARM con lock inattivi; ricostruzione pthread, prova RAM
e successivo OTA hanno chiuso il caso collaudato. Identità e stati del
19 dicembre sono riportati nelle sezioni correnti.

### Trasferimento LAN della diagnostica prima del POR

Nella sessione del 4–6 dicembre il trasferimento LAN e la rilettura
dell’hash hanno permesso di esercitare la candidata in RAM senza
selezione persistente. Le evidenze sono in
`RADIONOVELLI_BUILD_ROOT/openssl-stability-20261206/`.
Il gate offline e la prova RAM sono distinti dall’OTA sullo slot attivo.

## Cronologia delle release e delle verifiche

### Aggiornamento firmato dal pannello del 2 dicembre 2026

L’aggiornamento app-only firmato ha verificato compatibilità per
versione sorgente, rollout pilota, download e scelta esplicita dal
pannello. Il portale mantiene immutabili gli artefatti per hash.

#### Avvio a freddo e aggiornamento da reti separate

Le prove del 2 dicembre hanno distinto boot persistente, rete dell’operatore e accesso radio da hotspot. L’app è rientrata in Home senza autoplay. I risultati si riferiscono agli artefatti firmati di quella sessione.

#### Aggiornamento OTA dal dominio definitivo

`connected-10` è stato offerto da `radio.radionovelli.app` a partire da `connected-9`, coorte 0. Manifesto/ELF verificati via HTTPS; installazione da pannello con seriale scollegata, confermata dall’utente. Le successive prove separano download, installazione e versione effettivamente in esecuzione.

#### Correttivo video locale del 3 dicembre 2026

L’app-only ha portato il player a distinguere avvio e riproduzione effettiva. Decodifica e fallback verificati offline; fluidità H.264 e compatibilità supporti restavano da misurare. [Probe e formati](microsd.md).

#### YouTube con audio separato dal preavvio e frame RGB565

Migrazione alla ricerca nativa con preavvio Chromium, presa audio differita e frame RGB565. I fixture misurano shell calda, input, primo frame e cleanup; i tempi del banco reale restano distinti.

#### Assistenza remota per il collaudo YouTube

Supporto su richiesta esplicita, report con scadenza, consensi e stati separati. Le prove VPS hanno verificato endpoint e controlli di accesso; la telemetria aiuta a correlare query, player e primi frame. [Operazioni](../../../server/README.md#pubblicazione-e-staging).

#### Correttivo YouTube connected-14

Le prove del player con bridge ufficiale hanno separato navigazione, iframe, disponibilità audio e primo frame. Il collaudo del 19 dicembre conferma audio/video sulla nuova unità, con rallentamenti ancora aperti.

#### Client connesso: stato live del 29 novembre 2026

Le versioni connesse hanno introdotto pubblicazioni FM/Web, ETag e snapshot persistenti, con OTA separato. Catalogo e loghi sono verificati per pubblicazione; HTTP 200 di uno stream non equivale a decodifica o ascolto. Cronologia e manifesti nel [server](../../../server/README.md#cataloghi-sync-e-release).

### Ripresa live del 21 novembre 2026

R07 è rimasto il boot salvato mentre si esercitavano app-only e slot
temporanei. Le prove di rilascio e arresto appartengono al candidato
osservato, identificato per ELF e non per il solo nome dello slot.

#### Blocco L01-L04: preparazione offline e protocollo live

Slot temporaneo `p4-fac40b728d90e0a2`, ELF `8de1966b…`, rollback app
`76f8c59d…`. Verificati staging, hash e boot temporaneo, Home e arresto
con cleanup e smontaggio. Nessun secondo POR o selezione persistente
in quella sessione. Catture `firmware/evidence/serial/l01-l04-live-20261121-01/`
e `l01-l04-boot-20261121-01/`.

#### Navigazione Browser e candidato per il collaudo sulla radio

Runtime Browser e UI sono abbinati dal manifesto; il bridge ha esercitato comandi, frame, indirizzi, ritorno dalla pagina e Stop. L’integrazione YouTube è distinta dal collaudo Browser generale, escluso dall’ultima sessione.

#### App-only osservabilita tuner installata e provata

Il 21 novembre il boot R07 ha mantenuto la selezione salvata. App-only `76f8c59d…` con trace tuner e short hash precedente `c5c717e2…`. Le catture distinguono tempo di osservazione, timeout e cleanup; nessun esito RF dedotto dal solo trace.

#### Bundle app-only osservabilita tuner del 5 novembre 2026, solo offline

Bundle diagnostico con comandi T4B e sequenze registrate, qualificato sul PC e separato dal candidato DAB del 4 novembre. Consultare il manifesto di consegna prima di associarlo a uno slot.

#### Aggiornamento app-only DAB del 4 novembre 2026

I gate offline e il preflight live sono riusciti. La scansione su quella unità ha trovato zero servizi; Cancel e FM sono riusciti. Nessun ClearDB automatico. Il collaudo positivo del 19 dicembre riguarda un’altra sessione e l’unità corrente. [Evidenze](dab.md).

#### Collaudo live del 4 novembre 2026: candidato p4-6588a40f203526c6

Candidato temporaneo con ELF `91a32e50…`; p4/p10 e runtime verificati per quello slot. L’esito DAB dipendeva dal database osservato e non annullava FM. La selezione persistente R07 restava distinta.

#### Successore Bluetooth, writer e DAB: consegna offline del 4 novembre 2026

Contratti di arresto Bluetooth pending, writer cancellabile e risoluzione DAB per identità verificati offline. La qualifica integrata è proseguita nel blocco L01–L04 del 21 novembre.

#### Correttivo Browser/MMC del 3 novembre 2026, offline

Fault Browser e MMC verificati con fixture e bundle riproducibili. L’avvio, il rilascio del processo e la rimozione media sulla radio richiedevano prove distinte.

#### Bundle correttivo successivo al live del 29 ottobre, solo offline

Candidato integrato preparato dopo difetti di audio e storage emersi nel live. I gate offline non qualificavano CD e DAB; il boot persistente dipendeva dagli esiti sulla radio.

#### App CD buffer live, 30 ottobre 2026

Candidato con buffer CD esercitato live. Confrontare supporto, apertura del device, continuità audio e cleanup per distinguere questa prova dall’espulsione immediata del 19 dicembre. [Storico lettore](optical.md).

#### R07 live e fix FM del 24 ottobre 2026

Qualifica FM/Stop su percorso T4B e rifiniture di selezione/sintonia. Gli invarianti hardware sono riportati nel [contratto audio](audio.md#invarianti-obbligatorie).

#### Candidato app-only Prototype 1 del 28 ottobre, solo offline

Build riproducibile, gate di architettura e prove QEMU del candidato app-only. Il successivo esito live del lettore ha richiesto il ritorno alla release precedente.

#### R01: contratti, confini e baseline offline

Confini di dipendenza, baseline fissata e audit ripetibile. Il controllo successivo copre anche gli accessi della UI ai campi interni del runtime.

### Candidata integrata v1 per la nuova radio

Le revisioni integrate da v15 a scroll7 e R8 abbinavano runtime,
helper e identità unità. Le prove scroll7 hanno superato il rifiuto
p4 per Camera e Microfono causato dal disallineamento iniziale.
Il solo ELF non sostituisce i servizi dell’initramfs.

#### R03: coordinamento e UI, chiusa solo offline

Il coordinamento è separato da LVGL. Accettazione, generazione, stato osservato e rilascio hanno contratti distinti; R03 conserva il gate offline.

#### R06: transizioni e diagnostica, completata solo offline

Matrice di transizioni, fault, strace e budget host/app. I risultati R06 appartengono alla candidata identificata nel report e non misurano durata eMMC sul target.

#### R8 browser confezionato offline

Bundle Browser R8 identificato per manifesto e runtime. Le prove PC e ARM/QEMU hanno preceduto avvio e convalida su banco.

#### YouTube6 con barra laterale: scroll7 offline

Scroll7 è riferimento storico per Browser e cattura p4, con runtime compatibile per il suo bundle. Il rollback completo richiede la verifica della geometria e del rescue.

#### Bundle youtube6 offline

Bundle storico con bridge YouTube, gesti e barra laterale. Le verifiche di packaging precedono quelle hardware.

#### Bundle integrato repair5 offline

Candidato storico per riparazione combinata di UI e helper. Associare slot, manifesti e hardware prima dell’uso.

### Radio precedente: baseline U26/U28a e collaudo v15

**Altra unita**, CID `150100384753443452137c5b58e83400`: p10
`3272704/716800`, UUID `0d52e73e-cf1f-43d0-a574-ae29aab6fb90`,
marker `radio4g-u28a-v1`. Rescue p6 `2183168..3231743`, UUID
`f43c9abd-6ddd-4258-a9e0-9940e5fcb872`, presente solo su questa radio.
U26/U28a completate; boot salvato `/boot/u27-2f85d138ea52`,
Camera r16 provata temporaneamente. U-Boot `mmc 1:a` significa p10.

Fallback `bootcmd_rescue` per mancato caricamento, non ogni errore post-boot;
**non trasferirlo alla nuova unita**. Ambiente precedente:
`firmware/evidence/serial/u26-u28a-emmc-connected/uboot-environment-before.txt`.
Artefatti RAM `firmware/ram-test-6.18/artifacts-u28a-development-r4/`;
[indirizzi/contratto RAM](README.md#contratto-comune).
App a release SHA/current/previous e dati separati; servizi/moduli/kernel
richiedono bundle coerente, non aggiornamento della sola UI.

## Preferiti ed Equalizzatore

Il 3 dicembre 2026 la VPS ha offerto `favorites-eq-1` da `connected-14`
in rollout pilota 1% (coorte 0). ELF app-only da 9.370.048 byte, SHA-256
`4309d39bf67dcbab6492cbbba2d0e898a99f8ba1096e7cbfe13e65e0a22200d8`.
Verificati staging Django/PostgreSQL, firma Ed25519 e download HTTPS,
offerta alla coorte prevista ed esclusione delle altre versioni e coorti.
L’utente conferma l’installazione sulla radio e il funzionamento dei
preferiti. Segnala che la UI richiede una rifinitura.

R07 PASS con 105 test host, due build ARM e due payload identici, contratti
ARM/QEMU e 61 controlli R06. Gli input storici scroll7 e bridge sono stati
recuperati dal checkout Windows e verificati contro i rispettivi manifesti.
Report e archivio app-only in
`$RADIONOVELLI_BUILD_ROOT/firmware/ui-prototype/r07-radio-favorites-eq-final/`.

L'incremento app-only aggiunge una lista ordinabile di 32 preferiti per
scheda Radio. Si salva una stazione selezionata o quella in ascolto.
FM richiama la frequenza senza ricerca. DAB risolve l'impronta del servizio
sul database del tuner verificato per la sessione e ricontrolla l'identità
prima di Play. La cache DAB con impronta consente il salvataggio anche a
freddo. La lista diagnostica storica con soli indici è consultabile.
Web risolve l'ID nel catalogo presente sulla radio e usa l'URL corrente.
Un ID assente mantiene la voce indisponibile fino al suo ritorno. La
Directory online ha un percorso separato.

Nella versione storica con i preferiti, **Impostazioni → Equalizzatore** modifica le curve e salva fino a 12 preset
con nome, ciascuno con le cinque bande di speaker, cuffie cablate e
Bluetooth. Il richiamo mantiene uscita e volume e applica le curve secondo
il [percorso PCM e analogico esistente](audio.md#equalizzazione-statica-dellapp).
**Uscite audio** gestisce l'instradamento.

I file `favorites.v1` ed `eq-presets.v1` risiedono in
`/persist/radio4g-data/v1`. Riutilizzano la transazione p10 delle preferenze,
con copia `.previous` e conferma dopo la rimonta in sola lettura. Una
lettura dalla copia precedente consente il richiamo e blocca le modifiche
fino al recupero del record. Il formato di `equalizer.v1` resta compatibile
con l'ELF precedente. Il ritorno all'app precedente conserva i nuovi file.

Per la release storica, il simulatore 1024×600 ha verificato navigazione, salvataggio senza Play,
richiamo FM e reazione all'indisponibilità DAB e Web. Il contratto ARM sotto
QEMU ha verificato riapertura, scritture tramite i formati legacy, errori
ENOSPC e di sincronizzazione. Il richiamo dei preset EQ, la persistenza
dei preferiti dopo riavvio e il rollback restano da verificare
separatamente dal collaudo funzionale del 19 dicembre.

## Matrice audio

Il 25 novembre EQ2 ha avuto conferma delle quattro uscite
(`outputs-eq2-20261125-02`, 101 test host, ELF `4244b133…`).
Le prove precedenti includevano Web/CD su Beats Fit Pro e WAV/MP3 su
microSD. Pairing, percorso PCM, commutazione durante Play e ascolto
sono verifiche distinte. Consultare la [matrice periferiche](../../qualification.md)
e il [percorso EQ](audio.md#equalizzazione-statica-dellapp).
La conferma delle impostazioni Uscite audio del 19 dicembre non
qualifica tutte le coppie sorgente/uscita.

## Persistenza e connessioni U27

`/radio4g-data/v1/` usa directory root `0700`, file `0600`.
`preferences.v1` conserva volume, luminosita, timeout, fuso, ultima FM e
posizione UI; `wifi.v1` fino a otto reti WPA2. Record con magic/versione,
lunghezza e checksum. Le password sono protette dai permessi, non cifrate
contro root/accesso fisico. Bond BlueZ in due slot privati con SHA-256,
ripristinati in RAM prima di `bluetoothd`.

Scritture serializzate con lock, temporaneo, fsync file, rename, fsync
directory, sync e ritorno `ro`. I dati mancanti/corrotti caricano default
silenziosi senza sovrascrivere il corrotto. Le preferenze conservano una
generazione precedente; Wi-Fi no, per non ripristinare reti dimenticate.
Formati futuri devono leggere v1 o rispettare in sola lettura versioni ignote.

Dopo POR U27 r16 ha riletto hash invariati di preferenze/reti, Home senza
autoplay, Wi-Fi con IP/DNS e Beats Paired/Trusted/Connected con reconnect
al primo tentativo. Provati assenza/corruzione dati, AP/Beats indisponibili,
rollback U25 e FM/Web con Stop. La pagina salvata si riapre solo su richiesta.
Password errata, Dimentica e fault eMMC non sono stati indotti live.

Dettagli da preservare: `ifconfig wlan0 up` richiede timeout 6 s (misurati
1590 ms, oltre il vecchio 1,5 s); un exit 0 di `bluetoothctl connect` non
basta, verificare `Connected: yes` con `info` dopo ogni tentativo.
Evidenze: `firmware/evidence/serial/u27-preflight/` e `u27-resume/`.
Bundle U27: `firmware/ui-prototype/evidence-u27/bundle-r16/`.
Initramfs SHA-256 `2f85d138ea5269db5e7a7a74f275902783c774b149cf8d3d14d9da322d3b1e7f`.

## FM e RDS

Preservare reset/ready/versione T4B, ricerca Forward, volume T4B 2,
speaker raw 16/16, INB1/INB2 e cleanup inverso. Nome PS ammesso con
PI stabile sulla stessa frequenza; cambio sorgente e Stop azzerano
l’osservazione. Strength/quality raw non sono SNR né percentuali.
RDS positivo sulla radio corrente documentato a 98,7 MHz.
[Invarianti audio](audio.md#invarianti-obbligatorie) · [FM](fm.md).

## Media, rete e Bluetooth

Le prove storiche coprono pairing, Dimentica, reconnect, Web HTTPS
e campioni WAV/MP3. SD usa identità USB, blocco e mount RO. Su CD
vanno distinti inserimento, riconoscimento supporto, lettura, ascolto
e Stop. Per i risultati per dispositivo consultare
[Bluetooth](bluetooth.md), [Wi-Fi](wifi-network.md), [MicroSD](microsd.md),
[lettore](optical.md) e [LTE](cellular.md).

## Display, standby, ora e arresto

U23: PWM 0/8/9/10 produce quattro livelli percepibili; zero resta al minimo.
Il timeout conserva FM, il primo touch risveglia senza azionare il comando.
Standby ferma audio/T4B/amp; wake in Home senza autoplay. U24 ha verificato
pressione lunga durante FM e boot persistente; Web/CD/BT e fault da provare.
Un POR ha fallito l'inizializzazione PMIC, il successivo e riuscito.

PCF85063 su I2C0 `0x51`: `hctosys=1` con ora valida; power-loss rifiutato.
Senza batteria la retention fallisce nei cicli POR/WDOG. Con batteria
principale e senza cavo la radio resta accesa e RTC/Linux avanzano concordi:
non e una prova di retention a radio spenta. U25 ha verificato Salva,
rilettura, ora italiana/UTC coerente, sync NTP e Web HTTPS; SNTP multi-server
non autenticato. Rifinitura del titolo finale non rivista live su richiesta.
Evidenze: `rtc-*`, `u23-*`, `u24-*`, `u25-*` sotto `firmware/evidence/serial/`.

## Interazione e stile approvati

Display 1024x600, navigazione Home/Radio/Musica/Impostazioni, mini-player
legato alla sorgente realmente in ascolto. Esplorare una card o cambiare
scheda non avvia audio; selezione touch esplicita. Manopola destra volume e
mute; sinistra navigazione/sintonia, pressione breve standby e lunga arresto
senza eseguire anche l'azione breve. Dopo timeout il primo touch risveglia.

Riferimento operativo: componenti e tema LVGL in `app/src/ui/`,
verificati nel simulatore 1024x600. I criteri visivi da conservare sono:
Fondo/superficie/selezione `#faf6ef/#fffcf7/#f2d4bc`, testo `#35312d`,
secondario `#6f675e`, focus `#805334`, errore `#8b392b`. Titolo 28 px,
testo 21 px, dettagli 18 px; font DejaVu Sans nella build. Touch minimo
48x48, margini 24, spaziature 8/16/24, angoli 10 px. Focus e ascolto distinti,
stati comprensibili senza affidarsi al colore. Le schermate simulate
non provano il funzionamento hardware.

## U30: polishing UI del prototipo v1

Milestone aperta di coerenza visiva e usabilita dell'app di prodotto.
Verificare le schermate del simulatore contro i criteri sopra e i comportamenti
correnti; non ripristinare interazioni superate. Tema e componenti dell'app sono
il riferimento mantenuto, insieme all'approvazione visiva dell'utente.

Perimetro: composizione, proporzioni, gerarchia, tipografia, palette, icone,
card, spaziature, allineamenti, controlli e stati selezionato/attesa/errore.
Estendere la stessa coerenza alle pagine Camera, galleria e Microfono.
Conservare leggibilita, bersagli touch e reattivita, senza regredire audio,
navigazione, stato delle connessioni o sequenze di arresto.

Chiusura: revisione di tutte le schermate principali a 1024x600,
coerenza di tema/componenti e stati, assenza di
testi troncati/sovrapposizioni, verifica di resa RGB565 e touch sulla radio,
poi approvazione visiva dell'utente. Il solo simulatore non chiude la milestone.
La dimostrazione finale v1 richiede anche i gate funzionali U29; snapshot e
reconnect Bluetooth hanno prove R07 dedicate, non derivano dal polishing.

## Architettura e build

Su Windows, le Task VS Code `Radio4G: simulatore (compila e avvia)` e
`Radio4G: simulatore (compila e testa)` usano Ubuntu-24.04/WSL e una build
host dedicata per workspace. L'avvio GUI segue il superamento di CTest;
comandi e prerequisiti nel [README app](../../../app/README.md).
Questo accesso al simulatore non estende la copertura hardware o i gate live.
L'editing C/C++ usa VS Code in WSL con profili host/ARM e database CMake
generati dalla Task `Radio4G: prepara IntelliSense (WSL)`. Include e macro
restano distinti per target; la verifica sintattica offline non promuove hardware.

Thread LVGL senza attese hardware: richieste asincrone identificate,
stato osservato separato da quello desiderato e un solo proprietario audio.
Stop prioritario; cleanup non confermato blocca una nuova attivazione.
Esplorare il catalogo non cambia ascolto; nessun autoplay dopo errore o boot.
Password e chiavi non vanno nei log. Sorgenti in `app/`.

Da WSL/Linux, con dipendenze predisposte:

```sh
bash app/scripts/build-web-media.sh host
bash app/scripts/build-web-media.sh arm
bash app/scripts/build/build-bluetooth-client.sh host
bash app/scripts/build/build-bluetooth-client.sh arm
bash app/scripts/build/build.sh
bash app/scripts/build/build-linux.sh
```

`build.sh` esegue CTest; `run.sh` avvia il simulatore. `RADIO_UI_BUILD_DIR`
seleziona l'output; usare filesystem Linux per estrazione/build LVGL.
Packager: `package-ram.py`, `package-persistent.py`, `package-u27.py`,
`package-bluetooth.py`; usare `--help` e manifesti del bundle pertinente.
Build/test PC e ARM-QEMU non chiudono gate live. Recupero, baseline e
copertura di ogni release restano distinti dal numero di test superati.

Candidato offline DVD CSS `p4-40dc53dec70b3bd2`, predecessore `p4-bb4720d565220646`. Pacchetto di sviluppo `firmware/ui-prototype/radio4g-dvd-css-20261130.zip`, SHA-256 `0c054d35d3123c51bbe212498b0839c7f7194fe5a8be22b94cf86d99fdb419b4`. Il manifesto abbina boot, applicazione e runtime. R07 e controlli ARM/QEMU completati sul PC. Il collaudo hardware resta aperto.
