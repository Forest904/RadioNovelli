# Lettore ottico CD/DVD

CD provato su C3. Ripetere inserimento ed espulsione, poi DVD dati e video con seek e Stop.

## CD audio dopo l'OTA consolidation-3

Lettura e comandi di riproduzione confermati sul pannello. Per il
riconoscimento la candidata acquisisce il PCM CD a 44,1 kHz prima
dell'attenuazione e dell'equalizzatore, anche quando l'uscita è
Bluetooth. La prova con un brano noto resta da fare.
[Diagnosi del servizio di riconoscimento](application.md#collaudo-audio-di-consolidation-3).


## Espulsione riferita con consolidation-2

Il collaudo del 19 dicembre riporta l'espulsione immediata del CD. La
candidata offline registra `CD_MEDIA_PROBE` per presenza, tipo e
generazione e `CD_EJECT_REQUEST` per il comando esplicito. Ripetere con
un CD audio e un DVD verificati su un secondo lettore, allineando
inserimento, tracce seriali e stato del drive. Le prove precedenti hanno
osservato espulsioni anche con UI inattiva e senza richieste SCSI.
Se il drive espelle ancora senza comandi host, la prova discriminante
resta la misura del ramo J8 durante la presa o il confronto del drive su
un banco indipendente.
[Collaudo consolidation-2](application.md#collaudo-funzionale-di-consolidation-2-sulla-radio-di-sviluppo).

### Sessione seriale del 20 dicembre 2026

Con `consolidation-2` il Pioneer DVR-K06 Q609 era enumerato come
`/dev/sr0`. Il CD noto leggibile è stato espulso dalla Home mentre
`iorequest_cnt` è rimasto a `0x10e`. La UI aveva ancora il descrittore
aperto da una visita precedente, con polling fermo. Aprendo CD/DVD il
contatore ha ripreso a crescere. Il reinserimento è stato respinto e
la traccia ha ripetuto `02/3A/00`, supporto assente, senza TOC né
`CD_EJECT_REQUEST` nella finestra. La sessione individua un rigetto che
può avvenire senza richieste dell'host. Alimentazione e meccanica non
sono state misurate e il DVD non è stato esercitato.

### Ripresa seriale del 20 dicembre: intervallo dopo espulsione

La prova storica del 23 novembre (CID precedente) e quella del 4 dicembre
sulla configurazione video usavano DVD_EN basso e identificazione
anticipata: questi percorsi sono già presenti in consolidation-2. Sulla
radio di sviluppo corrente il riavvio pulito della sola app ha recuperato
la lettura del CD da 11 tracce. La seriale conferma tipo audio dopo
14,613 s, TOC e Play sulle tracce 1, 4 e 11, cleanup sicuro ed espulsione
esplicita. L'utente conferma Pausa, Stop, Skip, Repeat, Random e Stop durante
caricamento. Un reinserimento è riuscito, mentre un tentativo ravvicinato
è stato respinto. Con attesa di almeno 20 s dall'espulsione successive
prove hanno trattenuto e letto lo stesso CD. La causa meccanica precisa
del rigetto non è misurata.

La candidata per il Pioneer Q609 aperto con DVD_EN basso introduce uno
stato di riarmo di 20 s dopo CDROMEJECT riuscito. In questo intervallo
il fd e il livello DVD_EN sono conservati, i probe sono sospesi e la
UI invita ad attendere. Stop e shutdown restano indipendenti dal timer.
Il fixture Pioneer verifica riarmo senza nuove aperture o espulsioni.
Cattura `RADIONOVELLI_BUILD_ROOT/diagnosi-pre-ota-20261220/optical-followup.log`.
Il riconoscimento durante il CD ha restituito «Servizio non disponibile»;
servono stato HTTP e prova candidata.

Il candidato `d60a9961…` è stato avviato da RAM sulla radio. Il riarmo
è stato osservato a 17452,750–17472,755 s e il reinserimento successivo
ha dato TOC 11 e Play. L'utente riferisce anche ritenzione inserendo
prima del termine e lettura dopo l'attesa; ulteriore ciclo verso Home,
reinserimento e Play riusciti. CD audio collaudato dal pannello per
questa sequenza; DVD ancora senza supporto di prova. R07 PASS sullo
snapshot del riarmo (108/108 host, 61/61 R06, ARM e payload riproducibili).

## Prova DVD al banco del 4 dicembre 2026

Con `local-video-1` il Pioneer DVR-K06 Q609 era enumerato su
`/dev/sr0` e il worker lo ha aperto con `DVD_EN=0`, come previsto
per il Pioneer già enumerato. Durante i refresh sono stati registrati
`CD_MEDIA_WAIT status=2 power_retained=1` e campioni SCSI `02/3A/00`
(supporto assente). L'utente ha riferito tre espulsioni immediate
con lo stesso DVD commerciale. La cattura non mostra un comando di
espulsione dell'app prima del CD audio né l'avvio del probe DVD-Video.
Con il CD, la seriale conferma TOC a 10 tracce, Play sulle tracce
1 e 4 e `CD_EJECT ok=1` dopo il comando. L'utente conferma lettura,
controlli ed espulsione su richiesta. Il campionamento non consente
di allineare tutte e tre le prese del DVD a singole risposte SCSI.
La prova successiva confronta un altro DVD-Video noto leggibile con
il disco in prova. Se entrambi vengono respinti, misurare la tensione
su J8 durante la presa e verificare lo stesso Pioneer su un banco
indipendente.
[Slot e geometria](application.md#migrazione-p10-da-25-gib-sulla-radio).

### Nuova prova prima della release OTA

L'utente ha riferito una nuova espulsione del DVD commerciale in meno
di un secondo. La seriale ha osservato due transitori durante i refresh
che sono tornati a sense `02/3A/00`, senza evento `CD_DVD_PROBE` o Eject
dell'app nella finestra. Per il CD il TOC è stato rilevato con 10 tracce,
ma l'utente ha segnalato un errore in riproduzione e mancata espulsione
in questa sessione. L'app era nello stato di rilascio non confermato.
La chiusura del servizio è stata interrotta. Da console sono stati
rilasciati Browser e Camera e smontati microSD, p4 e p10 prima
di `System halted`, con `tainted=0`.

Il kernel espone capacità di lettura DVD per il Pioneer DVR-K06 Q609.
Resta da provare lo stesso disco sullo stesso lettore collegato al PC.
L'utente ha chiesto di riprendere lo sviluppo offline dopo POR.

## Correttivo DVD offline del 3 dicembre 2026

Quando il drive conferma la presenza del DVD, un errore del runtime o
della lettura del titolo conserva il descrittore e il livello di
`DVD_EN`. La pagina offre Rileggi disco ed Espelli e continua a
controllare la presenza del disco. Se l'apertura del drive fallisce,
la pagina mostra «Lettore CD/DVD non disponibile». I log monotoni
distinguono apertura, esito del probe, rilascio dell'alimentazione ed
espulsione richiesta dall'app.

Il contratto host ha verificato `/dev/sr0` assente, runtime mancante,
DVD senza titolo leggibile, rimozione, riapertura, Stop e una sola
espulsione su comando. QEMU ha selezionato e riprodotto il secondo titolo
del DVD PAL sintetico in chiaro e verificato il caricamento di
`libdvdcss` nel probe e nel player.
[Candidato e gate](application.md#correttivo-video-locale-del-3-dicembre-2026).

L'espulsione immediata del film commerciale resta aperta. Nel prossimo
collaudo correlare inserimento fisico, enumerazione USB/SCSI, presenza
di `/dev/sr0`, `DVD_EN` e `CD_EJECT_REQUEST` sulla stessa base
temporale. Sullo stesso avvio confrontare CD audio, DVD-Video in chiaro
e film commerciale. La cattura del 30 novembre qui sotto riguarda
un CD audio.

## Tentativo sulla nuova radio, 30 novembre 2026

Con connected-7, un CD audio inserito dalla pagina CD/DVD e stato espulso e la UI ha mostrato Errore lettura CD. Il log registra CD_OPEN phase=device ok=0 errno=2 dopo la abilitazione del drive; /dev/sr0 non era presente, pur essendo apparso il bridge Initio al boot. Nessun TOC o CD-TEXT. Inventario sysfs successivo: bridge 13fd:151f ancora presente su USB 2-1.1, ma nessun device SCSI ottico; solo il reader microSD compare in /sys/class/scsi_device. Prossimo discriminante: probe/alimentazione del Pioneer sullo stesso avvio, correlando /dev/sr0, DVD_EN, inserimento fisico e richieste SCSI. Cattura firmware/evidence/serial/media-audio-20261130-raw.log.

## Riproduzione locale, candidato offline

Con CD/DVD aperta, una transizione da vano vuoto a CD audio avvia la prima
traccia. Un disco presente all'ingresso nella pagina resta selezionabile
manualmente. La TOC popola subito la lista. Un worker legge poi il blocco
CD-TEXT principale e abbina i titoli ai numeri fisici delle tracce. I titoli
assenti o con codifica multibyte non supportata mantengono il numero. Il
controllo di generazione scarta risposte successive all'espulsione.

Su un disco dati il worker interroga libdvdnav/libdvdread per individuare
una struttura DVD-Video e il titolo più lungo. Il candidato supporta film
non protetti. Inserimento nella pagina e pulsante Riproduci film usano mpv
in fullscreen. Per il collaudo usare un disco con due titoli di durata nota,
ripetere Stop, reinserimento ed espulsione e verificare il ritorno a FM.

## Percorso collaudato sul Pioneer DVR-K06 Q609 (23 novembre 2026)

1. Dopo POR, U-Boot ha avviato temporaneamente
   `/bundles/p4-fac40b728d90e0a2/boot` (L01-L04). Il bridge Initio
   13fd:1140 ha esposto il Pioneer come `/dev/sr0` con DVD_EN basso.
2. A UI ferma, il probe del bundle in `/run/cd-trial/optical-probe.sh`
   ha riconosciuto vendor, modello e revisione da sysfs e conservato il
   livello di DVD_EN. Il gestore di prova ha avviato `/run/cd-trial/radio4g-ui`.
3. Aprire la pagina CD e inserire il disco. Il worker apre il Pioneer
   con DVD_EN basso e conserva il descrittore durante l'attesa. Attendere
   la comparsa delle tracce: in questa prova il riconoscimento audio ha
   richiesto circa 15 s. Avviare Play sull'uscita interna.
4. Premere Stop, poi Espelli. Attendere l'uscita fisica e reinserire lo
   stesso disco. Dopo il nuovo TOC, selezionare una traccia e premere Play.
   La sequenza è riuscita sul disco da 10 tracce.

Il collaudo post-POR del 23 novembre usa il bundle di prova
`firmware/ui-prototype/cd-reinsert-20261123-01/cd-update.tar.gz` in RAM.
COM8 registra il POR, la selezione temporanea di L01-L04, il bridge a
2,87 s e il Pioneer a 3,96 s. Il probe aggiornato ha riconosciuto Q609
e preservato DVD_EN. L'eseguibile del PID 638 ha SHA-256
`b42e48e646bc65abe085e6b964b750093d33a21455196a9e19430233a87fc4bb`.
Cattura in `firmware/evidence/serial/cd-reinsert-20261123-01/`.
Con il disco da 10 tracce la UI ha letto il TOC e avviato la traccia 1
sull'uscita interna. Dopo CD_CLEANUP safe=1, CD_EJECT_REQUEST a 194175 ms
e CD_EJECT ok=1, la seconda identificazione audio ha richiesto 14625 ms.
Nuovo TOC da 10 tracce, Play traccia 6 da LBA 107105 e scrittura PCM di
588 frame. L'utente conferma musica udibile, Avanti, Stop, espulsione e
ritenzione al reinserimento. La presa iniziale e riferita al secondo
tentativo. Un ciclo riuscito su questo disco; la precedente espulsione
spontanea sul disco da 14 tracce resta da spiegare.

## Prova precedente sul disco da 14 tracce

Sul Pioneer DVR-K06 Q609 la candidata in RAM ha letto il TOC a 14 tracce
e riprodotto le tracce 1 e 4 del disco già trattenuto. L'utente ha confermato
audio e Stop. Il collaudo del ciclo Espelli → reinserisci è fallito. Il
lettore ha espulso il CD anche dalla Home appena avviata, con DVD_EN basso
e senza descrittori di sr0 aperti dalla UI. La causa resta aperta.

Alla ripresa, confrontare sullo stesso Pioneer un inserimento riuscito e
uno rifiutato, registrando su una base temporale comune enumerazione del
bridge, transizioni di DVD_EN, presa fisica del disco e richieste USB/SCSI.
La cattura storica del successo mostra già il disco riconosciuto come audio
durante lo stato not-ready. Manca la sequenza USB durante la presa.
Nel sorgente del probe initramfs, il DVR-K06 Q609 gia enumerato conserva
il livello DVD_EN trovato. Questo evita che il probe alteri la condizione
osservata prima del campionamento. Nel worker app, CD_EJECT_REQUEST riporta
il tempo monotono immediatamente prima di CDROMEJECT. Entrambe le modifiche
sono state esercitate nella prova in RAM del 23 novembre.
Un confronto con Oceanus resta possibile se si reperisce una procedura
di avvio temporaneo verificata per questa unità.

## Controllo dello stesso CD sul MATSHITA collegato al PC

Dopo espulsione verificata (D: vuoto), il MATSHITA UJ-85JS FWR7 su Windows
ha caricato un CD da 14 tracce. Il TOC fisico restituito da
IOCTL_CDROM_READ_TOC riporta traccia 1 a LBA 33, traccia 4 a 43025
(entrambi coincidenti con il Pioneer) e lead-out a 243413.
IOCTL_CDROM_RAW_READ ha letto otto settori CD-DA a partire da un secondo
dopo l'inizio delle tracce 1 e 4: 18816 byte ciascuna, SHA-256
`7b650bc61302bb4555ea4c492aec7a2ed8044228d550e18e87952a576bd67b04` e
`48c43d58a056209091ae539185dfcbed673cdfefb580fe230a8975b3e87f006c`.
La precedente lettura PC (10 tracce) riguardava un disco diverso.

La porta USB della radio non e accessibile per una prova incrociata.
Nel binario originale Oceanus il percorso CD chiama `CdioDevice::trayOpen()`
a 0xe984. Il backend `tray_open_linux` chiude il descrittore se aperto,
riapre il dispositivo con flag 0x802 e interroga `CDROM_DRIVE_STATUS`
(ioctl 0x5326 a 0x6922c). Il nome del metodo indica qui una verifica dello
stato. Questo ramo non dimostra che serva un comando motore prima
dell'inserimento. La sequenza viene dal disassemblato, senza una cattura
del firmware originale sul Pioneer.

## Pioneer Q609 gia enumerato con DVD_EN basso

Sul boot temporaneo L01-L04 p4-fac40b728d90e0a2, con kernel, DTB,
initramfs e UI verificati per hash, sono ricomparse espulsioni a DVD_EN
alto. A UI ferma e DVD_EN basso, lo stesso disco e stato preso e trattenuto.
Il Pioneer ha dato 02/04/01, poi disc_status=audio e disc-ok. La lettura
CD-DA ha restituito dati della traccia 1. Questo risultato descrive il
comportamento dell'unita assemblata; la tensione di J8 resta ignota.

Il candidato app `9f8e4a71f01e84059db853f612a5d02c5ca5979c08f70a3413a1f9619efa9e4a`
riconosce vendor, modello e revisione da sysfs e, quando trova DVD_EN gia
basso, apre il Pioneer nello stato osservato. Gli altri modelli seguono
il percorso con DVD_EN alto. Trasferito via LAN e provato in RAM:
CD_DRIVE_OPEN pioneer_q609=1 dvd_en=0, TOC 14, tracce 1 e 4, uscita
interna e CD_CLEANUP safe=1. Musica udibile e Stop confermati dall'utente.
p4/p10 RO e tainted=0. Il lettore era gia carico all'avvio della UI. Espulsione esplicita ok,
poi reinserzione sulla pagina CD espulsa spontaneamente, identificazione
CDS_NO_DISC dopo 4121 ms. Il livello basso da solo non garantisce la ritenzione.
Anche sulla Home dopo il ritorno dalla pagina CD si e verificata espulsione
con fd aperto. Riavviata la sola UI: sulla Home iniziale l'utente osserva
ancora espulsione, DVD_EN basso, nessun fd sr0 della UI, zero CD_ACTION,
contatore SCSI osservato 0x3ce invariato tra gli ultimi due controlli.
La ritenzione resta intermittente anche a livello basso e con UI inattiva.
Ulteriore inserzione isolata sulla Home con espulsione confermata:
LOG SENSE ha elencato le pagine 00, 02, 03, 06, 07, 30. Le letture
delle pagine 02, 03, 06 non hanno fornito parametri decodificati;
i parametri acquisiti di 07 e 30 sono identici prima e dopo l'espulsione.
Il confronto non identifica l'origine del rigetto. Nessun reset dei log.
Il primo avvio di cd-audio-read per diagnostica ha emesso PCM grezzo su
COM8; la cattura seriale contiene quindi un tratto binario.

## Confronto di avvio L01-L04 e Browser sul Pioneer

I due board.dtb coincidono. Dalle IKCONFIG incorporate nelle due zImage
risultano 15 opzioni aggiuntive nella build Browser, relative a video,
DRM, thermal e devcoredump. Le opzioni USB, SCSI e runtime PM confrontate
coincidono. Negli initramfs estratti coincidono byte per byte /init,
boardctl, radio4g-app e optical-probe/cleanup. Entrambi i boot riportano
DVD_EN disabilitato in U-Boot; il bridge risponde gia a circa 2,94 s
(L01-L04) e 3,17 s (Browser).

Nel [foglio 9 dello schema](../../../hardware/10.%20Board/10.4%20rn_board.pdf)
il ramo DVD prende 5V attraverso Q63 e RT1 verso il pin 1 di J8.
DVD_EN comanda Q55 che pilota il gate di Q63; R626 lo riporta alla source.
5V_USB entra nel partitore per VBUS_DET di U13; PRTPWR1 va al test point
TP150. Il readback GPIO conferma il comando, non la tensione sul connettore.
Le linee dati della porta 1 arrivano a J8 tramite L7.

La variante applicativa riproduce i cinque secondi del probe storico tra
readback DVD_EN alto e prima apertura di sr0, interrompibili per cancel e
shutdown; il fd resta aperto durante i refresh. CD_POWER_ENABLE e
CD_DRIVE_OPEN usano il tempo monotono dal boot. La prima osservazione SCSI
del supporto e distinta dall'istante meccanico di inserzione. La precedente
prova con oltre 65 s di abilitazione rende debole l'ipotesi di un semplice
ritardo; qui si controlla anche l'assenza di richieste del worker durante
l'intervallo iniziale. Candidato app f3bb099e, bundle
`firmware/ui-prototype/cd-optical-settle-20261122/cd-app.tar.gz`.

Contratto CD host e ARM/QEMU superati, due build ARM identiche. Prova LAN
in RAM sullo stesso boot Browser: CD_POWER_ENABLE a 2144401 ms,
CD_DRIVE_OPEN a 2149422 ms (5021 ms). Espulsione riferita; nei refresh
si osservano CDS_NO_DISC dopo 2030, 4161 e 2042 ms, intervallati da
02/3A/00. Non si puo attribuire ciascun transitorio a un movimento fisico
distinto. Nessun TOC. p4/p10 RO, tainted=0. Il ritardo iniziale da solo
non recupera l'inserzione in questa sessione.

## Identificazione anticipata sullo slot Browser del 22 novembre

Il 21 novembre il monitor del Pioneer riporta al campione 8 TUR
02/04/01, drive_status=3 e disc_status=audio. Il campione successivo
inizia 19,76 s dopo con TUR GOOD. Per verificare questa ipotesi il
worker richiede CDROM_DISC_STATUS una sola volta per episodio continuo
di CDS_DRIVE_NOT_READY sullo stesso fd. Registra CD_EARLY_IDENTIFY,
ricontrolla Stop e stato del drive prima del normale percorso TOC.
Il tipo restituito dalla richiesta anticipata non autorizza il playback.

Test CD host e ARM/QEMU superati, due build ARM identiche. Bundle
`firmware/ui-prototype/cd-early-id-20261122/cd-app.tar.gz` trasferito
via LAN e verificato in RAM. Il gestore ha installato soltanto la UI
nello slot Browser `p4-181e06c83f3661f0`, current
`96f0c004c2fe64ee39e4defaab1ee094240a1f4025a29ffe1db5e7952274a182`,
previous `43c58ca105515a69630782f9a7cdcb79fcf1ab155e305ccf06b16ef258393319`.
Riletti entrambi i binari. p4/p10 RO, poi smontate; System halted.
La selezione persistente R07 e invariata. Cattura COM8 nella sessione
`cd-insertion-20261122-01`.

Dopo POR confermato da U-Boot, avvio temporaneo nello slot Browser e
SHA del processo 276 uguale a current. Primo inserimento: l'utente
conferma espulsione. Un solo CD_EARLY_IDENTIFY, type=1 (CDS_NO_DISC),
errno=0, elapsed_ms=4132. Poi drive_status=2, TUR 02/3A/00,
alimentazione mantenuta, nessun Eject o TOC. DVD_EN alto, p4/p10 RO,
tainted=0. Il ramo anticipato e stato eseguito ma non ha reso leggibile
il disco in questa prova; ieri il tipo era audio (100).

## Candidato app in RAM del 22 novembre 2026

Sul candidato Browser in esecuzione, la UI precedente registrava refresh
con comando 9, stato 2 e alimentazione mantenuta. Il worker legge prima
lo stato del drive e poi il tipo del disco. In Linux 6.18.52
`cdrom_count_tracks` legge il TOC per classificare il supporto:
se nel frattempo riceve ENOMEDIUM, `CDROM_DISC_STATUS` restituisce
`CDS_NO_DISC`. Il worker trattava questa risposta come errore terminale,
chiudeva il descrittore e abbassava DVD_EN. Il test offline riproduce
la transizione; la sua presenza durante una delle espulsioni riferite
resta da verificare.

Nel refresh, il candidato conserva fd e alimentazione su questa risposta,
pubblica disco assente e lascia che il polling visibile riprovi.
Sul distinto percorso `CDS_TRAY_OPEN` registra un TEST UNIT READY
read-only sullo stesso fd, con timestamp monotono, stato trasporto e sense
grezzo. Il campione segue il drive status ed e una seconda osservazione.
L'Eject esplicito resta il comando 8. Confrontare prima inserzione e
reinserimento sullo stesso disco, correlando osservazione fisica,
`CD_TRAY_SAMPLE`, alimentazione, TOC, Play e Stop.
Contratto CD host e ARM/QEMU superato. Trasferito in /run e avviato sopra
il boot temporaneo Browser p4-181e06c83f3661f0. SHA-256 verificato
sull'eseguibile del PID proprietario:
`b3b7c5bed59e7b9e1c5bd9c045d763f161e41fce9100de374f9b4a418a174693`.
Il gestore in RAM conserva verifiche di compatibilita e supervisione;
per tornare alla UI del bundle usare `/run/cd-trial/app stop`, quindi
`radio4g-app start` dopo cleanup confermato. Al riavvio Wi-Fi il kernel
ha registrato un breve remount p10 RW seguito da RO. Cattura COM8:
`firmware/evidence/serial/cd-insertion-20261122-01/`.

Prima inserzione con il candidato in RAM: espulsione fisica confermata
dall'utente. Nei campioni si vedono refresh (9), sense 02/3A/00, DVD_EN
alto e nessun TOC o Eject. Il ramo corretto non compare nella cattura.
Il campionamento tipico di tre secondi puo perdere un transitorio.
Per la prova di isolamento la UI e stata arrestata con cleanup, DVD_EN
riattivato, 5V_USB e DVD_EN letti alti. L'utente ha poi precisato che aveva inserito il CD prima del ritorno
della UI e che anche in quel momento il disco era stato espulso. Manca
un timestamp dell'inserzione per allinearlo al successivo DVD off/on. Il livello GPIO
misura il comando; la tensione a J8 durante il caricamento resta da misurare.

A UI avviata il GPIO DVD_EN era basso, il comando boardctl lo ha portato
alto con 5V_USB gia alto. Il Pioneer Q609 sul bridge Initio 13fd:1140
rispondeva su sr0, USB runtime active con control=on. Durante un'altra
inserzione l'utente ha visto il disco entrare completamente e poi uscire.
Un monitor in RAM ha inviato TEST UNIT READY ogni 200 ms circa sullo stesso
fd e una INQUIRY iniziale. Il campione 111 (21980755 ms) passa da
02/3A/00 a 02/04/01, il 128 (21984325 ms) torna a 02/3A/00.
In quella finestra il drive tenta l'inizializzazione per circa 3,57 s;
nessun TUR GOOD. Il primo CD_TRAY_SAMPLE della UI in questa prova arriva
dopo, a 21984474 ms. Non risultano Eject o reset USB durante la finestra.
Anche il secondo CD viene espulso: campioni 326 e 344, stessa transizione
in 3,78 s. Prova isolata con il secondo CD: UI arrestata con cleanup
confermato, monitor TUR terminato, DVD_EN e 5V_USB alti. L'utente osserva
di nuovo l'espulsione. Il contatore SCSI di sr0 (iorequest_cnt) resta
0x406 da uptime 22056,70 a 22074,09 s: zero richieste host nella finestra.
USB runtime active, nessun nuovo reset/disconnect osservato e tainted=0.
Questa espulsione avviene senza comandi SCSI dell'app o della sonda.
Resta da distinguere un problema di alimentazione sotto carico da un limite
interno del drive o del gruppo di caricamento. Prossima misura discriminante:
tensione sul ramo J8 durante presa e avvio disco, oppure prova incrociata
dello stesso lettore con alimentazione compatibile indipendente.

## Collaudo sul candidato L01-L04 del 21 novembre 2026

Sul boot temporaneo `p4-fac40b728d90e0a2`, prima inserzione CD audio
espulsa fisicamente prima del TOC secondo l'utente. La UI ha ripetuto
`CD_TOC_FAILED phase=drive_status status=2 errno=0` mantenendo il lettore
alimentato; il codice 2 da solo non identifica la causa dell'espulsione.
Una sonda RAM read-only `optical-control monitor` durante la seconda
inserzione ha visto sense `02/3A/00` senza disco, poi `02/04/01`
(inizializzazione in corso), infine TUR buono e `disc-ok`, tipo audio,
stabile fino al campione 19. Il disco e rimasto dentro; la UI ha letto
TOC 14, riprodotto audio udibile (log `CD_PLAY track=11`) e Stop con
`CD_CLEANUP safe=1`. Dopo Stop p4/p10 RO, `tainted=0`.
Il percorso CD e intermittente prima del TOC; la seconda riuscita non
chiude la prima espulsione. Restano causa fisica/USB/SCSI e ripetibilita.

## Ricorrenza live del 21 novembre 2026

Boot persistente R07, app `c5c717e2...`, Pioneer riconosciuto come `/dev/sr0`.
L'utente riferisce espulsione del CD. La prova dalla UI non raggiunge il TOC:
`CD_TOC_FAILED phase=drive_status status=2 errno=0` ripetuto, seguito da
`CD_MEDIA_WAIT status=2 power_retained=1`. La causa della mancata ritenzione
fisica resta aperta; `status=2` non la dimostra da solo. p4/p10 RO e
`tainted=0` al controllo. Cattura in
`firmware/evidence/serial/feature-live-20261121-01/`.

## Live Browser/MMC del 3 novembre 2026

Sul boot temporaneo `p4-2437d4cf858088d6` l'app era ferma durante la
diagnostica autonoma. Un solo boardctl, `DVD_EN` alto e Pioneer DVR-K06 su
`/dev/sr0` verificati. TUR ha dato sense `02/3A/00` e Linux
`drive_status=2`; INQUIRY valido. Il monitor ha raccolto 20 campioni uguali,
ma **il CD non era ancora stato inserito**, quindi non misura la transizione
fisica e non prova un'espulsione. Dopo DVD off e avvio app, il polling ha
conservato alimentazione/fd in `CD_MEDIA_WAIT` (status 2 poi 3); il disco
inserito dalla UI ha dato TOC 14. Traccia 03 per almeno 180 s senza Seek,
audio continuo confermato dall'utente; 01/08, Pausa/Riprendi, Next/Seek,
Stop ed Eject riusciti, senza espulsione spontanea riferita. Log: primi
`CD_READ_SLOW` 741/80 ms e `CD_WRITE_SLOW` 28 ms, poi nessun errore rilevato.
PASS mirato su questa sessione, senza attribuire la causa del precedente
not-ready. [Cattura e stato generale](application.md#correttivo-browsermmc-del-3-novembre-2026-offline).

## Diagnosi offline dopo il live del 3 novembre 2026

Pioneer DVR-K06 Q609, stessa app CD buffer `62d79ae7...`: il 30 ottobre
TOC 14 e tracce 01/08 riusciti; il 3 novembre FAIL prima del TOC, anche dopo
Eject/reinserimento. Non e una prova contro buffer, lettura CD-DA o PCM:
quei livelli non sono stati raggiunti. La prova lunga MATSHITA ram11l non
qualifica il Pioneer; scroll7 ha ascolti 1/4 ma non traccia 03/180 s.

Il sorgente Linux conservato `drivers/scsi/sr_ioctl.c:sr_drive_status`
restituisce `CDS_TRAY_OPEN` anche per initialization-required e come fallback
SCSI: `status=2` non dimostra da solo un'espulsione fisica. La cattura del
3 novembre non contiene autosense durante il difetto; causa iniziale aperta.
Il polling app conserva fd/power per absent/tray-open, ma dopo 10 s di
`CDS_DRIVE_NOT_READY` pubblicava errore e spegneva DVD. Il log mostra
`status=3` seguito da DVD power 0/1: questa gestione del transitorio e un
difetto dimostrato, non prova della causa meccanica/RF/USB sottostante.

Correzione: conservare fd e alimentazione anche dopo la deadline not-ready,
snapshot `CD_WAITING`, messaggio di attesa e refresh della pagina visibile
secondo la cadenza esistente. Nessun TOC/Play anticipato; errori ioctl/TOC e
Stop/cancel conservano cleanup. Test discriminante contro il worker del
30 ottobre, EIO/eject e regressione audio. Batch otto settori, fallback,
PCM 16 periodi, formato/route/attenuazione restano invariati.

`optical-control monitor /dev/sr0` e una diagnostica **esplicita**, con
ownership esclusiva e alimentazione gia stabile: 20 campioni TUR, primo
INQUIRY, timestamp monotono, autosense grezzo e decodifica fixed/descriptor,
poi stato Linux. Un fd, nessun load/eject/power implicito; timeout comando
5 s e intervallo 1 s. Exit nonzero conserva anche un errore iniziale seguito
da GOOD. Host e ARM/QEMU simulano tutte le chiamate senza aprire hardware.
L'ascolto traccia 03 >=180 s e acquisito sopra. Per una ricorrenza del difetto, correlare inserimento con TUR/sense e tempi CDDA/PCM; confronto a disco/traccia/durata uguali, senza dedurre espulsione dal solo status=2.
[Candidato e gate](application.md#correttivo-browsermmc-del-3-novembre-2026-offline).

## App CD buffer live, 30 ottobre 2026

Nuova app `62d79ae7...` sul boot correttivo temporaneo: Pioneer DVR-K06
Q609, CD audio trattenuto, TOC 14 tracce. La lettura in batch di otto
settori e il PCM con 16 periodi hanno dato `CD_PLAY` sulle tracce 01 e 08;
l'utente conferma musica continua e corretta, anche dopo quattro Seek avanti,
Next e Pausa/Riprendi. Stop: `CD_CLEANUP safe=1`, audio sicuro e disco
trattenuto. L'utente ha poi avviato esplicitamente FM, e tornato su CD e
premuto Eject: `CD_EJECT ok=1`, seguito da polling a disco assente. Nessuna
espulsione non comandata in questo boot. Nessun `CD_READ_FAILED`, retry o
`CD_WRITE_SLOW`; dopo lo spin-up iniziale, letture lente fino a 247 ms sono
state assorbite senza interruzione udita. **PASS mirato**, non qualifica la
traccia 03 che nel boot precedente era intermittente, ne un playback lungo
senza Seek. Prossima prova: stessa traccia 03 e disco per almeno 180 s,
registrando tempi CDDA/PCM e ascolto. [Sessione e rollback](application.md#app-cd-buffer-live-30-ottobre-2026).

<a id="correttivo-r07-live-30-ottobre-2026"></a>
<a id="correttivo-offline-successivo-al-live-r07"></a>
<a id="prototype-1-r07-live-29-ottobre-2026"></a>
<a id="stato-corrente-e-regressione"></a>
## Regressioni precedenti e limiti

Il 29 ottobre il CD fu espulso prima del TOC (`drive_status=2`); il 30 ottobre
si osservarono not-ready e audio intermittente. Non erano prove contro il
percorso MATSHITA ram11l, ne attribuivano la causa al decoder. Il polling
che spegneva DVD a ogni TOC assente e quello che spegneva dopo 10 s not-ready
sono difetti software corretti e riprodotti offline; la causa iniziale del
Pioneer resta distinta. L'ascolto continuo del 3 novembre non prova che
ogni drive/disco o una transizione non osservata sia qualificata.

Scroll7 aveva gia verificato TOC 14, tracce 1/4, cambio traccia ed Eject;
il candidato aggiunge il risultato lungo sopra. Stop, errori ioctl/TOC ed
Eject indipendente conservano cleanup. Nessun load/eject implicito nella
diagnostica. Catture: `r07-prototype1-live-20261029/`,
`r07-corrective-live-20261030-*` sotto `firmware/evidence/serial/`.
DVD dati/video e masterizzazione non qualificati; F09 pianifica i primi due.
Non riprendere il byte-swap errato ram11k: usare il contratto congelato sotto.

## Stato qualificato lettore ottico

Il percorso CD audio del lettore interno e verificato live da cold boot RAM:

```text
J8 -> USB2514B U13 downstream 1 -> bridge Initio 13fd:1140
   -> MATSHITA DVD-RAM UJ-85JS FWR7 -> /dev/sr0
   -> CDROMREADAUDIO S16_LE 44,1 kHz stereo
   -> TinyALSA card 0/device 0 -> MAX98089
   -> TPA3116D2 -> speaker interni L/R
```

Sono verificati enumerazione, identita USB/SCSI, inserimento del CD, stato
media, TOC, lettura dei settori CD-DA, espulsione software, reinserimento,
estrazione WAV sul PC e riproduzione riconoscibile su entrambi gli speaker.
Il cleanup finale ha spento drive e audio, fermato entrambi i controller USB e
chiuso con nessun mount eMMC e `tainted=0`.

`DVD-RAM` e le capability MMC identificano l'unita come lettore/masterizzatore,
ma non sostituiscono una prova funzionale: lettura DVD dati, scrittura CD/DVD e
DVD-Video restano non verificate.

## Identita e autorita delle fonti

Tenere distinti i quattro livelli:

- progetto elettrico: i.MX6 USB HOST -> U13 -> downstream 1 -> J8;
- componente previsto dalla BOM: `CyberNova rwDVD-drive`, unita CD-RW/DVD-RW
  slim slot-loading USB; non e un modello commerciale univoco;
- unita osservata: bridge USB `13fd:1140`, manufacturer `Initio`, product
  `UJ-85JS FWR708/01/06FWR7`, seriale non discriminante
  `0000000000000000`;
- target SCSI/MMC osservato: `MATSHITA DVD-RAM UJ-85JS`, revisione `FWR7`.

I nodi osservati sono `/dev/sr0` e un nodo generic SCSI. Il numero `sgN` non e
stabile: con il card reader enumerato prima, l'ottico e `/dev/sg1` e il card
reader `/dev/sg0`. L'implementazione deve individuare il drive da `/dev/sr0`,
sysfs e identita USB/SCSI, non assumere `/dev/sg0`.

Il daemon originale `oceanus` cita `/dev/block/sr0`, libcdio e comandi Linux
CD-ROM/MMC, ma non contiene VID/PID o un'identita del drive. E una descrizione
firmware storica, non prova dell'unita osservata.

## Contratto hardware e Device Tree

La sequenza che rende visibili i due hub USB2514B e:

1. `GPIO4_IO28`/`1V8_EN` alto: abilita il TPS62260 e la rail core/PLL `1V8`
   condivisa da U13 e U19;
2. attendere la stabilizzazione della rail;
3. rilasciare RESET_N U13 su `GPIO6_IO08` e RESET_N U19 su `GPIO5_IO08`;
4. abilitare i controller ChipIdea/EHCI;
5. mantenere `GPIO2_IO06`/`DVD_EN` basso fino al probe esplicito del drive;
6. portare `DVD_EN` alto per alimentare il ramo J8.

`GPIO1_IO28` controlla la rail comune `5V_USB`. Il DT validato modella `1V8`
come regolatore fixed e i due RESET_N come supply dei controller, con dipendenza
dalla rail `1V8`. I mux rescue di `USB_OTG_ID`, `USB_OTG_PWR`, RESET_N e
`DVD_EN` sono preservati. Il kernel contiene USB host/storage, SCSI CD-ROM/SG,
ISO9660 e UDF built-in; non serve un driver vendor.

Restano invariati gli obblighi della golden baseline: UART5/T4B in PIO senza
`dmas`/`dma-names`, `CONFIG_COMPAT_32BIT_TIME=y`, patch TinyALSA `SYNC_PTR` e
nessuna attivazione automatica di radio o amplificatore.

## Contratto CD-DA congelato

- `CDROMREADAUDIO` legge settori da 2352 byte;
- il flusso CD-DA e signed 16-bit little-endian, stereo, 44.100 Hz;
- non scambiare le coppie di byte: il byte-swap di ram11k produceva statico
  forte e nessuna musica riconoscibile;
- scrivere 588 frame stereo per settore direttamente con `pcm_writei()` su
  card 0/device 0, formato `PCM_FORMAT_S16_LE`;
- verificare numero esatto di frame e durata reale; non usare `tinyplay` per
  questo percorso, perche nella build provata terminava con zero scritture;
- per la prova qualificata speaker usare route DAC L/R, speaker interni con
  relay L/R a zero, volume MAX98089 `6/31` e attenuazione digitale di 12 dB;
- sequenza amplificatore: volume/route controllati -> power -> 2 s -> fault
  rilasciato -> 1 s -> unmute; cleanup nell'ordine inverso tramite trap.

Il volume 6/31 e l'attenuazione di 12 dB sono il profilo sicuro verificato per
il CD. Non modificano la baseline generale FM/audio, che mantiene i propri
livelli qualificati.

## Artefatto live ram11l

Directory locale esclusa da Git:
`firmware/ram-test-6.18/artifacts-ram11l-optical-safe-cdda/`.

| Artefatto | Byte | Dimensione bootz | CRC32 U-Boot | SHA-256 |
| --- | ---: | --- | --- | --- |
| zImage | 4.225.752 | `0x00407ad8` | `d3c968e3` | `ed3f172bf80b14ca72bd7fcaa258401b041abd782b473473347f707097ab9f94` |
| initramfs | 5.930.569 | `0x005a7e49` | `47540792` | `be88c6ca0b59ff832319eba9cb928b5d98a8774e9148f04f86b8d09910363be3` |
| DTB | 37.463 | `0x00009257` | `6cd8161d` | `60b7ca187993d73a4390cb6ac9ec925baa54d4cedf7a962a2a539f972115feee` |
| kernel config | 88.902 | - | `1c84c156` | `ba861756624b483f5e24f798615cef4905116c91d9bc8d1aade3343d06ab49ba` |

Boot verificato:

```text
setenv bootargs 'console=ttymxc3,115200n8 earlycon rdinit=/init'
bootz 0x12000000 0x12c00000:0x005a7e49 0x18000000
```

## Evidenza live del 24 settembre 2026

Da `POR`, dopo i tre CRC corretti:

- entrambi gli hub `0424:2514` enumerano con quattro porte;
- il bridge su J8 e `13fd:1140`, il target e `MATSHITA DVD-RAM UJ-85JS FWR7`;
- il CD inserito e riportato `disc-ok` e `audio`; nessuna eMMC e montata;
- Test 1: due secondi della traccia 2 sono stati estratti in un WAV stereo
  44,1 kHz/S16_LE da 352.844 byte, SHA-256
  `e9ee9170f880f3c638a38dee42bdcd598c2c97d626a57edd870e996b619668e5`;
  entrambi i canali contengono segnale e l'utente ha riconosciuto la musica sul
  PC, senza statico;
- Test 2: route CD -> TinyALSA -> MAX98089 verificata con amplificatore spento;
  il retry a disco in rotazione ha scritto 225 settori in 3,027 s;
- Test 3: 750 settori della traccia 2 sono stati riprodotti in 10,027 s con
  volume 6/31 e attenuazione di 12 dB; l'utente ha confermato musica corretta da
  entrambi gli speaker interni;
- dopo il trap: Speaker Volume 0/0, switch e route Off, nessun processo audio,
  nessun mount e `tainted=0`;
- cleanup modulo: `DVD_EN=0`, `5V_USB=0`, rail `1V8` e RESET_N U13/U19
  disabilitati, controller rimossi, `usb_devices=0`, `tainted=0`.

Il primo Test 2 aveva scritto tutti i frame ma misurato 6,547 s includendo lo
spin-up del disco; ha fallito chiuso, senza creare il gate e senza accendere
l'amplificatore. Il sorgente successivo alla prova prelegge un settore prima di
cronometrare il PCM. Durante il primo export seriale, il messaggio kernel
`random: crng init done` si e inserito nel Base64: il file PC e stato accettato
solo dopo verifica byte/SHA-256. Il sorgente successivo abbassa temporaneamente
il console loglevel durante il payload. Queste due correzioni riguardano il
harness e richiedono una normale regressione al prossimo cold boot; non cambiano
i byte PCM, il routing o il profilo audio qualificato live.

## Procedura minima ripetibile

Con cattura COM8 attiva e amplificatore inizialmente spento:

1. verificare POR, CRC, boot RAM, hub, identita, `/dev/sr0`, media e
   `tainted=0` con `optical-probe.sh`;
2. esportare una clip con `cd-audio-export.sh`/operazione host `capture-cdda` e
   approvarla con `cd-audio-approve.sh` solo dopo ascolto sul PC;
3. eseguire `cd-audio-dry-run.sh /dev/sr0 2 3`; l'amplificatore deve restare
   power-off/fault-safe/muted e il marker nasce soltanto su successo;
4. eseguire `cd-audio-play.sh /dev/sr0 2 10`; il tool impone volume 6/31,
   attenuazione di 12 dB, massimo 20 secondi e cleanup automatico;
5. verificare mixer a zero, nessun processo residuo, nessun mount e
   `tainted=0`;
6. chiudere con `optical-cleanup.sh` e richiedere `usb_devices=0`, rail/reset
   disabilitati e `tainted=0`.

I marker sotto `/run` sono effimeri e impediscono il playback se export host,
approvazione d'ascolto o dry-run non sono riusciti nella stessa sessione.

## Ripresa CD e manopola

Il 29 settembre 2026, nello stesso boot RAM della
[ripresa FM](fm.md#riprese-fm-e-controllo-volume),
il drive collegato e stato identificato come Initio `13fd:1140` e MATSHITA
UJ-85JS su `/dev/sr0`; il disco inserito era CD audio. La traccia 2 ha superato
il controllo TOC per 180 s. L'export di 2 s su PC ha SHA-256
`e9ee9170f880f3c638a38dee42bdcd598c2c97d626a57edd870e996b619668e5`,
identico alla clip riconosciuta all'ascolto nel collaudo precedente. Dry-run da
225 settori in 2,967 s con amplificatore spento; 750 settori in 9,977 s sono
stati uditi su entrambi gli speaker a 6/31. L'utente ha scelto 12/31 dopo
brevi prove a 9/31 e 12/31, mantenendo attenuazione PCM di 12 dB.

La ripresa CD da 180 s a 12/31 ha scritto 13.500 settori in 179,984 s,
`CD_VIDEO_180_RC=0`; l'utente ha confermato musica corretta. Dopo cleanup e
rebind controllato dei due controller USB, un secondo export identico e un
dry-run hanno preceduto il test manopola CD. Per 45 s la traccia 2 e stata
riprodotta con volume iniziale 12/31: la manopola ha regolato 12 -> 1 -> 31
-> 7, con durata PCM 44,978 s, esito 0 e nessuna distorsione percepita
dall'utente anche al massimo. Il cleanup finale: volume 0/0, amp spento,
`DVD_EN=0`, `5V_USB=0`, `usb_devices=0`, nessun mount eMMC, `tainted=0`.

Il percorso mantenuto usa `cd-audio-play.sh /dev/sr0 2 10 12` per una clip
breve, oppure `KNOB_BIN=speaker-knob cd-audio-play.sh /dev/sr0 2 45 12` per
la prova interattiva; 180 s sono ammessi dopo il gate export/approvazione e
dry-run della stessa sessione. Il quarto argomento imposta il volume iniziale,
mentre la manopola lo cambia in entrambe le direzioni entro 0..31.
La candidata integrata `artifacts-ram11l-video-knob` e descritta nel documento
FM: i sorgenti e il controllo live in `/tmp` sono verificati, il boot del nuovo
initramfs integrato resta da ripetere.

Il candidato di sviluppo DVD CSS integra libdvdcss 1.6.0 nel runtime ARM in sola lettura con cache delle chiavi disabilitata. QEMU verifica il caricamento della libreria durante la selezione del titolo e la riproduzione, la durata del secondo titolo del DVD PAL sintetico e il caso della libreria mancante. Restano da provare un film con CSS sul lettore J8, Stop ed espulsione durante l'apertura, reinserimento e autoplay.

## Strumenti e catture del banco CD

Nel test del 18 ottobre lo stato 7 senza TOC impediva Eject dopo la
chiusura del descrittore. [Repair5](application.md#bundle-integrato-repair5-offline)
riapriva il drive indipendentemente dal TOC. Su scroll7 sono poi riusciti
TOC a 14 tracce, Play ed espulsione fisica. Per il caso di attesa MMC vedere
la [diagnosi di novembre](#diagnosi-offline-dopo-il-live-del-3-novembre-2026).

In `tools/ram-test-6.18/storage-media/`:

- `optical-control.c`: status, eject e close MMC;
- `optical-probe.sh`: identita e topologia read-only;
- `cd-audio-extract.c` e `cd-audio-export.sh`: WAV RAM e trasporto seriale;
- `cd-audio-approve.sh`: gate umano dopo ascolto PC;
- `cd-audio-pcm.c`: lettura CD-DA e scrittura TinyALSA diretta;
- `cd-audio-dry-run.sh`: route con amplificatore spento;
- `cd-audio-play.sh`: playback speaker fail-closed;
- `dvd-read-test.sh`: lettura DVD dati ISO9660/UDF, read-only;
- `optical-cleanup.sh`: stato sicuro completo.

- `firmware/evidence/serial/2026-09-23T-module4-ram11j-optical-1v8/`:
  enumerazione J8, inserimento/eject/reinserimento e lettura CD-DA;
- `firmware/evidence/serial/2026-09-24T-module4-ram11k-optical-direct-pcm-resume/`:
  byte-swap errato e statico forte, chiuso con power-cycle manuale;
- `firmware/evidence/serial/2026-09-24T-module4-ram11l-optical-safe-cdda-coldboot/`:
  cold boot, WAV, tre gate, playback su entrambi gli speaker e cleanup; include
  `MANIFEST.sha256` e il WAV verificato.
