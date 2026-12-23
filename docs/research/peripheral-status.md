# Stato delle periferiche

La candidata offline [equalizer-1](linux-6.18/application.md) ha superato
13/13 controlli essenziali, R07 con 115/115 test host, ARM/QEMU e R06.
Compatibilità v1 verificata anche con `aa22fc9`. Il prossimo confronto
sugli speaker interni è descritto nelle [prove EQ](linux-6.18/audio.md#equalizzatore-del-pilota).

La versione precedente [stabilization-1](linux-6.18/application.md) introduce
il recupero della selezione OTA e il blocco della riapertura Bluetooth
con figlio in chiusura. Restano aperti il collaudo di interruzione su
eMMC e il cambio sorgente su dispositivo reale.
Prima della migrazione R07 e R06 sono passati offline con 109/109 test host.
Report locale in `$RADIONOVELLI_BUILD_ROOT/stab.k2LlSq/gate/report.json`.
[S10](linux-6.18/application.md) ha superato R07 offline, inclusi R06,
110/110 test host e ARM/QEMU. La qualifica sul dispositivo resta invariata.
La versione riorganizzata aggiunge ai contratti host lo [stress del player](linux-6.18/audio.md).
I nove controlli essenziali e la compatibilità v1 sono passati offline.

## Qualifica del prodotto

[video-core-1](linux-6.18/application.md#video-core-1--candidata-offline)
ha superato R07 offline. Il 23 dicembre è stata attivata l’offerta OTA
della sola app da C3, prima per la coorte 91 e poi per tutte le coorti. Installazione confermata su dev-03.
Per dev-02 è attiva l’offerta dedicata da `connected-15` a
`video-core-1-dev02`, installazione da confermare. Le prove video host e QEMU non cambiano la
qualifica fisica di microSD, DVD, Camera o YouTube. Al banco verificare
prima il ritorno da Wayland a LVGL, il touch e il rilascio audio.

Revisione del 23 dicembre 2026. **C3** indica `consolidation-3`, ultima
[installazione documentata](linux-6.18/application.md#orientamento-e-identita-corrente).
**C2** indica la precedente. **Candidata** indica modifiche successive a C3.
Le righe riportano la prova più pertinente disponibile per ciascun percorso.

Il [gate dello snapshot precedente alla distribuzione](linux-6.18/application.md#preparazione-ota-app-only-consolidation-3)
ha superato 108/108 test host, 61/61 R06 e ARM/QEMU. Ciascuna riga distingue
la copertura specifica dal risultato complessivo. **n.d.** indica che manca
un'evidenza specifica nelle fonti consultate. **Pilota** indica uso verificato
nel perimetro descritto, **aperta** indica verifica funzionale pendente.
Nessuna riga attesta da sola l'idoneità alla distribuzione generale.

| Funzione | Implementazione | Test automatici documentati | Radio o servizio reale | Durata su C3 | Distribuzione e prossima prova |
| --- | --- | --- | --- | --- | --- |
| [Avvio e comandi](#sistema-display-e-controlli) | UI locale | n.d. | C3 UI pronta, controlli provati in sessioni precedenti | n.d. | Pilota · ripetere standby, wake e Stop |
| [FM e RDS](linux-6.18/fm.md) | Scansione e nomi | Protocollo PS ARM/QEMU | C2 nome visibile, C3 ascolto con riconoscimento | n.d. | Pilota · ripetere scansione e Cancel |
| [DAB](linux-6.18/dab.md) | Scan e Play | Replay e fault del worker | Scansione e ascolto C2 | n.d. | Pilota · verificare ritorno FM e Cancel |
| [Web Radio](#diagnosi-pre-ota-del-20-dicembre-2026) | Prebuffer adattivo | Avvio lento e blocchi simulati | C3 interruzioni su 70 80 90, voce ritirata | Interruzioni | Aperta · misurare pause su rete degradata |
| [CD audio](linux-6.18/optical.md) | Riarmo Pioneer | n.d. | C3 lettura e comandi | n.d. | Pilota · ripetere inserimento ed espulsione |
| [DVD](linux-6.18/optical.md) | Player locale | n.d. | C3 da provare | n.d. | Aperta · Play, seek, Stop ed espulsione |
| [microSD](linux-6.18/microsd.md) | Audio e video | n.d. | Audio e rimozione in prove precedenti | n.d. | Aperta · ripetere audio e video con rimozione |
| [EQ](linux-6.18/audio.md) | ±6 dB in stabilization-1 | v1 bidirezionale con c60f4fa | Effetto lieve su C3 | n.d. | Aperta · misurare livelli e bypass |
| [Riconoscimento](#collaudo-audio-della-release-pilota) | PCM CD corretto in candidata | AudD simulato e fallback locale | C3 FM riuscito, CD 503, DAB da provare | n.d. | Aperta · brano noto e caso senza risultato |
| [YouTube e browser](#youtube-con-ricerca-nativa) | Ricerca e player | n.d. per C3 | C3 video atteso da FM | n.d. | Pilota · verificare ritorno e rilascio audio |
| [Bluetooth](linux-6.18/bluetooth.md) | Uscita audio | n.d. | C3 più sorgenti, errore alla riconnessione | n.d. | Pilota · ripetere riavvio con cuffie associate |
| [Wi-Fi e LTE](#rete-storage-e-camera) | Client di rete | n.d. per perdita rete | Wi-Fi e LTE in sessioni precedenti | n.d. | Aperta · perdita rete e autonomia locale |
| [Camera e microfono](#rete-storage-e-camera) | Foto e WAV | Fault p4 e transizioni | File riaperti dopo POR su altra unità | n.d. | Aperta · verificare salvataggio e spazio insufficiente |
| [Preferenze e preferiti](#preferiti-radio-e-preset-equalizzatore) | Dati locali | Fault transazionali | Persistenza su build precedenti | n.d. | Aperta · rilettura dopo aggiornamento |
| [OTA](linux-6.18/application.md#installazione-pilota-dal-canale-ufficiale) | Firma e rollback manuale | Selezione coorte e doppia build | C2 → C3, ritorno RO, versione registrata | n.d. | Pilota · verificare rollback e conservazione dati |
| [Cataloghi e portale](../../server/README.md#cataloghi-sync-e-release) | Django e client ARM | Django, Chromium e QEMU | Catalogo ufficiale aggiornato, migrazione portale da confermare | n.d. | Aperta · confrontare catalogo pubblicato e pannello |
| [Alimentazione](#ora-alimentazione-e-periferiche-residue) | Halt e policy batteria parziale | n.d. per soglie reali | Halt storico, poweroff da qualificare | n.d. | Aperta · distinguere arresto e assorbimento residuo |

Per aggiornare una riga collegare il rapporto del modulo con unità, build,
scenario, durata e risultato. Per la stabilità prolungata registrare anche
memoria, processi residui, errori e stato dopo Stop. Una nuova build richiede
di precisare quali prove sono state ripetute.

I resoconti seguenti conservano i limiti osservati alla data della prova.
Le tabelle [sistema](#sistema-display-e-controlli), [audio](#audio-e-sorgenti),
[rete e storage](#rete-storage-e-camera) e [alimentazione](#ora-alimentazione-e-periferiche-residue)
riportano il dettaglio per periferica.

## Collaudo audio della release pilota

CD audio, equalizzazione e riconoscimento FM con riproduzione del
risultato YouTube confermati dal pannello. Da collaudare la correzione
del riconoscimento CD, il bypass EQ a ±6 dB, il riconoscimento DAB e DVD.
[Esiti e correzioni](linux-6.18/application.md#collaudo-audio-di-consolidation-3).

## Diagnosi pre-OTA del 20 dicembre 2026

CD audio con riarmo Pioneer, FM e DAB confermati dal pannello.
**70 80 90** avvia e si arresta, con interruzioni osservate prima
del prebuffer adattivo. Quest'ultimo ha superato R07 offline.
Il bundle app-only firmato è stato installato via OTA dalla coorte 91.
Bluetooth confermato dall'utente con più sorgenti. **70 80 90** si avvia
con interruzioni residue ed è stata ritirata dal catalogo pubblico.
DVD, livelli EQ e riconoscimento per sorgente restano aperti.
[Misure e stato del gate](linux-6.18/application.md#diagnosi-prima-del-prossimo-ota-20-dicembre-2026).

## Candidata offline successiva a consolidation-2

Pagina Radio unica con carosello della sorgente selezionata, stelle
per FM, DAB e Web e catalogo Web ufficiale.
Corrette composizione della ricerca YouTube e gestione del margine EQ in
PCM. Aggiunta cattura tuner su richiesta. Restano da verificare live
livelli EQ, riconoscimento FM/DAB, stream **70 80 90** e inserimento CD/DVD.
[Modifiche e prove aperte](linux-6.18/application.md#pagina-radio-e-correzioni-successive-a-consolidation-2).

## Qualifica di consolidation-2 sulla radio di sviluppo

`consolidation-2` installata via OTA da `openssl-pthread-2` sul CID
`150100384753443452137c5b58fd3400`, p10 da 2,5 GiB. Su seriale
verificati ELF `a2e19442…`, POR, riconnessione Wi-Fi, recupero NTP,
partizioni RO e `tainted=0`. Gate offline R07 PASS, 108/108 host,
61/61 R06, ELF ARM e payload riproducibili.

- FM con RDS e Web con Stop confermati, con rilascio audio osservato
  via seriale. DAB supera scansione e ascolto secondo il riscontro
  utente. Preferiti FM, DAB e Web riusciti.
- Confermati da pannello Display, Data e ora, Uscite audio, Wi-Fi,
  Bluetooth, Diagnostica e Aggiornamenti. Camera e salvataggio
  Microfono riusciti; salvataggio Camera percepito come rapido.
- Eccezioni aperte: stream ufficiale **70 80 90** raggiungibile da
  browser secondo l’utente ma segnalato non raggiungibile sulla radio,
  espulsione immediata del CD, calo drastico di livello applicando EQ,
  YouTube funzionante con rallentamenti, riconoscimento Web riuscito
  con ricerca YouTube apparentemente per solo artista e azione di
  riconoscimento assente in FM/DAB.
- MicroSD e SIM non esercitate. Browser escluso da questo collaudo.
  Rollback rinviato.

[Dettaglio e verifiche aperte](linux-6.18/application.md#collaudo-funzionale-di-consolidation-2-sulla-radio-di-sviluppo) ·
[Gate offline](linux-6.18/application.md#secondo-consolidamento-architetturale-offline-del-19-dicembre-2026).

## Consolidamento offline del 19 dicembre 2026

Candidata `consolidation-1` per il CID della nuova unità, p10 da 2,5 GiB:
R07 PASS, 107/107 test host, due ELF ARM identici `60845a21…`,
R06 61/61. La baseline del checkout `c40a48c` ha lo stesso esito.
Indice Camera dai metadati, verifica incrementale e miniature già salvate;
lock condivisi p4, sync per volume, esiti preferenze/EQ distinti, transizioni
Camera/Microfono nel runtime. Nessun aggiornamento o prova live effettuati
durante il consolidamento. [Hash, fault e prossimo test](linux-6.18/application.md#consolidamento-offline-del-19-dicembre-2026).

## Stabilità app e OTA del 4–6 dicembre 2026

Crash dell'app riprodotto dopo POR con kernel `tainted=0`.
Tre avvii consecutivi riusciti e abort al quarto confermano
l'intermittenza. La traccia rileva corruzione durante allocazioni OpenSSL;
la libreria ARM usa lock inattivi. Ricostruita sul PC una libreria con
pthread effettivi. Il 6 dicembre il controllo ha riprodotto il crash
al quinto avvio (codice 139). La candidata `openssl-pthread-1` ha superato
R07 e una prova RAM di 612 secondi senza crash; FM udibile e Stop efficace
confermati dall'utente. Il salvataggio preferenze inizialmente falliva perché
la shell seriale del banco tratteneva il lock dati. Rilasciato quel lock,
profilo Wi-Fi e volume sono stati salvati, lo Stop ha confermato il cleanup
e otto cicli su otto con Wi-Fi, NTP e HTTPS sono riusciti. La candidata è
stata installata nello slot `p4-aa3e6c84d2ac3793`, con la precedente
release conservata. Il boot persistente compatibile con p10 da 2,5 GiB è
stato verificato dopo POR, con Wi-Fi/NTP/HTTPS riusciti e p4/p10 RO.
Il correttivo `openssl-pthread-2` attende brevemente un lock dati occupato
prima di iniziare la transazione. R07 PASS (107/107 test host, due build ARM
identiche), prova RAM con volume salvato e cleanup riuscito. L'OTA firmato è
stato installato dalla VPS; l'utente conferma FM e Stop. `current=09ba3349…`,
`previous=53446e7c…`, Wi-Fi/NTP/HTTPS riusciti, p4/p10 RO e `tainted=0`.
Arresto sicuro e successivo POR confermano la stessa release installata,
Wi-Fi/NTP/HTTPS e partizioni RO.
[Prove e recupero](linux-6.18/application.md#ota-app-only-openssl-pthread-2-installazione-e-por).

## YouTube con ricerca nativa

`youtube-fast-2` prepara Chromium mentre la sorgente corrente suona,
passa l'audio al tocco su Cerca e decodifica i frame RGB565 fuori da LVGL.
Le prove offline includono tre geometrie JPEG e Chromium/Weston su PC.
KMS sulla radio, accelerazione hardware e confronto Cerca → riproduzione
stabile restano aperti.
[Percorso e misure](linux-6.18/application.md#youtube-con-audio-separato-dal-preavvio-e-frame-rgb565).
Il suo aggiornamento app-only `connected-12` è in offerta pilota dalla
VPS per `connected-11`, coorte 0. Dopo riaccensione l'utente conferma
`connected-12`, touch, FM e passaggio audio al tocco su Cerca. Il player
risulta indisponibile. Sulla pilota `connected-13` il primo tentativo
ha incontrato un timeout DevTools. Nella riprova del 3 dicembre il
player ha riprodotto audio e video dopo Play. L'utente riferisce
ricerca più rapida, buffering, audio e video a scatti e schermata
nera con «Video non disponibile» dopo un tocco nel player.
Consegna dei report remoti verificata. Fluidità e gestione di
pausa/ripresa restano aperte.
[Offerta OTA e assistenza](linux-6.18/application.md#assistenza-remota-per-il-collaudo-youtube).

L'OTA app-only `connected-14` è in offerta pilota da `connected-13`,
coorte 0. Recupero della navigazione tardiva, report del player e ciclo
Play/pausa/ripresa/Stop verificati offline con Django/PostgreSQL locale
e fixture. Il profilo 854×480 ha prodotto circa 15 fps applicativi sul
PC con due core e 2 GiB. Fluidità e continuità con YouTube sulla radio
restano da collaudare. [Correttivo e misure](linux-6.18/application.md#correttivo-youtube-connected-14).

## Preferiti radio e preset Equalizzatore

OTA app-only `favorites-eq-1` in offerta pilota da `connected-14` alla
coorte 0, con gate R07 PASS. Il simulatore ha verificato le liste distinte
per sorgente, l'indisponibilità DAB/Web e il richiamo EQ.
Il contratto ARM/QEMU ha verificato identità, dati legacy e recupero della
copia precedente. L’utente conferma l’installazione OTA e il funzionamento
dei preferiti sulla radio. Restano aperti la rifinitura UI e il collaudo
dettagliato per sorgente, EQ e persistenza.
[Comportamento e gate](linux-6.18/application.md#preferiti-ed-equalizzatore).

## Scatto, galleria e captive portal implementati offline

La candidata `camera-portal-1` include diretta durante il salvataggio, swipe
e rotazione per foto. Suite host 103/103 e prove Camera ARM/QEMU superate.
Il simulatore ha verificato swipe e comando di rotazione. Tempi di scatto e
salvataggio, continuità del pannello e rilettura dopo POR saranno verificati
sulla radio con il prossimo bundle cumulativo.
[Camera](linux-6.18/camera.md#scatto-con-diretta-continua-e-galleria-avanzata).

Aggiunto il controllo Internet sul Wi-Fi e il login esplicito nel Browser.
Verificato offline il passaggio fra portale, accesso da verificare e accesso
disponibile con risposte simulate del probe. Chromium host ha seguito il
redirect e inviato il modulo di un portale sintetico. Caddy locale ha
restituito 204 sia in HTTP sia in HTTPS e 404 per le altre route del nome
HTTP. Pubblicazione degli endpoint e collaudo con access point reale sono
rinviati alla stessa finestra di rilascio. Il gate integrato R06/R07 resta
aperto per il bundle cumulativo.
[Wi-Fi](linux-6.18/wifi-network.md#accesso-alle-reti-con-captive-portal).

## Fonte dati FM AGCOM

Import, revisioni e ripristino degli XLS verificati su PostgreSQL con dati sintetici. Il replay Chromium ha scaricato gli XLS di prova. Il portale pubblico ha restituito HTTP 403 da Ubuntu e dalla VPS. Restano da verificare export reali, copertura e paginazione. La ricezione FM continua a essere misurata sul tuner. [Fonte FM AGCOM](linux-6.18/fm.md#fonte-fm-agcom-lato-server)

## FM e RDS con connected-11, 3 dicembre 2026

L'utente conferma Virgin ancora nel catalogo. Dopo una scansione silenziosa
in un altro luogo, quattro stazioni hanno mostrato il nome in ascolto e
circa quindici sono rimaste senza nome dopo circa 30 secondi ciascuna.
Resta da attribuire la mancata lettura per frequenza.
[Riscontro e prova discriminante](linux-6.18/fm.md#riscontro-utente-con-connected-11-3-dicembre-2026).

## Aggiornamento remoto del 2 dicembre 2026

Installazione da Diagnostica via Wi-Fi HTTPS firmato e rollback manuale
riusciti sulla nuova radio. Seconda installazione riuscita dal pannello
con la sola rete Wi-Fi e seriale scollegata, sullo staging locale.
Sync server, audio Web, Stop e Camera/Galleria verificati. FM
sintonizzata con ascolto non conclusivo al chiuso.
Riconnessione Bluetooth da ricollaudare a seguito del riavvio dell'app.
[Terzo giro](linux-6.18/application.md#avvio-a-freddo-e-aggiornamento-da-reti-separate):
avvio a freddo senza seriale, radio su hotspot e PC su Roma 3.
Download e installazione di `connected-9` riusciti da staging HTTPS
esterno, con sync della nuova versione e ritorno alla Home.
Ascolto Web e Stop confermati anche su `connected-9`.
Dal dominio definitivo, dopo avvio a freddo senza seriale, confermati
sync del catalogo Web, loghi, ascolto e Stop su `connected-9`.
Download e installazione di `connected-10` riusciti dal pannello
via hotspot. Anche `connected-11` è stato installato da remoto al secondo
tentativo. Sul pannello verificati versione attuale, versione precedente
e controllo manuale senza nuove offerte. [Prova dalla VPS](linux-6.18/application.md#aggiornamento-ota-dal-dominio-definitivo).
[Identità, dati e prove](linux-6.18/application.md#aggiornamento-firmato-dal-pannello-del-2-dicembre-2026).

## Aggiornamento media/audio del 1 dicembre 2026

App-only `8cbedb59...` installata sulla stessa unita con gate R07 PASS,
`previous` `8a2e84b7...`, p4/p10 RO e `tainted=0`. Il CBR 44,1 kHz ora
arriva alla fine ma con pause e ripetuti `EPIPE` recuperati: ancora aperto.
VBR 48 kHz e Stop riusciti, cleanup sicuro.
La build precedente `8a2e84b7...` ha qualificato FM 98,7 MHz verso Beats
Fit Pro con audio udibile, mute e Stop; microSD ha indicizzato 63 file,
inclusi video. I video non si aprono: il runtime montato non contiene
`/opt/player`. Il CBR 44,1 kHz ha pause su Bluetooth ed `EPIPE` su speaker;
il decoder isolato produce tutti i frame. Evidenza COM8:
`firmware/evidence/serial/media-audio-20261130-raw.log`.

## Collaudo media/audio sulla nuova radio, 30 novembre 2026

Update app-only successivo: `current` `8a2e84b7...`, `previous`
`99d082e8...`, ELF installato verificato, p4/p10 RO, `tainted=0` e
`UI_READY`. Gate R07 finale PASS; ricollaudi media/audio ancora in corso.

Baseline live: slot LTE `p4-bb4720d565220646`, app current
`99d082e8...`, previous `544709bd...`, p4/p10 RO, `tainted=0`.
Runtime montato SHA-256 `7687a1f2...`, diverso dal candidato DVD CSS
`dfa64c76...`; nessun cambio slot eseguito. Evidenza COM8:
`firmware/evidence/serial/media-audio-20261130-raw.log`.

| Percorso | Esito sulla stessa unità | Lacuna/prossimo discriminante |
| --- | --- | --- |
| microSD | 54 audio indicizzati, WAV e MP3 48 kHz udibili; file corrotto con cleanup sicuro; rimozione durante Play e reinserzione con WAV di nuovo udibile | Video assenti dalla UI attiva; due MP3 44,1 kHz falliscono. Diagnosticare write PCM e collaudare app/runtime video |
| CD | Disco espulso, `CD_OPEN errno=2`, `/dev/sr0` assente | Probe/alimentazione del Pioneer prima di TOC, CD-TEXT e autoplay |
| DVD-Video | Nessuna prova fisica in questa sessione | Verificare drive; poi sintetico in chiaro e CSS sul runtime abbinato |
| FM/RDS | Virgin 98,7 MHz udibile; PS `VIRGIN` acquisito e scritto nel catalogo | Rilettura del nome dopo nuovo avvio; causa errore startup 97,9 MHz |
| Audio | FM speaker→jack, mute e Stop riusciti; WAV microSD con EQ, mute/ripristino e Stop riusciti; MP3 48 kHz microSD→Beats con volume, mute, EQ e Stop riusciti | FM→Beats Fit Pro fallisce sulla vecchia app; correzione PCM A2DP installata da ricollaudare |
| DAB | Nessuna nuova scansione; DB conservato | Misura che distingua ricezione RF, ricerca, enumerazione e audio |

## Volume di uscita - candidato app offline

Muto e 0% comandano il silenzio stereo. Speaker interni, esterni, jack e
PCM Bluetooth usano una scala di attenuazione riferita al proprio massimo.
Il residuo udibile segnalato sulla radio e i rapporti di livello fisici
richiedono la misura sul dispositivo. [Curva e prova discriminante](linux-6.18/audio.md#manopola-muto-e-livello-relativo-delle-uscite).

## Client connesso: verifica live del 29 novembre 2026

Riconoscimento, banco PC verso staging: clip di riferimento HTTP 200
(*Vibe Ace*, Kevin MacLeod), silenzio HTTP 204. Il controllo salute
dell'indice segnala 503 per checkpoint assente. Sul target verificato il TCP
verso il relay; cattura, POST e risultato a display restano da verificare
per ciascuna sorgente. [Condizioni di prova](linux-6.18/application.md#client-connesso-stato-live-del-29-novembre-2026).
Una pubblicazione Web di prova è stata ricevuta dalla radio. Lo staging è
tornato alla pubblicazione 14, identica alla 12; il sync di ripristino sul
target resta da verificare a causa della console COM8 senza prompt.
Nel controllo successivo l'utente ha confermato la scomparsa di «Test
riconoscimento» dopo ritorno del Wi-Fi. La verifica seriale finale della
copia locale e di p10 resta aperta perché COM8 non restituisce il prompt.

Il Browser della radio ha aperto la pagina leggera dello staging, cercato
`thriller` e avviato il primo risultato nel player ufficiale. L'utente ha
confermato audio, video, ritorno alla ricerca con Indietro e qualità 480p.
Il percorso funzionale YouTube è accettato per questo collaudo; frequenti
pause di buffering impediscono di qualificare la fluidità. La sessione
richiedeva una mappatura DNS in RAM e una riassociazione Wi-Fi quando la
radio, pur associata, non raggiungeva neppure il router. Il correttivo
`connected-7` ha superato R07 ed è installato in persistenza con hash
verificato. `previous` conserva `connected-6`, p10 è RO e `tainted=0`.
La miniatura di Radio Onda Rossa è visibile live nella Web Radio. Il suo
stream pubblicato ha dato «URL non raggiungibile»; ascolto e continuità
durante sync sono in prova con uno stream LAN separato. Lo stesso MP3,
inizialmente consegnato a circa 6,6 KiB/s e scaduto senza frame, è stato
ascoltato con un server LAN rapido; l'utente riferisce pause circa ogni
cinque secondi. Staging Web ampliato a 14 voci: il sync del nuovo snapshot
è avvenuto al primo avvio del candidato. L'utente ha confermato il catalogo
sul pannello e audio pulito da Radio Rock 106.6. Le altre voci aggiunte e
la continuità durante un sync con stream attivo restano da provare.
Il controllo esteso dell'utente ha poi trovato irraggiungibili la maggior
parte degli URL del catalogo da 14; Virgin Classic Rock ha audio con pause
ricorrenti. Lo staging ha pubblicato una nuova selezione Web da dieci
stazioni, tutte con HTTP 200 e campione audio MP3/AAC decodificato su PC.
Il nuovo sync sulla radio è riuscito: catalogo attivo da 6.195 byte con i
dieci nomi curati, copia precedente da 8.419 byte conservata e sorgente
tecnica assente. Conteggio sul pannello e riproduzione delle nove voci non
già confermate restano aperti.
Nel giro completo l'utente ha confermato cinque stream con audio pulito e
cinque con buffering. Lo staging ha pubblicato un successore da otto voci:
le cinque stabili più Radio Company, Radio Easy Rock e Otto FM (AAC 64 kb/s,
HTTP 200 e decodifica PC). La radio ha sincronizzato otto nomi e otto
miniature; la copia precedente è conservata, p10 è RO. Conteggio e ascolto
dei tre sostituti sul pannello restano da confermare.
Radio Company e Radio Easy Rock hanno poi dato audio pulito e tutte le
otto miniature sono state confermate. Otto FM ha buffering; la revisione
Web 12 lo sostituisce con Radio Easy Network (AAC 64 kb/s verificato su PC).
Il sync live ha attivato otto voci e otto loghi, con copia precedente
conservata, p10 RO e `tainted=0`. L'utente ha confermato il logo di Easy
Network e audio pulito senza buffering nel minuto osservato. La revisione
12 è congelata sullo staging; le otto voci hanno un riscontro positivo sul
target, con durata della prova limitata e diritti dei marchi da verificare
prima della distribuzione in produzione.
[Identità e rollback](linux-6.18/application.md#client-connesso-stato-live-del-29-novembre-2026).

Client connesso, 26 novembre. Il comando PS FM corretto ha superato
host/ARM/QEMU. Il banco ARM/QEMU verso Django in loopback ha verificato
sync 200/304, artefatti con hash, alias FM condiviso e disambiguazione,
envelope Ed25519, riconoscimento WAV 200/204 e diagnostica 204/401.
Queste prove usano un client di protocollo e clip di riferimento. Restano
aperte ricezione PS, visualizzazione sul pannello, prelievo PCM durante
l'ascolto per sorgente, riproduzione YouTube e staging raggiungibile dalla
radio. [FM e RDS](linux-6.18/fm.md)

Il [pilota dei servizi connessi](../../server/README.md) risulta verificato lato host. Acquisizione dell'audio riprodotto per sorgente, ascolto continuo e ritorno dal player YouTube richiedono qualifica sul target.

Il portale web con ruoli User, Staff e Admin è verificato offline con
Django e Chromium, usando catalogo e stream di prova. AudD primario e
fallback locale sono verificati con risposte simulate, incluso il limite
di tentativi sotto concorrenza PostgreSQL. Il prossimo test è una clip
autorizzata su AudD in staging con credito verificato. [Configurazione e contratti](../../server/README.md#identificazione-musicale)

Le operazioni web usano la sessione unica del portale e perimetri distinti
per Staff e Admin. In staging locale, la migrazione ha conservato utenti
e dati storici e ha richiesto il cambio password agli operatori. Chromium
ha verificato i flussi di accesso, supporto e import AGCOM sintetico
attraverso Caddy. Il passaggio sulla VPS resta da verificare.
[Portale e migrazione](../../server/README.md#portale-web-e-ruoli)

Esplora e il sync della radio leggono lo stesso catalogo Web. Verificati
in staging locale il passaggio dagli snapshot attivi, gli aggiornamenti
diretti Web e FM e la compatibilità del client ARM in QEMU. Chromium ha
verificato la conferma dopo ascolto e i preferiti del browser e del
profilo. Restano da verificare la migrazione sui dati della VPS e
l'ascolto delle nuove stazioni sulla radio.
[Cataloghi server](../../server/README.md#cataloghi-sync-e-release)

La scheda dispositivi distingue ultima versione scaricata e versione in
esecuzione dichiarata dalla radio. Verificati offline il client ARM in
QEMU e il salvataggio Django sullo stesso dispositivo. Il server ha poi registrato C3 dopo l’OTA del 20 dicembre. Resta da verificare la versione dichiarata dopo rollback.
[Stato dispositivi](../../server/README.md#stato-dei-dispositivi)





Pioneer Q609, 23 novembre: boot temporaneo L01-L04 dopo POR, probe e app
in RAM. Disco da 10 tracce, Play 1, Espelli, secondo TOC e Play 6 con PCM
sull'uscita interna. [Prova e limiti](linux-6.18/optical.md).

Pioneer DVR-K06 Q609: con DVD_EN basso il lettore gia enumerato ha
trattenuto lo stesso disco; UI corretta in RAM su L01-L04, TOC 14,
tracce 1 e 4 e Stop sicuro, musica confermata. Reinserzione espulsa anche
su Home appena avviata, DVD_EN basso e nessun fd sr0 della UI.
Probe initramfs aggiornato offline per preservare DVD_EN sul Q609 gia
enumerato. [Prova del Pioneer](linux-6.18/optical.md).

CD, variante in RAM con pausa iniziale: apertura di sr0 dopo 5021 ms,
espulsione confermata, nessun TOC. [Confronto dei boot e schema J8](linux-6.18/optical.md).

CD post-POR nello slot Browser p4-181e06c83f3661f0: UI 96f0c004,
prima inserzione espulsa; identificazione anticipata eseguita una volta,
CDS_NO_DISC dopo 4,132 s, nessun TOC. Rollback app 43c58ca1.

CD, 22 novembre: verificato offline il mantenimento di DVD_EN quando il disco
scompare tra controllo del drive e identificazione del supporto. Candidato
provato in RAM: prima inserzione espulsa, sense 02/3A/00, nessun Eject
app o TOC. Due CD hanno dato inizializzazione di 3,57/3,78 s e ritorno ad assente.
Espulsione riprodotta a UI e sonda ferme con zero richieste SCSI nella finestra.
[Modulo e prova discriminante](linux-6.18/optical.md).

Collaudo temporaneo L01-L04 del 21 novembre: `p4-fac40b728d90e0a2`
installato e avviato senza `saveenv`; selezione persistente R07 conservata.
Home silenziosa, FM 98,7 MHz/Stop, Microfono WAV udibile e cinque scatti
Camera sul primo boot riusciti. Standby/wake torna alla Home senza autoplay,
ma a luminosita software 0 il display resta visibilmente acceso. INA226:
3,280/4,995 V non calibrati; LTC2944 su I2C2 risponde con tensione raw 0;
RTC segnala power loss e l'app marca ora/HTTPS non attendibili. L03 FAIL nel
bundle: `cellular-control` non riconosce i nomi GPIO troncati da debugfs.
La correzione solo RAM ha permesso on/identita Telit, sei porte ACM/wwan0 e
off sicuro; SIM assente per adattatore mancante, PPP/Internet bloccati.
Browser: primo avvio
`protocol_failed=1` dopo ~20 s, secondo `example.org`/Back riuscito e
Chromium rilasciato. CD: prima inserzione espulsa prima del TOC; seconda
inserzione stabile, TOC 14, audio e Stop riusciti. p4/p10 RO, `tainted=0`
ai controlli. [Identita](linux-6.18/application.md#orientamento-e-identita-corrente),
[LTE](linux-6.18/cellular.md), [CD](linux-6.18/optical.md).

Successiva app-only del 21 novembre: osservabilita `76f8c59d...` installata
con backup corrente 95/95 file verificato, previous `c5c717e2...`, boot R07
invariato. Home silenziosa; DAB con antenna estesa completa in 44,4 s, 130
campioni e tre totali sempre zero, enumerazione zero. Traccia scanner 2207
eventi senza drop: 273 TX/risposte accettate, GPIO e rilascio coerenti.
Ricezione/audio DAB e causa dello zero restano aperte. p4/p10 RO,
`tainted=0`. [Dettagli](linux-6.18/dab.md#app-only-di-osservabilita-live-21-novembre-2026).

Live 21 novembre 2026, boot salvato R07 con app `c5c717e2...` verificata per
SHA, CID/layout attesi, p4/p10 RO e `tainted=0`: CD Pioneer si ferma prima
del TOC con `drive_status=2` ripetuto e `CD_MEDIA_WAIT power_retained=1`;
l'utente riferisce espulsione fisica. Il valore 2 da solo non prova la causa
meccanica. Browser: primo avvio termina dopo circa 20 s con
`BROWSER_EXIT exit=1 protocol_failed=1`, mentre il Wi-Fi si disconnette;
dopo riconnessione, un secondo avvio mostra la Home in circa 15 s;
`example.org` e Back riescono, con `BROWSER_EXIT exit=0 expected=1`
e cleanup Web sicuro. Dopo riavvio app con diagnostica, Wi-Fi connesso,
pagina leggera e Back riescono ancora (`BROWSER_LOAD`, frame presentati,
`exit=0 expected=1`); app poi ripristinata senza diagnostica. Il primo
crash resta intermittente, non attribuito alla rete. YouTube non qualificato.
DAB con antenna estesa:
scan `0..40` completa in 37,3 s, DB totale 0 ed enumerazione 0, confermati
dalla UI; p4/p10 RO e `tainted=0`. Il successivo staging L01-L04 e descritto
in apertura; recupero completo e qualifica restano aperti.
Traccia `firmware/evidence/serial/feature-live-20261121-01/`.

Preparazione L01-L04 avviata offline il 6 novembre: adattatore backlight
con readback, contratti energetici, fault RTC e osservabilita LTE.
Il gate originario non dava nuova qualifica hardware. Candidato integrato
`p4-fac40b728d90e0a2` verificato offline: R07/R06, 97/97 test host,
ARM/QEMU, doppia build e staging con fault PASS. Freeze e recupero live
ancora aperti; [consegna e protocollo](linux-6.18/application.md#blocco-l01-l04-preparazione-offline-e-protocollo-live).


Stato consolidato al 5 novembre 2026. **R01-R07 chiuse offline; qualifica
integrata/produzione non completa. App-only DAB provata live**, con
ricezione/audio e causa del DB zero NON CONCLUSIVI.

Successore solo offline del 5 novembre: osservabilita integrata del worker
DAB (GPIO, UART TX/RX, risposte accettate/ignorate, acquisizione/rilascio e
totali) e contatore `01/14` durante Searching. Startup corrente conservato;
90 test host e 75 casi worker/PTY PASS (host/sanitizer/ARM), TX/RX esatti
contro peer, build ARM completata. Nessuna nuova prova RF o installazione.
[Tracce e limiti](linux-6.18/dab.md#osservabilita-del-worker-corrente-5-novembre-2026-solo-offline).

Estensione successiva: traccia anche del player FM/DAB (RDS/qualita,
GPIO/Stop), sessioni correlate a request/generation/token e dinieghi
dell'arbitro. Storico separato scanner/player; test delle transizioni con
query pendente e cleanup fallito. [Ownership e prove](linux-6.18/dab.md#passaggi-di-proprieta-fmdab-successore-offline-del-5-novembre).

Al 5 novembre il bundle app-only osservabilita `76f8c59d...` era **solo offline**:
93/93 host, gate R07/R06 PASS e ARM riproducibile; dossier e piano live
[disponibili](linux-6.18/application.md#bundle-app-only-osservabilita-tuner-del-5-novembre-2026-solo-offline).
Installazione e nuova prova live sono registrate in apertura di questa matrice.

Precedente gate completo R07/R06 PASS, app `c5c717e2...`, geometria p10 2 GiB/p4 3616 MiB.
Live: installazione app-only RC0, `current=c5c717e2...`,
`previous=d7e47784...`, p4/p10 RO e boot salvato R07. Ricezione ancora aperta.
Con antenna estesa confermata: scan `0..40` terminata in 43,7 s,
tre totali zero e doppia enumerazione vuota; Stop/cleanup sicuri.
Rilettura successiva zero. Cancel durante Searching con Stop ACK e cleanup
sicuro; FM 98,7 MHz udibile e Stop confermati dall'utente. App current
`c5c717e2...`, previous R07, p4/p10 smontate e `System halted` finale.
Causa, ricezione e audio DAB non conclusivi.
[Payload e preflight](linux-6.18/application.md#aggiornamento-app-only-dab-del-4-novembre-2026).

Il candidato `p4-6588a40f203526c6` ha prove temporanee positive per shutdown
con reconnect Bluetooth pendente e writer Microfono attivo, dati riletti
dopo POR. CD >=180 s e dieci cicli Camera su due boot sono acquisiti sul
predecessore Browser/MMC. Questa prova storica terminava con app R07
`d7e47784...` e `System halted`; oggi la stessa app e `previous` dell'update
app-only, mentre il boot salvato resta R07. Non confonderlo con il candidato.
[Prove e hash](linux-6.18/application.md#collaudo-live-del-4-novembre-2026-candidato-p4-6588a40f203526c6).

Le tabelle distinguono percorsi storici validati, risultati sulla nuova unita
e limiti. I test offline non sono prove RF, audio udibile o durabilita.
I residui sono assegnati alle [milestone L/F](prototype-roadmap.md), senza
riaprire automaticamente il refactoring o la DAB.

## Sistema, display e controlli

Geometria corrente: p10 2,5 GiB, p4 3616 MiB, UUID conservati; rescue RAM
indipendente da p10 provato dopo resize. P6 non e il rescue della vecchia
radio; v15 originale non e rollback presunto compatibile. Dati p4 precedenti
al resize sacrificati con autorizzazione, non recuperabili dalla sola inversa.
[Identita, backup e recupero](linux-6.18/application.md#sistema-persistente-e-recupero).

| Periferica | Risultato live | Limite residuo |
| --- | --- | --- |
| Console J62/UART4 | U-Boot/Linux, `ttymxc3`, 115200 8N1 | Nessuno nel percorso provato |
| Boot RAM | YMODEM, CRC, Linux/initramfs/DTB senza mount eMMC | Conservare il contratto RAM |
| eMMC U26/U28a | Vecchia radio: update/rollback app; nuova radio: p10 inizialmente 2 GiB, ora 2,5 GiB, p4 3616 MiB. Boot ponte e dati di prova riletti dopo POR; recupero RAM provato dopo resize | P6 non contiene rescue Linux; v15 originale richiede geometria precedente |
| Dati U27 | Preferenze/reti/bond integri dopo POR; Wi-Fi IP/DNS e reconnect Beats, Home silenziosa; dati assenti/corrotti e rollback U25 | Password errata, Dimentica e fault eMMC non indotti live; Italia fissa v1 |
| Display LVDS | 1024x600 RGB565 e barre stabili da POR | Altri profili non qualificati |
| Backlight/U23 | Quattro livelli percepibili; timeout conserva FM, standby sicuro, primo touch consumato e wake senza autoplay | 0/4 appena visibile come previsto. In standby resta luce residua, atteso spegnimento completo. [Misure su R656](linux-6.18/backlight.md). Web/CD/BT non riascoltati su U23 |
| Touch | `edt_ft5x06`, I2C3 0x38, bordi/cinque punti, LVGL bersagli/liste/scroll | Carico integrato rete/audio da qualificare |
| Manopole | Due rotary-encoder nei due versi; volume speaker FM/CD verificato | Copertura completa di tutte le pagine/sorgenti |
| Power/mute | KEY_POWER/KEY_MUTE, press/release; volume/mute FM dalla UI | Arresto in tutte le combinazioni sorgente/servizi |
| LED | PCA9685 I2C3 0x60, canale 0 ed entrambi gli anelli, ripristino OE/registri | Altri canali/colori |
| Arresto U24 | Cleanup, sync, smontaggi e halt; sul candidato 4 novembre anche reconnect Bluetooth pendente e writer Microfono attivo. Il 21 novembre `reboot -f` con app ferma e volumi RO termina `Reboot failed -- System halted`; recupero con POR utente | Con alimentatore collegato, dopo arresto restano 23,62 V su C29, 5 V su R71 e 3,3 V su R80. [Prova al banco](linux-6.18/power.md#stato-corrente-e-prove-di-shutdown). Il 9 dicembre, dopo l’halt di recupero, il pulsante non ha avviato U-Boot. Ripartenza ottenuta con ciclo completo di alimentazione. |

Riferimenti: [sistema/UI e recupero](linux-6.18/application.md),
[display e controlli](linux-6.18/display.md),
[baseline RAM](linux-6.18/README.md).

## Audio e sorgenti

| Periferica/funzione | Risultato live | Limite residuo |
| --- | --- | --- |
| MAX98089 | ALSA playback/capture 48 kHz, mixer speaker e cuffie | Solo route provate; cleanup bias microfono dopo FM/DAB aperto |
| TPA3116D2 | Power/fault/unmute, ascolto e cleanup inverso | Potenza/distorsione strumentale |
| Speaker interni | Toni e FM, CD/Web/DAB nei rispettivi gate | Separazione stereo con sorgente adatta |
| Equalizzatore software | `equalizer-1` offline, nove preset e cinque bande ±6 dB. [Misure PCM](linux-6.18/audio.md#equalizzatore-del-pilota) | Web su speaker interni, calo di livello ed effetto lieve segnalati. Da qualificare sul dispositivo con le altre sorgenti e uscite. |
| Speaker esterni | RL2/J34 sinistro e RL1/J33 destro separati | Coppie UI non automaticamente qualificate |
| Cuffie cablate | Scale L/R e T4B INB1/INB2 udibile | Tre cicli 0x00/0x40 misurati sulla nuova unità. L'utente ha confermato commutazione e ascolto con EQ2. [Cuffie](linux-6.18/headphones.md) |
| Microfoni | Nuova radio scroll7: duale J18+J19 registra WAV stereo 48 kHz di 10 s su p4, sidecar SHA concorde, playback udibile dagli speaker; WAV riascoltato dopo POR con UI reattiva | Bias dopo FM/DAB e lati fisici da verificare |
| FM U10-U12 | Golden FM/speaker; R07: scansione completa 50 frequenze, commit 3/50, Cancel senza commit parziale, reload dopo POR, audio/volume/Stop e stop app RC0 | RDS positivo confermato con `consolidation-2`; altre transizioni da qualificare; cache distinta dalla ricezione, SNR n/d |
| RDS | Riferimento storico 87,6 MHz PI `0x5201`, PS `R1`; su `consolidation-2` nome visibile e sei campioni validi a 98,7 MHz, PI `5241`, PS `VIRGIN` | Il riscontro vale per la sintonia osservata. [Diagnosi FM](linux-6.18/fm.md#diagnosi-offline-del-catalogo-fm-30-novembre-2026) |
| DAB | Radio precedente: 57 servizi e Radio1 udibile. Nelle prove intermedie della seconda unità, `76f8c59d…` aveva enumerazione vuota. Sull’unità corrente con `consolidation-2` l’utente conferma scansione e ascolto | La sessione corrente non misura contatori RF e non ripete tutte le transizioni DAB→FM o Cancel. [Prove](linux-6.18/dab.md) |
| Catalogo Web U14 | 1617 voci Italia/2 Roma, selezione, scroll e stati assente/vuoto/invalido | Roma non esaustiva; elenco non garantisce stream funzionanti |
| Web U15 | Nuova radio scroll7: stream MP3 decodificato 44,1→48 kHz, audio speaker e Stop confermati; `WEB_CLEANUP safe=1 failed=0`, con periodi di buffering; catalogo locale presente | Con `consolidation-2` confermati ascolto e Stop; la voce ufficiale **70 80 90** è da diagnosticare. I risultati non coprono l’intero catalogo |
| Browser e YouTube | Audio speaker confermato. Dopo la prima prova CODA/DRM rallentata, la clip locale con H.264 software, YUYV e ALSA a 10 ms ha raggiunto 14,85 fps. Navigazione su host, p95 tocco-ricezione JPEG da 47,2 a 37,4 ms. Sul candidato p4-181e06c83f3661f0 con correzione in RAM per i service worker YouTube, superato il consenso e avviato mpv da touch. Video musicale pubblico abbastanza fluido e audio in sincrono secondo la conferma utente. [Prove Browser](linux-6.18/application.md#navigazione-browser-e-candidato-per-il-collaudo-sulla-radio) | Navigazione fino al video ancora lenta. Aperti prova di 30 minuti, Stop/Indietro e nuovo ascolto radio. Correzione da integrare nel pacchetto. |
| CD U16/U17 | Ram11l MATSHITA qualificata; nuova unita scroll7 tracce 1/4; candidato Browser/MMC Pioneer: TOC 14, traccia 03 >=180 s, 01/08, pausa/ripresa, Next/Seek, Stop ed Eject riusciti | Prova storica del 23 novembre, L01-L04 in RAM: TOC 10, Play 1, Stop, Espelli, reinserimento e Play 6. Audio confermato. Con `consolidation-2` il drive espelle subito il CD inserito; CD/DVD e transizioni CD→BT restano aperti. [Percorso collaudato](linux-6.18/optical.md) |
| Web/CD->BT U22 | Beats Fit Pro: ascolto, volume/mute/Stop, perdita senza fallback e ripresa; Web anche con link durante Play | Switch CD speaker->BT durante Play non osservato; latenza/errori persistenti aperti; FM->BT richiede PCM T4B |

Riesame offline del 5 novembre: recuperati i sorgenti DAB r9 e dell'app
persistente storica; diagnostica ARM riprodotta byte per byte, otto casi PTY
PASS. Ricostruiti scan, catalogo con Play per indice, UI e percorso analogico;
nessuna nuova qualifica RF. Identita dell'intera UI non ricompilata e hash
storico del player ancora da riconciliare.
[Pipeline dei 57 servizi](linux-6.18/dab.md#ricostruzione-della-pipeline-storica-dei-57-servizi).

Riferimenti: [audio/FM/microfoni](linux-6.18/audio.md),
[DAB](linux-6.18/dab.md), [matrice audio UI](linux-6.18/application.md#matrice-audio).
Le riprese FM e CD da 180 s con manopola destra sono prove separate: non qualificano automaticamente ogni combinazione integrata.

## Rete, storage e camera

**Bluetooth:** intermittenze chiuse sulla conferma utente del 15 ottobre;
il 29 ottobre sono stati confermati snapshot UI, reconnect, Web in cuffia,
perdita/recupero e Stop. Il candidato del 4 novembre aggiunge cancel/reaping
del reconnect durante shutdown. FM/DAB->BT non qualificati da queste prove.

| Periferica | Risultato live | Limite residuo |
| --- | --- | --- |
| Wi-Fi WL1837 | SDIO/wl18xx, WPA2/DHCP/DNS/IP/HTTP; UI U13; salvataggio e autoconnect U27. Il 4 dicembre, recupero dopo il watchdog Wi-Fi e download LAN della diagnostica in RAM con SHA-256 verificato. [Prova LAN](linux-6.18/wifi-network.md#riassociazione-e-trasferimento-lan-del-4-dicembre-2026) | Causa del watchdog aperta. R7 Personal/Enterprise/Open/OWE/legacy verificata offline; nuovi metodi, RF/throughput e POR da collaudare. Captive portal esclusi. [Bundle e gate](linux-6.18/wifi-network.md#candidata-r7-costruita-offline) |
| Bluetooth/BLE | UART3 PIO RTS/CTS 3 Mbit/s, HCI BR/EDR+LE; ram13q A2DP stereo, reconnect, Wi-Fi simultaneo e regressione FM | Solo A2DP Source/Beats Fit Pro; altri profili e RF non qualificati |
| Pairing UI U21 | Discovery, pairing, link, disconnessione/reconnect, perdita, Dimentica e nuova associazione | Cancel/rifiuto durante Pair, secondo bond e helper indisponibile; POR/bond qualificati separatamente in U27 |
| microSD J7 | ExFAT RO, 54 file, WAV/MP3 udibili; R07: seek, Stop, rimozione/reinserimento riferiti dall'utente, preferenze rilette dopo POR | Vecchio item=3 zero-frame non identificato; formato MP3 non attribuito nel log selezionato. Diagnosi prima di L04, app/decoder in F02 |
| Indice/WAV/MP3 U18-U20 | Reader enumerato, indice live da 63 file. Su `local-video-1` MP4 1080p visibile e sincronizzato, Stop confermato | Sui file originali da SD circa 8 fps H.264 e 6 fps HEVC nella sola decodifica. Correzione dello stato di avvio verificata offline. Rimozione video e vecchio zero-frame audio aperti. [MicroSD](linux-6.18/microsd.md#prova-video-al-banco-del-4-dicembre-2026) |
| Lettore J8 | Sul Pioneer DVR-K06 Q609, CD-DA a 10 tracce con Play, controlli ed Espelli confermati nella prima sessione `local-video-1`. DVD-Video sintetico passato in ARM/QEMU | DVD commerciale respinto prima del probe. Nella nuova prova il TOC del CD è stato letto, con Play ed Espelli in errore riferiti dall'utente. Da confrontare lo stesso DVD sul Pioneer collegato al PC. [Lettore ottico](linux-6.18/optical.md#prova-dvd-al-banco-del-4-dicembre-2026) |
| Camera OV5640 | Golden VGA 640x480; candidato Browser/MMC: dieci cicli anteprima/scatto/Galleria/rientro su due boot, record 5..14; riletti dopo POR, 14 record zero corrotti. [Collaudo accettato il 24 novembre](linux-6.18/camera.md#collaudo-live-del-24-novembre-2026): anteprima fluida, tre scene e una prova barre, 24 record zero corrotti | Causa storica SCCB 3503/CSI e Runtime PM non dimostrata risolta in generale; ritorno alla diretta lento (9,41 s dalla prima richiesta di scatto); altre varianti/risoluzioni non qualificate |
| p4 dati | Foto/WAV con SHA e riapertura dopo POR; backup esterno 4 novembre di 77 file, poi delta verificato di 10 file | Non e una prova di resistenza a perdita alimentazione durante commit; quote/fault fisici aperti |
| p10 spazio | Pulizia di 28 versioni, backup verificato, migrazione a 2,5 GiB. Liberi 471466 KiB al preflight del 6 dicembre. Entrambi gli slot avviati con p4/p10 RO. Preferiti, FM e Stop confermati sul rollback; `openssl-pthread-2` installata via OTA sullo slot video | Esiti video ancora aperti. Il boot salvato ora punta allo slot da 2,5 GiB; il rollback della sola app è `openssl-pthread-1`, distinto da quello di sistema. [Migrazione e stato al banco](linux-6.18/application.md#migrazione-p10-da-25-gib-sulla-radio) |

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
| LTC2944 | Misura esterna su R19 dopo arresto: −2 mV a sola batteria, circa 200 mA di scarica con 10 mΩ nominali. [Condizioni di prova](linux-6.18/battery.md) | Scaling, sense resistor e letture live; integrazione batteria rinviata esplicitamente |
| Telit LE910-EU V2 | SIM Fastweb: sei prove DNS/HTTP in 303 s, Web Radio confermata. Dopo POR con candidata completa in RAM: tre prove in 61 s, poi rilascio PPP/modem e traffico verificato su wlan0 | Pagina stabile e stato Connesso confermati sul pannello. Arresto con LTE attivo verificato in RAM (cleanup rete 8690 ms). Sessione LTE accettata. Prove future: perdita/ripresa copertura, standby e durata prolungata. Slot persistente p4-bb4720d565220646 avviato automaticamente e verificato |
| Ethernet | MAC presente, porta/MagJack assenti | Eventuale adattatore USB non qualificato |

Riferimenti: [ora e arresto](linux-6.18/application.md#display-standby-ora-e-arresto),
[LTE](linux-6.18/cellular.md), [hardware](hardware-baseline.md).
Il prossimo lavoro e nella [roadmap](prototype-roadmap.md); U26/U28a non e
piu una milestone futura. Nessun nuovo risultato hardware e attribuito
alla sola riorganizzazione documentale.
## Client connesso del 26 novembre 2026

Il candidato `connected-1` ha superato R07 con 101 test host, due ELF ARM
identici e QEMU. Il banco ARM/Django su HTTPS con CA di staging ha
verificato cataloghi, miniature, ETag/304, firma e riconoscimento 200/204.
La sessione Chromium host ha verificato cookie, CSRF e ritorno alla query
con player simulato. Restano da misurare su radio nome PS e miniatura
alla stessa sintonia, continuità audio durante sync, cattura CD/microSD/Web,
player ufficiale e raggiungibilità HTTPS dalla LAN. Per FM/DAB manca la
prova di PCM riprodotto acquisibile. [Identità e rollback](linux-6.18/application.md)
