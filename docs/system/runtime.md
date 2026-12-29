# Runtime video e multimediale

Oggi il browser diretto richiede l'immagine di banco e il runtime mpv
ordinario. La [guida app](../../app/README.md#video-e-banco-wayland)
descrive builder, permessi, hash e test host. Il [registro](../updates/releases.md)
distingue l'app distribuita dall'immagine di prova.

## RT-01 · Confronto YouTube JPEG e Wayland

1. Offline verificare l'abbinamento fra ELF e SquashFS del banco tramite
   [dimensioni e SHA-256](../research/linux-6.18/application.md#video-core-1--candidata-offline).
   Ripetere il test host diretto e i casi immagine assente o rifiutata.
2. Al banco autorizzato identificare unità, slot, build e runtime. Mantenere
   eMMC senza scritture. Confrontare avvii separati della stessa app senza
   immagine e con immagine fidata in RAM a `/run/radio4g-youtube.squashfs`.
   Verificare dai log JPEG nel primo caso e Chromium Ozone su Weston nel
   secondo. Controllare che il percorso diretto eviti lo screencast.
3. Ripetere almeno tre coppie alternando l'ordine, a parità di video,
   durata, risoluzione effettiva, rete, stato della cache e volume.
   Registrare per prova tempo da Play al primo fotogramma, pause di rete,
   frame presentati/persi se osservabili, fluidità, sincronismo audio/video,
   CPU, memoria e risposta al touch. Segnalare misure mancanti e ripetere
   confronti falsati da buffering o qualità adattiva.
4. Da FM entrare in ricerca, Play, Back, nuovo Play, Stop, ritorno a LVGL,
   ripresa FM volontaria. Controllare display, touch, audio, processi e
   memoria dopo ogni ciclo. Con blocco del display o uscita 125 raccogliere
   evidenze e interrompere. Nessuna commutazione a caldo dopo errore KMS.
5. Confrontare valori mediani e casi peggiori dei due percorsi. Promuovere
   solo se la riproduzione è fluida e sincronizzata, il vantaggio è ripetibile
   e non emergono regressioni di controllo o rilascio. Se i risultati sono
   incerti mantenere JPEG e identificare il collo di bottiglia per RT-02.
   Registrare prove e limiti qui e aggiornare la [qualifica](../qualification.md).

### Preparazione offline per dev-03

Coppia `video-core-1` verificata sul PC contro il manifesto di banco e
il registro release. ELF di 9.043.436 byte e SquashFS di 261.873.664 byte,
entrambi con [SHA-256 atteso](../research/linux-6.18/application.md#video-core-1--candidata-offline).
Su Ubuntu 24.04, Chromium e simulatore del gate hanno superato le prove
JPEG e Wayland con pagina locale. Il bridge ha completato due cicli Play
e clear per percorso. Con Weston headless il simulatore ha confermato
FM, Play, Back, rilascio audio e display e Stop senza screencast.

Su host con fakeroot, `youtube_runtime_open` ha accettato la copia valida
e restituito -1 con file assente, scrivibile dal gruppo, con secondo link,
dimensione errata o digest errato. In questi casi l'app mantiene JPEG.
Resta da verificare la selezione a ogni avvio sul pannello ARM.

### dev-03 · Primo avvio di banco

Avvio rescue con argomenti temporanei, p10 `ro,noload` ed eMMC protetta
in lettura a livello di blocco prima dell'avvio dell'app. Confermati lo
slot `p4-c83dc08d2a0bc106`, il SHA-256 dell'ELF installato `video-core-1`
e il runtime ordinario con mpv. L'utente ha sentito FM dopo la scansione
e stava cercando in YouTube quando l'operatore ha fermato l'app via seriale.

La copia in RAM si è arrestata due volte con Wi-Fi associato e ping perso.
La riassociazione ha sbloccato il primo trasferimento. Al secondo stallo
la copia parziale era di 114.544.040 byte. Prova interrotta prima di Play.
Lo Stop dell'app ha confermato browser, worker audio e rete. La transazione
preferenze ha restituito `error=4 phase=0` con storage protetto, quindi
`UI_STORAGE_CLEANUP confirmed=0` e lock trattenuto. Il supervisore ha
segnalato rilascio incerto. Verificati GPIO audio sicuri, browser idle,
rilascio runtime, p10 smontata, zero scritture eMMC, `tainted=0` e
`System halted` da console rescue.

Al successivo avvio ordinario il contatore eMMC è passato da 0 a 21
scritture per 288 settori fra la prima lettura e la protezione del dispositivo.
Origine delle scritture da determinare. Confermati disco e p10 protetti
in seguito. Nuovo stallo a 41.773.376 byte con RSSI −49 dBm e perdita del
ping verso il PC. L'avvio ordinario non soddisfa il vincolo del banco RAM.
Alla riconnessione manuale l'utente ha osservato l'avviso di salvataggio
rete fallito. Il log riporta `WIFI_PERSIST committed=0` con blocco RO,
indirizzo DHCP e ping al PC riuscito. Alla ripresa per blocchi di 4 MiB
la copia si è fermata a 50.189.496 byte. Il supplicant riportava
`COMPLETED` e RSSI −50 dBm mentre PC e gateway perdevano il ping.

### dev-03 · YouTube JPEG sul pannello

Ripresa a 50.189.496 byte con invii da 7 KiB ogni 11 ms entro richieste
da 4 MiB. Copia in RAM completata a 261.873.664 byte, SHA-256 conforme
al manifesto sul PC e sulla radio. Il file è rimasto con suffisso `.part`
per tutta la prova JPEG. Il contatore eMMC è rimasto a 21 scritture per
288 settori durante la copia e le osservazioni del player.

L'utente ha confermato FM udibile e interruzione audio alla ricerca. La prima ricerca ha
restituito risultati in 972 ms, poi «Player non disponibile» sul pannello
e `ReplyTimeout` in startup. Al tentativo 3 il primo frame del player è
arrivato in 30,216 s e lo stato pronto in 63,249 s dalla richiesta.
Riquadro video nero e tocchi registrati. Indietro funzionante, timeout in fase
comando su `Runtime.evaluate`, uscita inattesa del browser con codice 1,
controllo idle riuscito e interfaccia tornata a player=0.

Nel tentativo 5 il primo frame del player è arrivato in 16,150 s e lo
stato pronto in 41,862 s. Dal tocco a 43,730 s sono passati 56,905 s
alla prima scrittura PCM, 75,742 s allo stato playing e 80,039 s al primo
refresh in playing. L'utente ha confermato audio e video a scatti.
Prima del buffering sono trascorsi 12,420 s e poi 1,902 s di playing.
Le due attese sono durate 2,808 s e 11,960 s. Fra 2223,64 e 2265,11 s
di uptime la CPU aggregata ha trascorso circa il 94,5% del tempo fuori idle
(460 tick idle su 8.294 da `/proc/stat`). Il secondo campionatore su file
ha prodotto zero righe. Restano da misurare risoluzione effettiva, frame
video persi, carico per processo e sincronismo.

L'utente ha confermato Indietro, Stop e Home. Al secondo rientro di nuovo
timeout su `Runtime.evaluate` e uscita browser 1 inattesa. Browser idle,
player=0 e UI reattiva. La fase comando comprende anche la pulizia del
player. Il log da solo non identifica l'origine dello stallo.

Stop dell'app da Home con protezione a blocchi attiva, preferenze fallite
in fase 0 e `UI_STORAGE_CLEANUP confirmed=0`. Lock trattenuto. Browser,
rete e worker audio rilasciati, altoparlanti e amplificatore spenti,
`tainted=0`, contatori eMMC stabili. Banco interrotto per rilascio incerto.
La sessione a tempo disattiva i servizi connessi. Qualificare prima uno
Stop con servizi connessi e preferenze volatili in rescue. Poi ripetere
le tre coppie, inclusa la selezione di Weston sul pannello. Queste prove
JPEG sono esplorative e precedono il confronto.

Chiusura da console con lock conservato. Rilascio Bluetooth, Camera e
runtime browser, verifica `safe` dello script installato, smontaggio normale
di p4 e p10 in sola lettura. Confermati 21 scritture, 288 settori, zero
I/O pendenti e `tainted=0` prima di `System halted`. Al riavvio rescue
servirà ricopiare la SquashFS in RAM.

### dev-03 · Avvio diretto RT-01 in rescue

Slot `p4-c83dc08d2a0bc106` con argomenti temporanei senza UUID di avvio.
eMMC protetta prima del mount di p10 con `ro,noload`. Verificati ELF
installato e runtime ordinario. La sessione a tempo con servizi connessi
ha superato lo Stop con Wi-Fi attivo, storage e audio rilasciati, browser
idle, GPIO sicuri e zero scritture. Immagine di banco verificata in RAM.

Con `video-core-1-rt01` la ricerca ha interrotto FM e restituito i risultati
in 728 ms. Weston ha attivato LVDS-1 a 1024×600, i controlli sono usciti
con codice 1, il supervisore con 126 e KMS è tornato a LVGL. Sul pannello
«Player non disponibile». Riprodotto due volte con diagnostica dei controlli
il rifiuto di `wl_shm` versione 2 contro interfaccia 1. Compositor e
`xdg_wm_base` presenti, `wl_shm` assente.

Prova di isolamento con mount privato RO in RAM del solo client ARM
1.23.1-3 abbinato al server della base, al posto del client 1.22.0.
ELF di banco SHA-256 `3b07fc1096beb9f13d224773ff9af6f736c07126ee641435e078f60873094463`.
Weston, controlli e Chromium con `--ozone-platform=wayland` presenti.
Al primo avvio, risultati in 902 ms, timeout del bridge in startup,
KMS ripristinato, browser idle e `tainted=0`. Tra 1259,20 e 1309,99 s
di uptime la CPU aggregata ha trascorso l'80,3% del tempo fuori idle.
Questa finestra misura il caricamento iniziale del browser.

Due avvii del browser con il client allineato e il limite ordinario di
30 s per `Target.getTargets` hanno dato `ReplyTimeout` in fase startup.
L'utente ha visto il player a schermo intero e il ritorno alla ricerca
dopo il tocco. Al banco successivo è stato esteso a 90 s soltanto il primo
comando CDP Wayland in un ELF temporaneo. Anche qui timeout in startup,
picco del gruppo browser 543.031.296 byte, zero OOM, ripristino KMS confermato
e browser idle. Il log riporta metodo `other`. Il timeout del singolo
comando non misura il tempo dall'invio della ricerca.

### Arresto Chromium prima di YouTube

Diagnostica ARM con stderr filtrato: SIGABRT (segnale 6) in
`service_worker_registration.cc:114`, messaggio
`DCHECK failed: status == Status::kUninstalling (2 vs. 1)`.
Riprodotto anche da console, con superficie sintetica in RAM e app arrestata,
prima della navigazione YouTube. Le ultime chiamate CDP variano fra
`Browser.setDownloadBehavior`, `Browser.setPermission` e `Page.enable`.
Il comando osservato in attesa non identifica la causa dell'abort.

Non hanno risolto l'arresto le prove temporanee con permessi limitati
per origine, diniego dei prompt e finestra kiosk. Ripristinate nel codice
le impostazioni dei permessi e la modalità app. La copia del solo eseguibile
Chromium decompresso in tmpfs ha SHA-256
`e78946fa0510ad93318c845400a7383b41f2f23b3196878c6bc46437068fdb49`,
identico all'immagine verificata. Anche questa prova riproduce SIGABRT.
L'ELF di diagnosi finale ha SHA-256
`1377686bd016326b5141ba28e99b2b7dc0ef68daa0904ab43558542573e4dcfb`.

La diagnostica è stata propagata al worker prima di `clearenv`, per
raccogliere durata CDP, punto di abort e stato del processo. La build host
JPEG ha superato Play, clear e cleanup, i 13 test pertinenti browser/video
e shutdown sono passati. Il kit dei controlli compila su host e ARM.
Il confronto prestazionale sul pannello resta bloccato dall'arresto del
motore. Occorre la ricompilazione/verifica del Chromium ARM fissato,
con riproduzione minima della transizione service worker e sandbox attiva.
Il sorgente/build Chromium non è presente nel build root locale e il
filesystem ha circa 5 GiB liberi contro i 150 GiB previsti dalla guida.

### Candidata service worker e banco interrotto

La patch `chromium-service-worker-recovery.patch` sposta la pubblicazione
locale di `kUninstalling` prima del ritorno per storage disabilitato. Il
reverse dry-run conferma che è applicata. Compilazione incrementale ARM di
`service_worker_registry.o` e `chrome`, `--version` sotto QEMU cortex-a9 e
confezionamento con audit delle dipendenze e licenze riusciti. Il test
`ClearAfterStorageDisabled` **non è stato eseguito**: Ninja richiede
`third_party/test_fonts/test_fonts/Ahem.ttf`, assente nella tree.
L'immagine candidata è di 261.873.664 byte, SHA-256
`a2d560cd9468f7a8784446c23edbbdfb6b28e361e8585298f657224149f95ccd`.
L'ELF di banco `video-core-1-rt01-swfix`, compilato con
`RADIO_CONNECTED_RAM_BENCH=ON` e l'hash della nuova immagine, è di
9.043.484 byte, SHA-256
`e6c2b012a0dd327c53e03f7ccc3a5aab1aedb8a107974ec05f6e6424233b1461`.

Alla prima accensione il carattere di interruzione autoboot non è arrivato
in tempo dalla console seriale. Il kernel ha avviato il percorso ordinario
con UUID p10. Identità e geometria corrispondevano a dev-03; il primo
contatore letto segnava zero scritture, ma la successiva connessione Wi-Fi
ha causato un remount temporaneo di p10 in scrittura. Il contatore finale
è 21 scritture per 288 settori. Lo Stop dell'app ha segnalato rilascio
incompleto e ha conservato il lock. Runtime browser e Bluetooth rilasciati,
p4 e p10 smontate, `tainted=0`, quindi `System halted` con contatori stabili.
La candidata non è stata eseguita sulla radio in questa accensione e la
sessione non qualifica RT-01. La cattura seriale è in
`/home/forest/radionovelli-6.18/rt01-swfix-bench/serial.log` fuori
repository. Per il prossimo avvio è predisposta l'interruzione automatica
dell'autoboot; confermare il prompt U-Boot prima di procedere e verificare
zero scritture in rescue.

### dev-03 · Patch Chromium provata in rescue

Secondo avvio interrotto automaticamente al prompt U-Boot. Letti ambiente e
percorso salvato; la sola variabile temporanea `radio4g_boot` ha rimosso
`radio4g.uuid`, senza `saveenv`. Confermati CID
`150100384753443452137c5b58fd3400`, p10 start `3272704`, size
`5242880` settori e contatore iniziale a zero. BLKROSET su eMMC e p10
prima di montare p10 `ro,noload`. Il contatore è rimasto a zero fino a
`System halted`; `tainted=0`.

L'ELF `video-core-1-rt01-swfix` è stato trasferito compresso via seriale.
Un primo invio corrotto è stato scartato; il secondo ha superato `xz -t`
e SHA-256 sulla radio. La SquashFS è stata trasferita via LAN con ripresa
a offset dopo chiusure premature, in due sessioni a tempo con Stop
confermato. Prima del rename sono stati verificati dimensione e SHA-256
`a2d560cd9468f7a8784446c23edbbdfb6b28e361e8585298f657224149f95ccd`;
il file finale in `/run` era root, un link, `0644`.

Due Play con l'ELF candidato hanno avviato Weston, controlli e Chromium,
senza il precedente SIGABRT. Entrambi sono scaduti sul primo comando CDP
di startup dopo circa 30 s, con «Player non disponibile» sul pannello,
ritorno alla ricerca e KMS ripristinato. Il timeout precede le chiamate associate agli abort storici. Solo la prova
con attesa estesa raggiunge quelle chiamate. Il nesso causale resta aperto.

Una copia **diagnostica solo in RAM** dello stesso ELF ha portato i timeout
iniziali da 30 a 90 s e quelli interattivi da 2 a 9 s. La prova isolata
ha ricevuto la prima risposta CDP dopo 61,9 s. Sul pannello, con rete,
la prima risposta è arrivata dopo 63,9 s; `Page.navigate` ha risposto
in 2,7 s e il documento era pronto a 117,6 s dalla richiesta di ricerca. Il player YouTube
è passato a `ready` a 156,1 s e ad `autoplay blocked` a 176,0 s. L'utente
ha visto un riquadro nero a schermo intero, senza testo né audio. Due
tocchi non hanno avviato la riproduzione; i primi tocchi risultavano
consumati dal wake. Back e Stop non erano visibili sul display nero.
La prova è stata interrotta via TERM: `YOUTUBE_KMS restore=confirmed`,
browser idle, cleanup storage/rete/audio confermato, nessun processo
Chromium/Weston residuo. Picco memoria del gruppo browser 668.213.248
byte, zero OOM. eMMC: zero scritture, zero settori. Non è stato possibile
completare Back, nuovo Play, Stop sul pannello, ripresa FM né il confronto
di tre coppie; la riproduzione Wayland resta non qualificata.

È pronta **solo offline** la nuova build `video-core-1-rt01-swfix2`, ELF
9.043.484 byte, SHA-256
`96f50622a6d5d7fe6f94192e6b2ebffb49d2d6a6a2be8a7d1d82b8f06eed20c3`.
Mantiene la stessa immagine verificata, concede 90 s al primo CDP Wayland,
10 s a `Page.navigate` interattivo e passa a Chromium
`--autoplay-policy=no-user-gesture-required` per la finestra diretta.
Non è stata eseguita sulla radio. La prima copia seriale era corrotta e la
seconda si è conclusa senza verifica dell'ELF sulla radio.

### RT-01 · Regressione offline swfix3

Con Chromium host e Weston headless, `--app=about:blank` ha aperto
`chrome://newtab/`. Il bridge cercava `about:blank`. Sul banco ARM il log
mostra creazione e chiusura di target, senza identificarne gli URL.
La nuova pagina iniziale statica `data:` consente di riusare la finestra
app sul PC. Il timer a 60 s poteva inoltre spegnere il pannello durante
l'attesa di 117,6 s. L'app sospende l'oscuramento durante la ricerca e
la vista del video. Su Wayland anche `Runtime.evaluate` ha 10 s poiché
la verifica del documento aveva richiesto 4,521 s. Il blocco autoplay
riferito dall'iframe e la visibilità dei comandi restano verifiche distinte.

ELF ARM `video-core-1-rt01-swfix3` di 9.043.484 byte, SHA-256
`daf2ec0f7835ec622163b60058dc7932798d8bb30652bd47fb5ac22b4171f00d`,
stessa SquashFS della candidata service worker. Versione letta in QEMU.
Passati 16 test CTest mirati, JPEG locale e [prove Wayland](../../app/README.md#video-e-banco-wayland)
con simulatore e WebM VP8/Opus senza tocco. Durante una prima ripetizione
Weston kiosk host ha terminato con segnale 11. Le prove su istanze
separate sono passate. Il simulatore sostituisce la presentazione DRM.
I sette casi della pagina includono scadenza durante la risposta CDP,
doppio Play, errore di chiusura e frame JPEG del tentativo precedente.
Passato anche `wayland-image-contract` con fakeroot su file temporanei.

### RT-01 · Banco RAM swfix3

Durante la preparazione, un EOF inviato alla shell rescue PID 1 ha
causato un kernel panic. All'ultima lettura eMMC protetta e contatori
0/0. Dopo riaccensione e nuovo ingresso in rescue, verificati identità,
protezione del disco e di p10, mount `ro,noload` e hash installato.
ELF e SquashFS verificati con SHA-256 prima del rename in RAM. La copia
dell'immagine ha ripreso dall'offset dopo una chiusura anticipata. File
finale root, un link, 0644, 261.873.664 byte. Le due sessioni a tempo
per la rete e il trasferimento sono uscite con codice 0 e arresto
confermato. Contatori eMMC 0/0.

Con immagine presente, superficie nativa di 1.228.816 byte creata e
Wi-Fi collegato. Nei 600 s nessun tocco o ricerca registrati, uscita 0
con arresto confermato. A rete scollegata, prova isolata
`--youtube-wayland` con superficie sintetica e stdin su FIFO. Con
`umask 077` ereditata dal banco, Chromium è uscito con codice 1 prima
della risposta CDP (EOF a 30,468 s). Possibile causa da verificare:
la directory del socket creata con modo richiesto 0711 perderebbe
l'accesso per UID 490. Ripetendo con `umask 022` e cache già utilizzata,
`Target.getTargets` ha risposto in 55,170 s. Aggancio diretto senza
`Target.createTarget` o `Target.closeTarget`, permessi e `Page.enable`
riusciti (5,807 s per quest'ultimo). Nessun SIGABRT. `Page.navigate`
ha riportato errore di navigazione (categoria 3) senza rete. Entrambe
le prove isolate sono uscite con codice 1, KMS ripristinato, zero OOM,
controlli di sicurezza superati, eMMC 0/0.

Nella sessione successiva con rete e pannello, risultato a 0,821 s dalla
ricerca, prima risposta CDP in 56,378 s, finestra riusata senza SIGABRT.
Documento pronto a 89,883 s e iframe `ready` a 116,641 s dalla ricerca.
Retroilluminazione 8, revisione 14, display acquisito e video richiesto.
La fascia superiore RGB565 in RAM contiene valori diversi. L'utente vede
nero senza comandi. Nessun evento `YOUTUBE_PRESENT` registrato né stato
`playing` prima dell'interruzione. Autoplay e audio restano indeterminati.
TERM, KMS ripristinato, browser e app usciti con codice 0, arresto
confermato in 1.947 ms, zero OOM, `tainted=0`. Rilasciati Bluetooth e
runtime, p10 smontata, eMMC 0/0 prima di `System halted`.

### RT-01 · Shell swfix4 e collaudo sospeso

Su Weston 13 headless Pixman la shell della radio mappava la superficie
ma lasciava la vista nativa inattiva, senza uscita e con maschera zero.
La stessa condizione impedisce a `place_video` di spostare la vista video.
Aggiornata la trasformazione della vista e impostato `is_mapped` al
primo commit con buffer. Il [test della shell](../../app/components/browser/test_youtube_shell.py)
con i controlli reali, memoria sintetica e UID simulato scade a 4 s
prima della modifica. Dopo la modifica riceve il callback del primo
frame RGB565 in tre esecuzioni su tre. Non verifica scanout DRM, video
Chromium o audio. Sul pannello verificare prima la barra e i comandi.

Build `video-core-1-rt01-swfix4` verificata con QEMU, audit runtime e
confezionamento superati. Artefatti in `rt01-shell.ulCEVm7r` del build root esterno.

| File | Byte | SHA-256 |
| --- | ---: | --- |
| ELF ARM | 9.043.484 | `50b02283575ee4d501c5c3fabf3c28fdadffdac1bd04eec38b07d9c25b7c83ae` |
| SquashFS | 261.877.760 | `d2a52882674cbb45f926f8efafbac4ef7de75cd0c77ace80d0746f5aa5bb93e2` |

**Banco dev-03 interrotto.** Avvio rescue, CID, slot, geometria,
UUID e hash installato confermati. Disco e p10 protetti prima del mount
`ro,noload`. Verificati in RAM entrambi gli SHA-256 sopra indicati.
Sessioni di rete e trasferimento chiuse con esito 0, controlli di sicurezza
superati e contatori eMMC 0/0 all'ultima lettura, prima della sessione finale.
Avviato swfix4 con immagine presente, Wi-Fi e superficie condivisa.
Fino all'ultimo campione UI non risultano tocchi o Play. La disconnessione
Wi-Fi successiva è compatibile con il termine a tempo. Mancano esito di
`wait`, conferma di rilascio, contatori finali, smontaggio e arresto.
Conservare eventuali lock e ricevute. Alla ripresa accertare prima lo
stato effettivo della radio. La riproduzione swfix4 rimane da collaudare.

**Regressione offline alla pausa.** Superati 17 CTest mirati, simulazioni
JPEG e Wayland su loopback, WebM sintetico VP8/Opus con fotogrammi in
avanzamento e verifica di versione dell'ELF ARM in QEMU. Verificati sui
due sorgenti originali locali applicazione, ripetizione senza modifiche,
controllo inverso e rifiuto di un conflitto della patch Chromium.
La ricetta ora impone la direzione senza prompt. Nessuna nuova build
della SquashFS o esecuzione del test unitario Chromium in questa verifica.

## Obiettivo di distribuzione

Versionare separatamente Browser Runtime (Chromium, Weston e helper) e
Media Runtime (mpv, decoder e codec). Inventariare dipendenze, ABI, licenze,
librerie condivise e occupazione di picco. Verificare per ciascuno manifesto
firmato, sostituzione atomica, compatibilità, interruzione e rollback senza
aggiornare inutilmente l'altro componente o l'OS.
