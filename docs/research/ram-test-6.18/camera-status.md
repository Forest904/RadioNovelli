# Camera: ricerca e piano di collaudo

## Stato della milestone e percorso

| Passo | Evidenza | Limite aperto |
| --- | --- | --- |
| C1 r8 in RAM | CRC, HREF/CSI, scena e barre confermate; 12 scatti integri, cleanup sicuro | Gate volontario di 20 scatti non raggiunto |
| C2 r8 su p10 | 24 foto integre dopo POR, galleria e touch confermati | Due POR con `U28A_BOOT_FAILED` a galleria piena |
| r12 | Fix dell'attesa status: autoboot riuscito; anteprima, uscita/rientro, scatto e animazione confermati; archivio a 26 foto | Primo avvio Bluetooth fallito; Wi-Fi riuscito dalla UI; CD non disponibile |
| r13 | Autoboot riuscito con 26 foto; Beats connesse dopo start Bluetooth manuale, Wi-Fi e Web riferiti funzionanti | Camera `CAM_BLOCKED` prima della verifica del verso; retry Bluetooth insufficiente |
| r15 | Autoboot e BlueALSA A2DP Source al primo tentativo; Wi-Fi e Bluetooth confermati dall'utente | Camera bloccata: watchdog primo frame partiva prima della preparazione V4L2, che ha richiesto ~9,8 s |
| r16 | Bundle riproducibile, 43/43 test offline; C2 da POR con 26 foto, tre primi frame, anteprima in movimento e verso richiesto confermati; galleria/1:1/touch e cleanup sicuro | Refresh dell'anteprima percepito lento, tempo di scatto da ridurre; nuovi scatti rifiutati dalla quota quasi piena; CD senza disco |

Le 26 miniature sono state caricate prima della richiesta di anteprima r15:
non spiegano il blocco osservato. R16 ha corretto il timeout ed e stata
confermata da POR sul display. R14 resta una preparazione locale incompleta.

### Percorso validato e miglioramenti richiesti

Il percorso C2 r16 validato e: POR con selezione U-Boot temporanea del bundle,
autoboot Linux/UI e BlueALSA Source, archivio di 26 foto integro, apertura
Camera con un solo bind OV5640, anteprima in movimento e ribaltata nel verso
richiesto, uscita/rientro dalla pagina, consultazione galleria e foto 1:1,
poi `Concludi test` con cleanup definitivo fino al POR. L'utente ha confermato
anche Wi-Fi, Beats, FM, volume e Stop. La selezione U-Boot persistente resta
U27. Il collaudo r16 e concluso positivamente per questo percorso; non include
un nuovo scatto, rifiutato per quota. Le misure seriali e i riscontri visivi
sono distinti nella sezione seguente.

L'utente segnala che il refresh dell'anteprima e ancora un po' lento e chiede
di velocizzarlo insieme al tempo tra comando Scatta e foto disponibile. La
fluidita di navigazione confermata non misura il frame rate: FPS, intervalli
fra frame pubblicati e latenza delle fasi di scatto non sono stati misurati
nel collaudo r16. Prima di ottimizzare, misurare con log monotoni i tempi
sensore/V4L2, conversione, trasferimento, rendering e salvataggio; dopo ogni
modifica ripetere POR, un solo bind, uscita/rientro, timeout e cleanup. Per
misurare uno scatto reale occorre prima una quota adeguata, senza eliminare
automaticamente le 26 foto.

La galleria attuale ha griglia, vista 1:1 e touch verificati. Il codice offre
gia pulsanti Precedente/Successiva, scala adattata/1:1 ed Elimina con conferma,
ma il collaudo r16 non ha esercitato l'eliminazione. Sono richiesti come
evoluzioni una foto a schermo intero, swipe orizzontale per scorrere, zoom
oltre il solo cambio adattata/1:1 e rotazione; va anche rifinito e verificato
il comando Elimina. Queste evoluzioni non sono state collaudate. La navigazione
deve mantenere ordine e foto selezionata dopo eliminazione, evitare
cancellazioni accidentali e funzionare
anche a sensore spento e dopo `Concludi test`. Zoom e rotazione sono
trasformazioni di visualizzazione: conservare RAW e metadati originali salvo
una futura scelta esplicita di modifica persistente. Verificare touch, memoria
e reattivita con una galleria popolata prima di promuovere queste funzioni.

La quota iniziale di 32 MiB e gia quasi esaurita con 26 foto. In una fase
successiva rivedere capacita della galleria, riserva per aggiornamenti,
layout delle partizioni e spazio effettivamente disponibile, per assegnare
alla raccolta una dimensione d'uso realistica. Definire prima inventario,
recupero e migrazione delle foto; questa richiesta non autorizza ora a
ridimensionare partizioni, cancellare foto o cambiare il boot persistente.

### R15 live e correzione r16

R15 e stato installato nel nuovo path dopo verifica di CID/geometria/UUID p10,
mount `ro`, manifesti e tarball SHA-256. Con autorizzazione dell'utente e
stato rimosso soltanto il bundle r13
`/persist/bundles/camera-cc20e8ed982891c5` (30.798 KiB); i bundle r8/r12,
U27 e le 26 foto sono rimasti. Lo staging r15 e terminato con codice 0,
quattro hash riletti corretti, p10 `ro`, 75.513 KiB liberi e taint 0.
Il boot temporaneo da POR ha caricato r15 senza `saveenv`: U27 e rimasto nel
`radio4g_path` persistente. BlueALSA si e avviato in contesto `app-start`:
settle a uptime 14,67 s, launch tentativo 1 a 34,72 s, ready a 34,86 s,
`U27_SERVICES_READY`, profilo A2DP Source. L'utente ha confermato Wi-Fi e
Bluetooth funzionanti. Questo e un successo di autoboot, distinto dallo
start manuale r13. La nota BlueALSA sulla directory `/usr/var/lib/bluealsa`
non ha impedito lo stato ready e resta da investigare se incide sullo storage.

La Camera e passata a `CAM_BLOCKED` con `safe=1`, `count=26`, `used=33061392`,
`corrupt=0`, nessuno scatto. Tutti i 26 `CAM_LOAD` erano conclusi a uptime
~43 s; `CAM_PREVIEW_START` e arrivato a ~105,8 s. Il watchdog primo frame
e scattato dopo 10 s dalla richiesta, durante la preparazione dell'helper.
Cleanup: modulo OV5640 e helper assenti, p10 `ro`, taint 0. Nessun secondo bind
nello stesso boot.

Un secondo POR con solo helper diagnostico ARM sostituito in RAM ha riprodotto
il blocco e discriminato il timeout: richiesta a 120.912 ms, `STREAMON` a
130.668 ms (setup 9.756 ms), primo buffer V4L2 di 614.400 byte 62 ms dopo,
otto buffer ricevuti prima dell'uscita. Il watchdog del daemon e scattato a
130.932 ms, quando il tempo dalla richiesta superava 10 s. Non e stato
osservato un frame pubblicato prima del timeout; l'utente ha riferito
"Anteprima senza fotogrammi" e poi il messaggio di blocco. Anche qui cleanup
sicuro e nessun secondo bind. La misura esclude il caricamento miniature come
causa e mostra che il sensore/CSI ha prodotto buffer; non dimostra ancora che
il verso dell'anteprima sia corretto.

R16 crea `preview.stream` solo dopo `VIDIOC_STREAMON`. Il daemon impone un
limite di 12 s al setup, poi 10 s al primo frame da `STREAMON`, conservando
lease client 3 s, stop preview 8 s e cleanup finale 10 s. Ogni scadenza resta
finale fino al POR. L'helper registra stream, primo buffer, eventuali poll
vuoti ed exit; una lettura non bloccante periodica copre un eventuale mancato
wakeup di `poll`. Il test offline simula setup di 10 s e verifica che il primo
frame arrivi senza blocco; 43/43 test e build ARM passano. Bundle completo in
`firmware/ui-prototype/camera-r16-complete/bundle/`, riproduzione byte per
byte in `repro/`, initramfs SHA-256
`b103117259e4467c86876947ccee726af7d1323dc49fc98700d362d9c830c637`,
trasporto completo SHA-256
`b4c97559a84b2ad9233a721c43fb7a32127bd8be5e0ed2695833c86267bad9be`.
`ALL-SHA256SUMS` copre bundle, riproduzione e archivio sorgenti
`prototype-ui-sources.tar.gz` (SHA-256
`dc945c2f1f05457331bba508e135b3e3442ffc2bbb36e556407700de66f9b440`).
Boot temporaneo `/bundles/camera-fc9a6e5ea60ec899/boot`, U27 persistente
invariato. Il trasferimento live ha usato solo l'initramfs cambiato
(18.212.678 byte, SHA-256 verificato sul target) e i metadati; kernel, DTB e
app sono stati copiati in `/tmp/c2` dal bundle r15 prima della sua rimozione.
Tutti i nove file assemblati hanno superato `sha256sum -c SHA256SUMS` sul
target. Solo dopo sono stati fermati UI e servizio Camera, rimosso il bundle
r15 fallito e lanciato `stage.sh /tmp/c2`. Staging esito 0, quattro hash
riletti sul nuovo path, p10 `ro`, 75.512 KiB liberi, taint 0. Bundle r8/r12,
U27 e 26 foto conservati. Il nuovo boot r16 e avvenuto da POR catturato,
con `setenv` temporaneo e senza `saveenv`.

R16 ha avviato UI e BlueALSA automaticamente al primo tentativo:
`context=app-start`, settle uptime 14,70 s, launch 34,75 s, ready 34,88 s,
`U27_SERVICES_READY` Source. Camera iniziale `state=0 safe=1 count=26
used=33061392 corrupt=0`. Le miniature erano concluse a ~43 s; prima
richiesta preview a 104.284 ms, `CAM_STREAM_READY` dopo 9.868 ms,
`CAM_FIRST_FRAME` a 114.415 ms, 263 ms dopo stream ready. Due successivi
rientri hanno prodotto primi frame a 194.993 e 340.483 ms, con setup di
4.924 e 4.944 ms. Il log dimostra tre stream riusciti, due stop con
`CAMERA_IDLE_SAFE`, nessun watchdog e nessun secondo bind. L'utente ha
confermato anteprima in movimento con ribaltamento orizzontale nel verso
richiesto, fluidita dopo cambi pagina, galleria, vista 1:1 e touch. La sua
conferma riferisce circa dieci cambi pagina; il log seriale quantifica tre
sessioni di stream, percio non attribuire dieci restart al daemon.

Richieste `CAM_SCENE` sono state rifiutate: archivio a 33.061.392 byte su
quota 33.554.432, solo 493.040 byte liberi, insufficienti per un nuovo RAW.
Il messaggio UI "camera occupata, bloccata o galleria piena" e generico e
non distingue la quota; nessuna foto e stata scattata o eliminata in r16.
`Concludi test` confermato sul display: `state=5 safe=1 count=26
used=33061392 corrupt=0`, helper e modulo OV5640 assenti, p10 `ro`, taint 0.
Il marker `final` impedisce ulteriori bind fino al POR. CD non riprovato senza
disco. L'utente ha confermato FM sugli speaker, volume e Stop, poi Wi-Fi e
Beats senza start manuale sul boot r16. Il controllo seriale finale registra
amplificatore/unmute/speaker `lo`, BlueALSA vivo, p10 `ro` e taint 0.
Le catture r15 e r16 condividono
`firmware/evidence/serial/2026-10-11T-module6-r15-live/`; il preflight e in
`firmware/evidence/serial/2026-10-11T-module6-r15-preflight/`. I rispettivi
`SHA256SUMS` sono stati verificati integralmente dopo la chiusura di COM8.
La radio e rimasta accesa su r16, mentre la sessione seriale e stata chiusa.

### R15: correzioni e bundle offline per il nuovo POR

Ripresa da Git pulito `38e8e98`: i sei file indicati come non committati nel
passaggio di consegne erano gia in HEAD. Il manifesto della cattura r12/r13
`firmware/evidence/serial/2026-10-11T-module6-final-r12/SHA256SUMS` e stato
riletto integralmente, con tutti gli hash corretti. Al momento della
preparazione r15 non esistevano nuove prove live; sono riportate sopra.

Il codice r13 poteva servire 26 caricamenti RAW/miniature consecutivi dopo
lo start preview, prima della prima richiesta frame. R15 carica al massimo
una miniatura per iterazione e nessuna durante preview/cattura/salvataggio.
Il test con 26 record e galleria lenta verifica primo frame entro 2,5 s,
assenza di CAM_LOAD durante preview, flip dei soli pixel preview e stop.
Questo elimina una causa possibile, senza attribuirla retroattivamente a r13.
Un secondo difetto individuato offline era la cancellazione di `preview.stop`
nell'helper dopo bind/graph: poteva perdere uno stop precoce. La pulizia dei
file obsoleti ora precede il fork nel daemon; l'helper conserva lo stop.
Fallimenti allocazione e STREAMOFF dell'helper non possono piu uscire con 0.

Log monotoni in `/run/radio4g-camera-service.log`: `CAM_SCAN`,
`CAM_REQUEST`, `CAM_LOAD`, `CAM_TRANSITION`, `CAM_FIRST_FRAME`,
`CAM_WATCHDOG` e `CAM_CHILD` con job, status waitpid, durata e finalizzazione.
Il client registra il tempo di ogni miniatura; `hardware.log` conserva gli
errori helper e `CAM_PREVIEW_EXIT`. Deadline invariate: lease client 3 s,
primo frame 10 s, stop preview 8 s, scatto 30 s, cleanup finale 10 s.
Ogni timeout preview finalizza fino al POR anche se era gia arrivato un frame;
uscita pagina esplicita conserva invece l'unico bind. Nessun rebind/retry
sensore, modifica dei RAW o scrittura all'archivio durante anteprima.

Bluetooth: il ritardo di 20 s preparato dopo r13 e ora impacchettato;
viene saltato se BlueALSA e gia posseduto. Massimo tre avvii, soltanto dopo
uscita del processo precedente; un processo vivo non pronto o estraneo non
viene sostituito. Un'uscita prima della lettura `/proc/PID/stat` non tronca
piu i retry per `set -e`. Log `U27_BT_STAGE` distingue `context=app-start`
da `manual`, uptime, PID, tentativi, exit status e ready. Il launcher usa il
runner della release del bundle, non implicitamente quello del vecchio root
U27. Stdin dei daemon e `/dev/null`. Il ritardo resta una mitigazione empirica:
la causa dell'uscita BlueALSA r13 non e dimostrata e il successo manuale non
qualifica l'autoboot. L'avvio Home puo attendere questi 20 s aggiuntivi.

Bundle completo: `firmware/ui-prototype/camera-r15-complete/bundle/`, C1 e C2,
manifesti SHA-256/CRC, preservazione, delta DT, dipendenze e recupero.
`repro/` riproduce byte per byte i due pacchetti dagli stessi binari ARM;
non e una seconda compilazione indipendente del kernel. Kernel e moduli sono
byte-identici alla r8 validata, config RTC/time32 e UART5 PIO verificati;
script RAM congelati, TinyALSA e firmware delle altre periferiche preservati.
L'identificatore bundle include ora tutti i payload, evitando collisioni
quando cambia soltanto daemon/helper. R14 non e un input della build.

Ricetta offline ripetibile da WSL, con dipendenze locali fissate gia presenti:

```sh
bash tools/prototype-ui/camera/build-bundle.sh /percorso/assoluto/output-nuovo
```

La ricetta compila host/ARM, esegue CTest e API ARM in QEMU, estrae gli input
kernel dalla r8, genera due pacchetti e verifica il trasporto deterministico.
Verifiche: 43/43 CTest, inclusi galleria lenta, helper fallito, stop precoce,
lease scaduto, primo frame assente, cancellazione, quota e blocco post-finale;
10 scenari shell Bluetooth e 9 test separati del gestore persistente.
Il primo giro concorrente ha fallito un test SD per eseguibile in rilink:
la ripetizione a build ferma passa integralmente, senza modifica al decoder SD.
Sono prove host con hardware simulato; QEMU verifica l'API, non il sensore.

| Payload C2 r15 | SHA-256 / CRC |
| --- | --- |
| App | `17e0eff9c4d3b7e1b5f5fbdd589dcda6c73b726cf4112e4cef2c88c5f002b8ae` |
| Initramfs, 18211780 byte | `c5ac6dab7df2717cb545fe389786df444e0f5161140943c1abaff5847409bd27` / `c6502eda` |
| Kernel / DTB | CRC `ee10e708` / `aa56399d`, invariati dalla r8 |
| `c2-transfer.tar.gz`, 25514842 byte | `b616864040783ae30e14fd2864222b90d03959d397a154807930b862da51e87c` |

Path temporaneo usato per r15: `/bundles/camera-34099779e4004c82/boot`.
Persistente invariato `/boot/u27-2f85d138ea52`; niente `saveenv`.
Prima del trasferimento: POR catturato con una sola COM8 e autoboot armato,
registrare printenv e avviare U27 per rileggere CID/start/size/UUID p10,
mount `ro`, spazio libero, current/previous, 26 foto e stato sicuro/taint.
La verifica e lo staging live r15/r16 sono descritti sopra. `stage.sh` ha
mantenuto la soglia di oltre 100000 KiB prima della scrittura; nessuna foto
o release U27 e stata eliminata.

Collaudo discriminante C2 dopo staging verificato e nuovo POR: nessuno start
Bluetooth manuale; registrare ready/profilo Source e reconnect, poi Camera
prima/dopo apertura con 26 foto, verso del solo feed e dieci cambi pagina.
Nessuno scatto con quota quasi piena. Concludi test deve rimuovere helper e
OV5640, restare sicuro/bloccato fino al POR e lasciare galleria intatta;
arresto UI/storage secondo U24, FM/volume/Stop e Wi-Fi/Web/Beats separati.
CD solo con disco disponibile. Questa era la procedura preparatoria r15;
gli esiti r15/r16 sono riportati sopra.

**Candidata r12, 11 ottobre 2026:** bundle C1/C2 rigenerato con
zImage e moduli byte-identici alla r8 provata live; l'initramfs C2 include
l'attesa dello status del servizio con galleria popolata, l'helper di
anteprima e l'app con animazione scatto. La navigazione fuori dalla pagina
Camera richiede stream-off; rientrando nella pagina, l'anteprima riparte
solo dopo lo stato Ready. Una cattura lasciata a meta viene annullata,
mentre il salvataggio gia iniziato termina. La priorita dei comandi del
client impedisce allo stop automatico di sostituire annullamento o
finalizzazione. Build ARM e 42 test host sono riusciti. Il path U-Boot
persistente resta U27; i test selezionano il bundle solo per il boot corrente.

**Primo collaudo r12 da POR:** con 24 foto l'autoboot ha raggiunto `UI_READY`
senza `U28A_BOOT_FAILED`. L'utente conferma scena in movimento, ripresa
fluida dopo Camera -> altra pagina -> Camera, lampo, foto e ritorno al feed,
galleria/1:1 e touch. Serialmente l'helper e attivo solo nella pagina Camera;
fuori pagina scompaiono processo e frame, `CAMERA_IDLE_SAFE`, p10 `ro`,
taint 0. Due nuovi scatti portano la galleria a 26 foto, zero corrotti;
`Concludi test` termina con `state=5 safe=1` e modulo OV5640 assente.
FM, volume e Stop sono confermati dall'utente. Wi-Fi fallisce la prima
associazione automatica ma riesce dalla UI con IP e route. Bluetooth non e
disponibile al primo avvio per BlueALSA assente; un secondo start dei servizi
nello stesso boot riesce, e dopo riavvio della sola UI l'utente conferma
Beats connesse e Web/Stop nelle cuffie. La causa precisa dell'uscita iniziale
di BlueALSA non e dimostrata.

**R13 da POR, 11 ottobre:** UI avviata automaticamente con 26 foto, senza
`U28A_BOOT_FAILED`; p10 `ro` e taint 0. Il retry BlueALSA non ha risolto
l'avvio iniziale: `U27_BLUETOOTH_START failed=1`, BlueALSA assente. Un avvio
manuale successivo ha prodotto `U27_SERVICES_READY` e lo status Bluetooth e
riuscito; l'utente riferisce che le Beats si sono connesse poco dopo, con
Wi-Fi e ascolto Web funzionanti. Questa
non e una prova di autoboot Bluetooth. L'app aggiornata
per ribaltare orizzontalmente solo i pixel RGB565 dell'anteprima e installata
nel bundle r13; nessuna conferma visiva del verso corretto. Alla verifica
Camera il servizio riportava `state=4` (`CAM_BLOCKED`), `safe=1 count=26 used=33061392
corrupt=0 request=0 completed=0` e messaggio `Camera disattivata. Nuovi
scatti dopo POR`; l'utente conferma che feed e pulsanti di scatto non erano
operativi. Il motivo del blocco in questo boot non e ancora accertato.
Ipotesi dal codice, non provata dal log: il client carica le miniature delle
26 foto mentre il daemon attende richieste di frame; dopo 3 s senza client,
oppure dopo 10 s senza un primo frame, il daemon ferma l'anteprima e puo
finalizzare in `CAM_BLOCKED`. Servono log delle transizioni e dei tempi per
distinguere questa ipotesi da un errore dell'helper. Nessun altro bind nello
stesso boot: modulo OV5640 e helper di
anteprima assenti, p10 `ro`, taint 0. Il nuovo ritardo BlueALSA di 20 s con
retry delimitato ha passato 8 test offline e `sh -n`, ma non e stato
impacchettato o provato live. La preparazione locale r14 e incompleta e
non e stata trasferita sulla radio. Prossimo discriminante: bundle completo
con log delle richieste Camera, POR catturato, osservazione dello stato prima
di aprire Camera e del passaggio a `FINISHED`, poi orientamento del feed.
Nessuna selezione persistente U-Boot e stata modificata.

## Prossima integrazione: Camera Lab e galleria sulla radio

**C1 r8 live, 10 ottobre 2026:** nuovo POR, terna interamente in RAM con CRC
U-Boot `ee10e708`, `e5f7ea8d`, `aa56399d`. Preflight e safe-check iniziali
riusciti, boardctl unico, nessun mount eMMC. Il primo e unico bind OV5640 ha
letto `CSI_HREF_FIXED expected=00008a02 actual=00008a02` e, dopo set_dest,
`CSI_SENS_CONF=04008a02`. L'utente ha visto sulla radio una scena ben
illuminata riconoscibile, di qualita accettabile per il sensore, e barre
colorate corrette. Il servizio registra 12 scatti completati, 12 richieste,
zero record corrotti e 15.259.104 byte di galleria RAM. I RAW dei 12 scatti
hanno hash distinti. Dopo «Concludi test» il servizio riporta `state=5`,
`safe=1` e blocco dei nuovi scatti fino al POR. Alla scadenza dei 600 s:
`UI_CAMERA_CLEANUP confirmed=1 final=1`, `camera-safe-check.sh=0`, modulo
rimosso, eMMC non montata, `tainted=0`. La galleria dopo conclusione e la
vista 1:1 non sono state confermate dall'utente: il display e diventato nero
alla fine della sessione. L'archivio delle 12 foto e in
`firmware/evidence/serial/2026-10-10T-module6-c1-r8-live-resume/`, SHA-256
`2cfaf9f199bb2f1e94a810c2ff160e2fb10f31259879be7b2ae89e9c30bab05e`.
Non sono stati raggiunti 20 scatti, alternanza completa scena/barre o
regressioni audio/Wi-Fi/BT. Su richiesta dell'utente questi gate sono
rinviati a C2, senza attribuire a C1 una qualifica completa del lifecycle.

**Avvio C2, 11 ottobre 2026:** secondo POR con cattura e stop autoboot;
`printenv` precedente registrato, `radio4g_path=/boot/u27-2f85d138ea52`,
poi `run bootcmd` del sistema corrente. Identita p10/CID/UUID e mount `ro`
coincidono con `stage.sh`; `tainted=0`. Spazio disponibile 66.512 KiB,
inferiore alla soglia di staging di 100.000 KiB. UI fermata con esito 0;
Bundle C2 di 25.262.943 byte trasferito in `/tmp` con XMODEM e SHA-256
`97910c58534cf6e32e42528af531c451213c56ee03011a02eb9166a2cbf24dc0`
identico su host e target; i quattro payload estratti coincidono con i
manifesti. Con autorizzazione esplicita dell'utente sono state eliminate dieci
release app storiche non referenziate da `current` o `previous`, preservando
anche U27 r16: 39.790 KiB recuperati, p10 tornata `ro`. `stage.sh /tmp/c2`
ha restituito 0; nuova directory
`/persist/bundles/camera-7ce072c1c19b2b60/`, quattro hash riletti corretti,
p10 `ro`, 79.724 KiB disponibili, `tainted=0`. Il vecchio boot U27, le app
current/previous, bootloader e p6 sono conservati. Primo boot temporaneo C2
eseguito come descritto sotto; `radio4g_path` persistente non modificato.

**C2 primo boot temporaneo live, 11 ottobre 2026:** POR con `printenv`
precedente U27 e `setenv radio4g_path /bundles/camera-7ce072c1c19b2b60/boot`
senza `saveenv`, poi `run bootcmd`. Letti da p10 zImage 5.089.864 byte,
initramfs 17.980.063 e DTB 40.185; app root versionato e hash UI
`7ce072c1...aa9b4` verificati. P10 `ro`, camera inizialmente spenta.
Per quota e riserva l'utente ha autorizzato anche quattro altre release app
storiche non referenziate: recuperati 15.868 KiB, preservati app current,
previous, U27 r16 e tutti i boot; 95.592 KiB liberi prima degli scatti.

Nello stesso bind OV5640, 24 foto persistenti completate, zero record
corrotti; piu di 20 scatti con scena e barre, HREF `00008a02` e CSI
`04008a02` ripetuti. L'utente conferma foto riconoscibili e fresche, barre
corrette, galleria, vista 1:1 e touch funzionanti. Fra scatti:
`CAMERA_IDLE_SAFE`, runtime `suspended`, rail senza use count attivo,
CKO disabilitato, p10 `ro`, taint 0. La UI e stata fermata e riavviata da
sola con esito 0: servizio e bind conservati, 22 foto ancora visibili e
nuova foto 23 riuscita, confermata dall'utente. FM ascoltata; la sola
consultazione della galleria ha conservato l'audio, mentre Scatta lo ha
fermato prima della foto 24, senza autoplay successivo. Dopo conclusione,
`state=4 safe=1`, modulo rimosso, nuovi scatti e Test barre bloccati come
previsto; `radio4g-app stop` finale 0, p10 `ro`, 24 directory foto e taint 0.
Il contatore richieste e salito a 25 con 24 completamenti dopo la prova
di blocco: non attribuire una foto alla richiesta finale. I RAW 11 e 17
hanno lo stesso hash finale; i primi frame sono diversi e l'utente ha
confermato le immagini. Le barre statiche sono una spiegazione plausibile,
non una causa dimostrata. Regressioni Wi-Fi/BT/CD ancora da eseguire;
nessuna selezione U-Boot persistente di C2.

Al POR successivo le 24 foto sono state rilevate integre dal servizio
(`count=24`, `corrupt=0`, 30.518.208 byte) e l'utente ne ha confermato
galleria e vista 1:1. L'apertura della pagina non ha avviato il sensore
al momento del controllo visivo. L'avvio automatico ha pero stampato
`U28A_BOOT_FAILED` dopo `radio4g-ui: OK`; l'avvio manuale successivo
di `radio4g-app start` e riuscito. Un possibile timeout di
`radio4g-camera-service start` durante la scansione dei 24 RAW e
un'ipotesi, non una causa dimostrata. Il servizio e stato modificato
offline per attendere lo status fino a 20 tentativi; il fix richiede
ancora un POR live. Una lettura seriale successiva nello stesso boot
ha mostrato `state=4 safe=1`, `request=1 completed=0`, modulo rimosso,
p10 `ro` e taint 0: l'origine di questa richiesta non e stata stabilita.

Un ulteriore POR ha riprodotto lo stesso fallimento automatico con 24 foto
integre: `radio4g-ui: OK`, poi `U28A_BOOT_FAILED`, mentre il demone riportava
`state=0 safe=1 count=24 corrupt=0`, senza bind; p10 `ro`, taint 0. La
correzione di attesa del servizio, caricata **solo nella rootfs RAM** insieme
alla candidata anteprima, ha completato lo start in 2,49 s (`uptime`
344,25 -> 346,74) con le 24 foto presenti. Questo sostiene l'ipotesi
del timeout precedente, ma non prova ancora l'autoboot corretto da POR
con la correzione nell'initramfs. La nuova UI ARM e stata avviata
manualmente in RAM e ha riportato `UI_READY`; l'utente ha chiesto di
fermare il collaudo prima di aprire Camera. **Nessun frame di anteprima,
animazione o nuovo scatto della candidata e stato osservato live.**
L'uscita UI ha riportato `UI_CAMERA_CLEANUP confirmed=1 final=0` e
`UI_AUDIO_CLEANUP release_confirmed=1`; il servizio e stato poi concluso
con `state=5 safe=1`, `CAMERA_IDLE_SAFE`, nessun modulo OV5640, 24 foto
integre, p10 `ro`, taint 0. COM8 e stata chiusa dopo la cattura. Evidenza:
`firmware/evidence/serial/2026-10-10T-module6-c1-r8-live-resume/` con
`SHA256SUMS`. Il boot U27 persistente e rimasto selezionato.

**Stato persistente al congelamento della milestone:** p10 identificata
come `/dev/mmcblk2p10`, UUID `0d52e73e-cf1f-43d0-a574-ae29aab6fb90`,
montata `ro`, 65.734 KiB liberi all'ultima lettura. Restano la directory
C2 r8 `/persist/bundles/camera-7ce072c1c19b2b60/` e 24 foto in
`/persist/radio4g-data/camera/v1/`; quattordici release app storiche
non referenziate sono state rimosse con autorizzazione dell'utente per
fare spazio. Le app `current`/`previous` preesistenti, U27 r16, p6 e
bootloader sono stati conservati. `radio4g_path` persistente resta
`/boot/u27-2f85d138ea52`; nessun `saveenv`. Il codice anteprima e stato
copiato solo nella rootfs RAM dell'ultimo boot C2, senza staging eMMC.
La radio, al termine della cattura, era accesa nella console Linux con
camera finalizzata e UI ferma; COM8 non e piu occupata da Plink.

Progetto richiesto dall'utente dopo il risultato ram24: continuare il collaudo
con scatto e consultazione sul display, fino a qualificare immagini e ciclo di
vita della periferica. C1 ha la prova live limitata sopra; C2 r8 ha i gate
live descritti sopra. Il fix HREF ha evidenza A/B/A; nitidezza, esposizione,
riapertura dopo cleanup e regressioni delle altre periferiche restano aperte.

**C1 r8 e C2 r8 sono state provate live con i limiti indicati sopra.**
Bundle r8 `firmware/ui-prototype/camera-bundle-r8/{c1,c2}/`, con C2
staged su p10 e selezionato temporaneamente in U-Boot;
r1-r7 sono intermedi superati. L'aggiornamento successivo richiesto dall'utente
aggiunge un'anteprima in movimento e un breve lampo/foto allo scatto. I sorgenti
e i binari ARM sono preparati offline in
`firmware/ui-prototype/camera-preview-r10/`; l'overlay e stato trasferito
e avviato in RAM senza aprire la pagina Camera. Il tar RAM misura 2.795.962
byte, SHA-256 `78f5dcee7b2b43eed36d8465aa3f2a5bf708ed7591d4687156ee02a717dc23ae`,
verificato sul target con XMODEM e sui cinque payload estratti. Il flusso non e ancora
stato provato sulla radio e non fa parte del bundle C2 r8 installato.

### Implementazione offline corrente

Sorgenti in `tools/prototype-ui/camera/`, componente `ui/camera_view.c` e
integrazione nel main Linux. `build-c1-kernel.sh` usa una copia isolata della
baseline RTC, applica identita OV5640 prima delle tabelle, audit e HREF fisso
limitato alla board `fsl,imx6dl-lnk001`, CSI0 parallelo UYVY. Nessun parametro
HREF scrivibile. Il readback iniziale e `00008a02`; dopo set_dest
il dump CSI deve riportare `04008a02`: il helper verifica entrambi. `merge-c1-config.py` e `verify-c1-config.py` conservano tutte
le opzioni attive RTC/U27 e ram24, incluso time32, con RTC_SYSTOHC disattivato.

`package.py` parte dall'initramfs U27 r16 `2f85d138...3b1e7f`. Il manifesto
`preservation.json` elenca ogni modifica: app/launcher, boot C2 e moduli
ricompilati. Il modulo Wi-Fi `wlcore_sdio.ko` cambia con la nuova configurazione;
tutti i moduli provengono dalla stessa build. Firmware, TinyALSA, servizi e
strumenti delle altre periferiche restano byte-identici. `dt-delta.json`
registra soltanto camera, gruppo safety cellulare e descrizione modello;
RTC e gruppi pinctrl preesistenti sono preservati, UART5 resta senza DMA.
Il verificatore risolve i phandle rinumerati e tutte le dipendenze ELF dei
nuovi strumenti camera nell'archivio composto.

Il servizio possiede un lock per boot e marker irreversibili di bind/finalizzazione.
La UI usa socket locale e worker; nessuna acquisizione o lettura foto nel
thread LVGL. In C2 r8 apertura pagina e avvio servizio non caricano il sensore.
La candidata anteprima r10 avvia invece il flusso solo nella pagina Camera,
ferma prima l'audio/scanner e chiude lo stream uscendo dalla pagina o prima
dello scatto; mantiene l'unico bind per boot. I fotogrammi 320x240 RGB565
sono temporanei in `/run` e non consumano quota della galleria. Un breve
lampo e la foto acquisita precedono il ritorno all'anteprima nel codice.
Le transizioni del servizio sono verificate con una camera simulata;
comportamento e sicurezza fisica dell'anteprima non sono ancora provati.
Riavviare la sola UI C2 conserva servizio e bind; riavviare il servizio dopo
il bind blocca gli scatti fino al POR. Annullamento e timeout chiudono la
sessione e richiedono POR: nessun retry con rebind. La deadline acquisizione
vale 30 s; una transazione storage gia iniziata termina prima del cleanup,
senza kill durante il commit. Cleanup oltre 10 s viene dichiarato non sicuro,
mai promosso automaticamente a riuscito.

Fra scatti vengono verificati GPIO rail bassi, use count regolatori zero,
runtime_status suspended, CKO enable/prepare zero e taint zero. I consumer
restano associati al modulo durante l'inattivita; il cleanup finale esegue
unbind/rmmod una sola volta. Questi controlli integrati non sostituiscono ne
indeboliscono `camera-safe-check.sh`, che resta congelato e richiede RAM senza
mount interno e modulo rimosso.

Galleria: RAW frame 10, RAW frame 1 per confronto AEC/AWB, miniatura RGB565 e
record binario v1 privato con SHA-256 dei RAW, controlli riletti, tempi monotoni,
ora UTC soltanto se il marker U25 e coerente. Conversione BT.601 limited,
senza schiarimento o sharpening. I due RAW portano il limite pratico a circa
26 foto entro 32 MiB (massimo logico 32); niente cancellazione automatica.
File corti, hash errati e miniature discordanti vengono esclusi e contati
come corrotti, senza impedire l'accesso alle altre foto. Record parziali
consumano quota e non sono cancellati automaticamente.

C2 usa `/persist/radio4g-data/camera/v1/`, lock e identificazione U27,
riserva minima 64 MiB, fsync, rename della directory completa, rilettura/hash,
sync e verifica mount ro prima del successo. Un fallimento del ritorno ro
nega il successo e blocca nuove acquisizioni. La UI sospende audio/scanner
prima di Scatta/Test barre; galleria e foto non interrompono l'ascolto.
Standby durante scatto annulla e attende sicurezza; timeout luminosita e
arresto attendono la camera. I numeri delle pagine U27 sono invariati e una
pagina camera viene salvata come Impostazioni, compatibile col rollback.

Verifiche offline: build host/ARM, API ARM eseguita in QEMU; 40 test preesistenti
passati; contratti camera con tre scatti, dieci riavvii client UI, timeout 30 s,
annullamento, blocco post-finale e riavvio servizio; archivio con buffer corto,
quota, riserva, errore begin/end e crash prima/dopo rename. Tutti i sei RAW
ram24 sono passati nel convertitore di produzione e in LVGL, con confronto
BT.601 floating-point entro la quantizzazione RGB565 e viste anteprima,
galleria, 1:1 e dettagli. Evidenze offline sotto `firmware/ui-prototype/`:
`camera-ctest.log`, `camera-final-tests.log`, `camera-last-tests.log`,
`camera-render-r6/`, `camera-r6-tests.log`, manifesti e SHA256SUMS dei bundle. I due initramfs sono
riprodotti byte-identici in `camera-bundle-r8-repro/`; anche zImage,
config e moduli coincidono con la seconda compilazione indipendente.
Il riesame finale preserva lo scorrimento durante aggiornamenti asincroni
e mantiene il polling cleanup audio prima dell'attesa finale camera.

Verifiche specifiche della candidata anteprima r10: compilati servizio,
helper V4L2 e UI ARM, API UI eseguita con QEMU; compilati servizio/helper
e simulatore host. Il contratto isolato del servizio copre start/stop
dell'anteprima, passaggio anteprima -> scatto, scatti ripetuti, annullamento,
cleanup e blocco al riavvio. Sei RAW ram24 sono stati riconvertiti e
renderizzati in LVGL. Sintassi shell/Python e SHA-256 del tar RAM verificati.
Il test host usa una camera simulata: frequenza dei frame, resa in movimento,
touch durante lo streaming, temperatura e rail durante lo stream richiedono
ancora prova fisica. Il servizio r10 e stato avviato live senza bind;
l'anteprima r10 non e stata avviata live.

| Artefatto | Byte | CRC U-Boot |
| --- | ---: | --- |
| zImage C1/C2 | 5089864 | `ee10e708` |
| DTB C1/C2 | 40185 | `aa56399d` |
| initramfs C1 r8 | 17980102 | `e5f7ea8d` |
| initramfs C2 r8 | 17980063 | `13c53cc1` |

C1 RAM: usare i tre file `c1/`, bootargs RAM senza `radio4g.uuid`, CRC e
preflight; attivare il boardctl con la procedura corrente e verificare stato
sicuro. `radio4g-camera-lab 600` avvia servizio RAM e UI; il catalogo DAB
qualificato e copiato in /run senza montare eMMC. Da Impostazioni -> Camera,
provare scena e barre; ripetere almeno 20 scatti nello stesso bind. Concludi
test disattiva definitivamente il sensore, lasciando le foto consultabili.
Prima di qualsiasi nuova prova fisica: verificare radio e COM8, armare cattura,
poi chiedere POR all'operatore. Il test C1 r8 limitato e descritto sopra.

C2 r8 ha usato `stage.sh`: identifica soltanto p10, verifica
hash e spazio, ferma UI, copia trio/app in una nuova directory bundle, ritorna
ro e rilegge hash. L'app C2 usa un proprio root versionato; `/persist/app`
precedente resta disponibile al vecchio sistema. `recovery.json` conserva il
percorso di rollback coordinato: dopo printenv registrato, selezione temporanea
`radio4g_path` del nuovo bundle e `run bootcmd`, senza saveenv. Ripristinare il
vecchio path dopo reboot ripristina anche il vecchio root applicativo. P6 e
bootloader non vengono scritti. Lo staging e stato autorizzato dopo la prova
C1 limitata e la richiesta dell'utente di passare a C2.

Confidenza alta sui gate C2 live sopra e sui contratti offline; non ancora
qualificata l'anteprima in movimento. Prossimo discriminante: nuovo POR
con il fix del servizio impacchettato nell'initramfs, poi prova
anteprima/scatto sul display con la candidata. Restano esposizione e
nitidezza in altre luci,
regressioni Wi-Fi/BT/CD e rollback. Oops storico, autofocus e 5 MP restano
non risolti o non qualificati.

Sono preparati due bundle coordinati. Il primo include gia UI camera e galleria
locale, evitando il trasferimento delle foto al PC. Il secondo chiude uso
ripetuto, persistenza e integrazione finale; la divisione e motivata anche
dall'Oops storico al rebind, non soltanto dalla dimensione della UI.

| Bundle | Contenuto | Gate prima della promozione |
| --- | --- | --- |
| C1 Camera Lab | Kernel con HREF corretto fisso e readback, DTB/modulo/userspace coerenti, UI Scatta/Test barre, anteprima e galleria temporanea sulla radio, diagnostica locale | POR, scena/barre, sequenza di scatti nello stesso bind, autosuspend/rail, nessun mount interno nel collaudo RAM, regressioni integrate e cleanup |
| C2 Camera integrata | Galleria persistente sulla p10 identificata, riapertura pagina e riavvio app sicuri, gestione errori/standby/arresto, qualifica esposizione e risoluzioni effettivamente provate | POR ripetuti, immagini in luce buona/scarsa, durata/scatti ripetuti, integrita archivio dopo riavvio, rollback sistema/app e regressioni |

### Sistema coerente e fix

Non installare ram24 sopra il sistema persistente per sola numerazione della
release. C1 deve integrare la camera nella baseline corrente RTC/U24/U27 e
nella app corrente comprensiva delle funzioni DAB, conservandone manifesti,
configurazione, DTB e contenuti userspace. Servono kernel, modulo OV5640 e
initramfs ricostruiti insieme: non e un aggiornamento della sola app.
Verificare esplicitamente compat time32, UART5 PIO, TinyALSA SYNC_PTR, audio,
Wi-Fi/BT, display/touch, CD/microSD, RTC e persistenza U27.

La prima correzione fissa riproduce esattamente l'inversione CSI0 parallelo
UYVY provata da ram24, circoscritta alla board e al percorso camera; eliminare
il comando diagnostico scrivibile 0/1. Conservare readback atteso
`CSI_SENS_CONF=04008a02`, ID prima delle tabelle e dump utili. Non correggere
contemporaneamente DT e sensore: una doppia inversione annullerebbe il fix.
Una futura espressione tramite proprieta DT/quirk deve prima dimostrare la
stessa configurazione effettiva. Non cambiare PCLK, VSYNC, ordine bit o rail.

Produrre un bundle versionato con trio di boot, modulo, app, servizio camera,
manifesto delle differenze rispetto alle baseline, SHA-256 e CRC. Prima prova
in RAM; staging persistente solo dopo i gate, in una directory nuova della
sola p10 identificata, conservando vecchio trio, app e p6 rescue. Commutazione
temporanea di boot prima dell'eventuale selezione persistente; rollback deve
riportare insieme sistema e app compatibili. La presente progettazione non
esegue scritture eMMC o cambiamenti U-Boot.

### Ciclo di vita e sicurezza

Un servizio camera dedicato e proprietario di V4L2/media graph; la UI invia
richieste asincrone con identificativo e legge stato/risultato. Niente ioctl,
attese di acquisizione o scritture storage nel thread LVGL. Nessun caricamento
automatico del sensore all'avvio; la galleria funziona anche a camera spenta.

Stati: non inizializzata -> pronta -> acquisizione -> pronta; errore grave ->
bloccata fino al POR. Un solo bind per boot. Fra scatti usare stream-off,
rilascio buffer/descrittori e runtime PM; verificare rail inattive e clock
rilasciato, mantenendo il modulo caricato. Uscire dalla pagina non esegue
unbind. La stessa app/servizio deve consentire scatti ripetuti senza creare
un nuovo media graph. Questo percorso e da collaudare: i sei stream ram24
costituiscono solo un primo precedente.

C1 consente una sessione di collaudo per boot: conclusione esplicita con
cleanup definitivo, unbind/rmmod una sola volta e nuovi scatti bloccati fino
al POR; le foto restano consultabili. C2 deve rendere sicuri anche riavvio
della sola UI, riapertura pagina e arresto del servizio senza rebind cieco.
Il servizio puo vivere oltre la UI, con sessione di acquisizione rilasciata;
un arresto definitivo invalida la camera fino al reboot. Non dichiarare
risolto l'Oops finche non esiste una correzione e una prova dedicate.

Separare il controllo integrato di inattivita (modulo ancora legato, nessuno
stream, rail off) dal safe-check RAM storico (modulo rimosso, storage non
montato). Non indebolire gli script congelati. Deadline complessiva iniziale
30 s per scatto, annullamento e chiusura controllata; timeout/Oops/taint o
rail non sicure bloccano ulteriori acquisizioni. Standby/arresto attendono
stop stream, ripristino pattern, chiusura storage e stato sicuro verificato.

### Immagini, galleria e qualita

Prima risoluzione 640x480 UYVY, gia provata. Ogni scatto deve essere fresco,
con buffer di dimensione verificata e periodo di assestamento AEC/AWB
misurato; confrontare almeno il primo frame e frame successivi prima di
scegliere il numero da scartare. Mostrare subito il risultato sul display,
convertito UYVY -> RGB565 senza alterare l'originale. Usare matrice/range
colorimetrici dichiarati e verificati con barre e conversione PC: il successo
del PNG ram24 non basta a qualificare il nuovo renderer LVGL.

C1 conserva fino a 32 scatti in RAM sotto `/run/radio4g-camera/`, con limite
32 MiB: raw originale, miniatura e metadati (dimensioni, formato, controlli,
tempo monotono, ora attendibile se disponibile, hash, build e tipo scena/barre).
Mostrare "Foto temporanee: si cancellano spegnendo" e lo spazio disponibile.
Nessuna cancellazione automatica quando piena: consentire eliminazione
esplicita. C2 usa `/persist/radio4g-data/camera/v1/`, stessa quota iniziale e
riserva minima 64 MiB per sistema/aggiornamenti, verificata prima di scrivere.
La quota e un limite di progetto, da confrontare con lo spazio live.

In C2 riusare il lock delle transazioni U27: identificazione p10, remount rw
limitato al salvataggio, file temporanei, hash, fsync file/directory, rename
atomico, sync e ritorno ro verificato prima di "Foto salvata". Non cambiare
schema o contenuti di preferenze, Wi-Fi e bond. Recuperare solo record completi
all'avvio; file parziali/corrotti danno un errore leggibile senza bloccare UI.
La galleria resta in sola lettura durante consultazione; eliminazione con
conferma e transazione analoga. RAW+miniatura evita una nuova dipendenza JPEG
e conserva i dati per diagnosi; esportazione JPEG e video sono successive.

Controlli iniziali: automatici del sensore e test barre. Il sorgente OV5640
locale espone esposizione, guadagno analogico, AWB, anti-flicker, orientamento
e pattern; interrogare e rileggere i controlli effettivi, senza attribuire
unita inventate a `V4L2_CID_EXPOSURE`. Impostazioni manuali avanzate soltanto
dopo prova live, con reset esplicito ai valori qualificati. Non promettere
autofocus: il driver esaminato non espone un controllo focus e l'attuatore
del modulo montato non e identificato. Nessuna modifica meccanica della lente.

La nitidezza si valuta su testo/oggetti fermi a distanze annotate e luce
sufficiente, a scala 1:1; distinguere sfocatura ottica, mosso, rumore e resa
del display. Evitare filtri automatici di schiarimento/nitidezza che
nascondano il dato originale. Provare 720p o altre risoluzioni solo dopo VGA,
interrogando i modi reali e verificando stride, buffer, CMA, tempi e renderer.
La specifica commerciale 5 MP non promuove quei modi sul percorso DVP.

### Collaudo richiesto

1. Offline: confronto baseline completo; build ARM/modulo coerenti, DT,
   manifesto e riproducibilita; conversione delle sei foto ram24 nel renderer
   UI con geometria/colori verificati. Test dei contratti di timeout,
   cancellazione, buffer corto, galleria piena/corrotta e cleanup.
2. C1 da POR: tre CRC, preflight, identita, HREF fisso, scena illuminata e
   barre riconoscibili sul pannello, almeno 20 scatti nello stesso bind,
   alternanza scena/barre e ritorno alla scena; nessuna immagine obsoleta.
3. Stato sicuro: inattivita fra gli scatti, uscita pagina, timeout e stop;
   cleanup finale unico, taint zero. Un errore non comporta retry con rebind.
4. C2: dieci aperture/chiusure pagina e riavvii UI, tre POR, galleria ancora
   integra, niente attivazione sensore all'avvio, limiti spazio e arresto
   durante acquisizione/salvataggio. Crash/power-loss simulati offline;
   spegnimento brusco su eMMC non e incluso automaticamente nel collaudo.
5. Regredire display/touch/manopole, FM/DAB, Web/BT e CD/microSD nei percorsi
   gia qualificati e disponibili; RTC/U27 e update/rollback restano validi.
   C1 ferma l'audio prima della cattura, dichiarandolo nella UI, e non fa
   autoplay dopo lo scatto. Consultare la galleria non ferma l'audio.

La promozione finale deve indicare risoluzioni, luce/distanze e funzioni
realmente provate. "Camera collaudata" non significa automaticamente video,
autofocus, 5 MP o tutte le condizioni di illuminazione. I risultati C1/C2
andranno riportati qui e nella matrice, con i limiti residui.

## Stato storico e prove

Il boot RAM del 2026-09-28 con `ram16-camera-photo-dualrail-final` ha chiuso
l'identita hardware: la correzione CLKO1 da GPIO_0 a GPIO_5 ha ripristinato
SCCB, il chip ha risposto a `0x300a/0x300b` come OV5640 e il sensore e comparso
nel media graph. La prima cattura ha poi trovato due difetti software: il
driver OV5640 non esponeva `get_mbus_config()` richiesto da i.MX IPU e lo script
usava il comando `timeout`, assente dall'initramfs.

La candidata `ram17-camera-photo-mbus-final` conserva integralmente
kernel, DTB, rail, clock, SCCB e gate d'identita di ram16. Aggiunge soltanto la
propagazione dei flag del bus DT al CSI, un watchdog shell senza dipendenze e
il cleanup con unbind I2C prima di `rmmod`. Una prova incrementale live ha
acquisito dieci frame VGA UYVY, esattamente 6144000 byte, SHA-256
`e77d2752349f5111fd4d5efb581acc41b6a839b24c79bbf679b5087d4057d5d4`.
Il caricamento incrementale ha impostato il taint out-of-tree: questa prova
valida ID, negoziazione del graph e completamenti DMA, ma il successivo esame
del frame grigio impedisce di considerarla prova dei pixel DVP corretti.

Il 2026-09-28 la candidata ram17 completa e stata inoltre trasferita e avviata
da POR. I tre CRC U-Boot hanno coinciso con il manifesto; Linux 6.18.52 ha
avviato l'initramfs senza mount eMMC, con modulo OV5640 in-tree e
`tainted=0`. `camera-preflight.sh` e `camera-safe-check.sh` hanno confermato
CMA 128 MiB, rail camera non richieste e GPIO enable bassi. La radio e stata
spenta prima di `camera-start.sh`: questo boot chiude il gate di integrita e
stato iniziale, ma non aggiunge una foto ne sostituisce il gate end-to-end.

Nel boot successivo ram17 ha superato nuovamente CRC, preflight, identity gate e
ha catturato dieci frame freschi. L'export del decimo frame e arrivato fino al
marker finale con cleanup riuscito, ma il decoder host lo ha correttamente
rifiutato: il printk asincrono `random: crng init done` si era inserito nel mezzo
di una riga base64. Un retry nello stesso boot, dopo unbind/rebind, ha poi
prodotto un Oops nel core V4L2 `prepare_ext_ctrls`; quel boot e stato invalidato
e richiede POR, non ulteriori retry.

Il payload della prima cattura ram17 e stato recuperato forensicamente dal
transcript eliminando esclusivamente la riga printk osservata: lunghezza e
SHA-256 coincidono con quelli dichiarati dal target. Il PNG e stato realmente
aperto sul PC, ma non mostra una scena: e quasi uniforme grigio, con soli sette
valori byte fra 123 e 129 e leggere bande orizzontali. E quindi una foto
autentica ma non valida per il collaudo. I dieci completamenti DMA non bastano
a dimostrare che i pixel del sensore abbiano attraversato correttamente DVP/CSI.

La candidata `ram19-camera-photo-pattern-final` mantiene byte-identici kernel,
DTB e modulo OV5640 di ram17/ram18 e cambia soltanto l'initramfs. Integra il fix
seriale ram18 e, nello stesso bind, acquisisce prima dieci frame della scena e
poi dieci frame con le barre colore generate internamente dall'OV5640. Esporta
gli ultimi due frame con hash indipendenti, apre entrambi i PNG e conclude con
un solo cleanup. Il confronto e discriminante: barre corrette con scena grigia
localizzano il problema nel ramo ottico/configurazione sensore; entrambe grigie
localizzano il problema nel percorso DVP/CSI. Il decoder resta fail-closed.
Ram19 e riproducibile byte-per-byte. Il test da POR ha verificato entrambi gli
export e aperto i PNG: la scena contiene cinque valori fra 125 e 129 e il
pattern e interamente 128. Anche il frame richiesto come pattern e grigio: una spiegazione solo ottica
e insufficiente. Il successivo ram20 ha confermato il registro pattern ma non
i pixel, come descritto sotto. Il cleanup ram19 ha rimosso il modulo, lasciato
entrambe le rail a zero consumer, eMMC non montata e `tainted=0`. Non eseguire
unbind/rebind nello stesso boot.

Nella precedente fase ram15 la diagnosi live aveva usato, soltanto in `/tmp`,
un modulo con la sequenza GPIO dei driver NXP legacy, tre letture ID e una pausa
limitata per misure. Il log aveva
confermato XCLK 24 MHz nel clock framework, PWDN fisico basso e RESETn fisico
alto; tutte e tre le letture di `0x300a` hanno ricevuto NACK. Anche la prova con
5V_CAM contemporaneamente alta non ha cambiato il risultato. Una lettura
forzata `I2C_RDWR` a `0x3c` ha fallito e la scansione alimentata non ha trovato
indirizzi camera alternativi. Ogni prova si e conclusa con entrambe le rail
basse, modulo rimosso e `tainted=0`.

La candidata integra la sequenza legacy, il minimo `t4` di 20 ms, tre tentativi
e letture SCCB separate da STOP, ma nessun codice diagnostico. Seleziona
esplicitamente `CKO2 <- OSC24M` nel DT. Non e una camera USB/UVC: usa DVP/CSI.

La ricerca ha chiuso interfaccia e modello del sensore sull'unita osservata:

```text
OV564x DVP 8 bit @ 0x3c -> J56 -> IPU1 CSI0 -> V4L2
```

CleO-CAM1 indica OV5640, mentre il riferimento RN_CB etichetta OV5642 per il
ramo parallelo. La lettura live `0x300a/0x300b` ha risolto la discordanza per
questa radio: il sensore montato risponde come OV5640. La conferma precedente
di modulo, flat e orientamento non era da sola sufficiente a identificarlo.

## Risultato live ram20 e candidata ram21

La sessione live e in
`firmware/evidence/serial/2026-09-30T-module6-ram20-camera-register-audit-live-transfer2/`.
Da POR i CRC U-Boot kernel `b1bc4719`, initramfs `0d8cab36` e DTB
`c310b81b` hanno coinciso. Preflight e safe-check sono passati con rail
spente, 128 MiB CMA, nessun mount eMMC e `tainted=0`. Il probe ha letto
OV5640 con XCLK 24 MHz e il media graph ha avuto un solo bind.

Nello stesso bind la scena e le barre interne sono state acquisite ed esportate
come due UYVY da 614400 byte; lunghezze e SHA-256 host coincidono col target.
La scena e una trama di bande orizzontali e due regioni, senza oggetti
riconoscibili; range byte 103..138, 35 valori. Il pattern e interamente `0x80`.
Il fatto piu discriminante e che **tutti** i 153600 gruppi UYVY della scena
contengono quattro byte uguali. Y, U e V hanno distribuzioni identiche: non e
un'immagine UYVY credibile, anche se la sola variazione di range aveva
inizialmente superato il filtro host. Quel filtro ora respinge anche quartetti
sempre identici; il raw ram20 riprodotto passa al nuovo esito
`FAIL_IDENTICAL_UYVY_LANES`.

Il readback sotto runtime PM durante entrambi gli stream conferma
`300e=18`, `3017=7f`, `3018=fc`, VGA, `4300=3f`, `4730=00`, `4740=22`,
`501f=00`, e `503d=00` per scena / `84` per barre. Il driver riferisce bus 8,
shift 0, flags `0x55`; CSI `SENS_CONF=04008a00` e `TST_CTRL=00000000` in
entrambe le catture. Il test pattern e dunque stato programmato e letto, ma
non compare nella memoria. Questo esclude una mancata scrittura del controllo
come causa sufficiente. Non distingue ancora tra pin DVP non corrispondenti,
campionamento e trattamento dei componenti nell'IPU. Il cleanup ha lasciato
modulo rimosso, rail a zero consumer, eMMC non montata, safe-check riuscito e
`tainted=0`.

La [logica `requires_passthrough()` di Linux 6.18](https://raw.githubusercontent.com/torvalds/linux/v6.18/drivers/staging/media/imx/imx-media-csi.c)
fa elaborare l'UYVY parallelo a 8 bit dall'IPU prima della scrittura IDMAC.
**Ram21** cambia soltanto questo ramo: con lo stesso stream UYVY usa il
passthrough CSI/SMFC verso IDMAC e chiede `UYVY8_2X8` al pad di uscita CSI.
Sensore, rail, pinmux, clock, formato d'ingresso e polarita restano quelli
collaudati da ram20. Se barre/scena diventano leggibili, il trattamento IPU e
la differenza discriminante; se rimangono grigie, cercare prima dei buffer
nella connessione DVP o nel campionamento. Un errore di graph/formato e un
terzo esito, da diagnosticare nel transcript, non prova alcuna ipotesi fisica.

Ram21 e in
`firmware/ram-test-6.18/artifacts-ram21-camera-csi-passthrough/`; build
`bash tools/ram-test-6.18/camera/build-ram21.sh`. Config e DTB sono identici
a ram20; nell'initramfs cambia solo `camera-capture.sh`. Il modulo OV5640 e
identico al ram20. La build ARM, `check-dt.sh`, hash, verifica payload e 12
test host passano; un rebuild indipendente e byte-identico.

| Artefatto | Byte | CRC U-Boot |
| --- | ---: | --- |
| zImage | 5076752 | 2b556a00 |
| initramfs.cpio.gz | 17985192 | 95ec5922 |
| board.dtb | 40072 | c310b81b |

Sequenza usata nel boot ram21, dopo **POR fisico** e trasferimento della terna
con i tre CRC verificati:

```text
crc32 0x12000000 0x004d7710
crc32 0x12c00000 0x01126ea8
crc32 0x18000000 0x00009c88
setenv bootargs 'console=ttymxc3,115200n8 earlycon rdinit=/init'
bootz 0x12000000 0x12c00000:0x01126ea8 0x18000000
```

Sono seguiti un solo `camera-preflight.sh`, `camera-start.sh
CAMERA_PREFLIGHT_OK` e `capture-camera` host, con graph, due frame,
visualizzazione e cleanup verificati.
Ram21 e stata poi trasferita da POR: tre CRC coincidenti, Linux RAM, preflight
e safe-check riusciti, ID OV5640 e graph negoziato. Dieci frame scena e dieci
barre interne sono stati acquisiti in un solo bind e i due raw da 614400 byte
sono stati esportati con SHA-256 coerente. Le barre restano uniformi: con il
passthrough, U e sempre `0x00` e Y/V sono sempre `0x80`. Nella scena U resta
`0x00` e Y/V coincidono (114..129). I PNG aperti mostrano verde uniforme/bande,
non una foto o barre. Questo **non** corregge il guasto e l'uscita non e un
UYVY credibile: puo essere un effetto dell'impacchettamento generic CSI/IDMAC.
`503d=84` e ancora confermato. Cleanup, safe-check, rail e taint sono corretti;
eMMC non montata. Nessun rebind in questo boot. La stessa directory di evidenza
contiene la nuova coppia con token `d773ea1ef4b2a93e`.

### Candidata ram22: matrice DVP in un solo boot

Le considerazioni successive al frame ram20 mettono in priorita il confronto
fra fronte PCLK del sensore e CSI e l'ordine dati DVP. Sono ipotesi, non una
diagnosi provata: `4740=22` segnala PCLK attivo alto nel sensore, mentre
`CSI_SENS_CONF=04008a00` ha il bit PIX_CLK_POL a zero; il codice i.MX
[associa quel bit al campionamento su fronte di discesa](https://codebrowser.dev/linux/linux/drivers/gpu/ipu-v3/ipu-csi.c.html).
Il [datasheet OV5640](https://s1-dl.theimagingsource.com/api/2.5/packages/publication/sensor-omnivision/ov5640/98284436-e865-5de5-a517-7a514df571b6/ov5640_1.0.en_US.pdf)
documenta `4740[5]` per la polarita PCLK e `4745[2:0]` per ordine del bus e
inversione dei bit. Il rapporto elettrico effettivo fra i fronti non e stato
misurato; un byte identico su quattro lane UYVY potrebbe ancora derivare dalla
gestione del formato nell'IPU. Ram21 discrimina prima quel ramo.

La candidata `ram22-camera-dvp-diagnostic` e costruita offline sul percorso
CSI originale ram20, con kernel e DTB byte-identici. Ram21 ha acquisito frame
ma il generic passthrough ha imposto U sempre a zero: non offre un riferimento
UYVY interpretabile per la matrice. Ram22 mantiene quindi il formato CSI/IDMAC
originale e cambia solo il comportamento DVP del sensore fra gli stream.

Il modulo OV5640 espone `dvp_diag_mode` (0..4) in sysfs. A ogni stream-on, con
runtime PM e mutex del driver, cambia solo `4740[5]` o `4745[2:0]`, legge
entrambi i registri e interrompe la cattura se il readback diverge. Sei batch
da dieci frame ciascuno usano lo stesso bind, lo stesso graph e le barre
interne: riferimento normale, PCLK invertito, `4745=02`, `4745=04`, bit order
invertito (`4745=01`), e infine riferimento ripristinato. Il test modifica il
fronte relativo sul lato sensore; non equivale a una misura della forma d'onda
su J56. Ogni ultimo frame viene esportato con SHA-256, conservato come raw e
PNG, analizzato per componenti e ispezionato visivamente. Il confronto
iniziale/finale rileva anche effetti persistenti. Un solo cleanup chiude il
bind e spegne entrambe le rail; niente retry dopo unbind nello stesso boot.

La prova e discriminante solo se ogni stream completa, il pattern `503d=84`
e i registri DVP sono riletti correttamente. Se un'unica variante mostra barre
leggibili, ripetere quel modo e cercare una configurazione stabile; se nessuna
lo fa, indagare con misura elettrica PCLK/HREF/VSYNC e continuita/fan-out
D[9:2], senza reinterpretare i nomi `CAM_DOUTx` come pin die. L'assenza di
barre in tutte le varianti non dimostra da sola un difetto hardware.

Build: `bash tools/ram-test-6.18/camera/build-ram22.sh`. Il pacchetto e in
`firmware/ram-test-6.18/artifacts-ram22-camera-dvp-diagnostic/`. Il comando
host previsto, dopo preflight e start, e `capture-camera-diagnostic`. La build
usa zImage ram20 byte-identico e DTB invariato. CRC previsti: kernel
`b1bc4719` (5076712 byte), initramfs `2775a326` (17986587 byte), DTB
`c310b81b` (40072 byte).

Il test live ram22 e stato eseguito da POR con tutti e tre i CRC coincidenti.
Preflight e safe-check iniziale sono passati, con rail non richieste e CMA
128 MiB; l'OV5640 e stato identificato prima delle tabelle. `dvp_diag_mode`
era presente e inizialmente zero. Sei batch da dieci frame hanno completato
nello stesso bind, con readback e `503d=84` durante le barre. I sei raw da
614400 byte sono stati esportati con SHA-256 coerente, convertiti in PNG e
ispezionati. Ogni byte di ciascun frame e identico:

| Modo | `4740` / `4745` letti | Byte raw | Esito |
| --- | --- | --- | --- |
| baseline | `22` / `00` | `80` | uniforme |
| pclk_flip | `02` / `00` | `80` | identico alla baseline |
| order_02 | `22` / `02` | `20` | uniforme |
| order_04 | `22` / `04` | `00` | uniforme |
| bit_reverse | `22` / `01` | `00` | uniforme |
| restored | `22` / `00` | `80` | identico alla baseline |

L'evidenza e in
`firmware/evidence/serial/2026-09-30T-module6-ram22-camera-dvp-diagnostic-live/`.
Il gate host ha respinto tutti i frame per uniformita. Il cleanup target e
riuscito, `SAFE_STATUS=0`, `TAINT=0`, rail senza consumer ed eMMC non montata.
La differenza `80`/`20`/`00` prova che `4745` influenza il byte catturato,
mentre il solo cambio di polarita `4740[5]` non ha effetto visibile. Nessuna
variante produce il pattern; non e dimostrato se l'ingresso CSI vede dati DVP
statici, se il sensore emette un valore statico oppure se il percorso IPU
maschera i pixel. Il prossimo test discriminante richiede osservare PCLK,
HREF, VSYNC e piu linee DVP su J56 durante il pattern, oppure un controllo
positivo con generatore interno CSI nel kernel, prima di cambiare ancora
polarita o `data-shift` per ipotesi.

### Candidata ram23: controllo positivo interno al CSI

Non e disponibile un oscilloscopio o analizzatore logico per J56. La candidata
`ram23-camera-csi-internal-testgen` e pronta offline per un controllo a valle.
Mantiene DTB, configurazione kernel, initramfs, modulo OV5640, media graph e
script byte-identici a ram20; cambia solo `ipu-csi.c` nel kernel. Durante i
due stream scena/pattern abilita su CSI0 il generatore interno con due valori
RGB alternati e divisore del clock IPU per 24 MHz. Legge `CSI_TST_CTRL` dopo
la scrittura e disabilita il generatore a ogni stream-off. Registro, campi RGB
e divisore seguono
[l'implementazione NXP legacy di `ipu_csi_set_test_generator()`](https://coral.googlesource.com/linux-imx/+/refs/tags/4-2/drivers/gpu/imx/ipu-v3/ipu-csi.c#481).
Il generatore nasce nel CSI, dopo l'ingresso DVP: raw diversi fra i due
stream sarebbero un controllo positivo del percorso CSI/IPU/DMA. Un output
ancora uniforme e identico non prova da solo un difetto IPU, poiche il
generatore emette RGB mentre il graph resta UYVY; occorrerebbe considerare
anche la conversione di formato e i vincoli del testgen. E una prova
diagnostica RAM, non una configurazione camera da promuovere.

Build `bash tools/ram-test-6.18/camera/build-ram23.sh`; artefatti locali in
`firmware/ram-test-6.18/artifacts-ram23-camera-csi-internal-testgen/`.
La build ARM, verifica del pacchetto e rebuild byte-identico passano. CRC
previsti: kernel `7648fe3e` (5076816 byte), initramfs ram20 `0d8cab36`
(17985239 byte), DTB `c310b81b` (40072 byte). Richiede nuovo POR fisico e
`capture-camera` con lo stesso gate e cleanup ram20; **non e ancora live**.

## Audit hardware e progetto ram20/ram24

### Riesame diretto CleO e candidata ram24 HREF

Il PDF locale `firmware/reference/camera/DS_CleO-Camera.pdf` e stato riletto,
inclusa ispezione grafica ingrandita di pagina 8. SHA-256 ricalcolato:
`fce123903245ed6efdc3e06ccbc12ae54ab1e511140b2cc224e467728b31e3e6`,
uguale a quello gia registrato: non e una nuova fonte o una nuova identificazione.
Pagine 1-2 descrivono OV5640/CleO-CAM1; l'ID live `0x5640` resta acquisito.
Pagina 4 distingue CN3 (verso CleO) da CN13 (verso il modulo sensore).

Tracciamento del **progetto**, non misura di continuita della radio:
`C` = CleO pp. 4-5 tabella 2 e p. 8 figura 3;
`B` = RN_BOARD `hardware/10. Board/10.4 rn_board.pdf`, fogli 7 e 23;
`N` = `hardware/3. DOC_17LK10401B_RN_BOARD_V4/OTHER/NEUTRAL-RN_BOARD_04.txt`,
record `NET`, `N_PIN` dei segnali/resistenze riportati;
`D` = `firmware/ram-test-6.18/android-original-audit.dts`, `ipu1grp-2`
(phandle `0x1f`), e `tools/ram-test-6.18/common/imx6dl-radionovelli-ram.dts`,
`cameraparallelgrp`/`cameracontrolslegacygrp`/`cameraxclkgrp`.

| Segnale CleO | CN3 (C) | CN13 (C) | J56 (B,N) | R / J43 (B,N) | Pinmux Linux (D), limite della prova |
| --- | ---: | ---: | ---: | --- | --- |
| CAM_D0 | 6 | 19 | 19 | R681 / 82 | gruppo CSI0 DATA12..19; associazione individuale SoM non provata |
| CAM_D1 | 4 | 21 | 21 | R680 / 80 | stesso gruppo, associazione individuale non provata |
| CAM_D2 | 3 | 22 | 22 | R687 / 89 | stesso gruppo, associazione individuale non provata |
| CAM_D3 | 5 | 20 | 20 | R684 / 88 | stesso gruppo, associazione individuale non provata |
| CAM_D4 | 7 | 18 | 18 | R683 / 86 | stesso gruppo, associazione individuale non provata |
| CAM_D5 | 9 | 16 | 16 | R686 / 85 | stesso gruppo, associazione individuale non provata |
| CAM_D6 | 11 | 14 | 14 | R685 / 81 | stesso gruppo, associazione individuale non provata |
| CAM_D7 | 13 | 12 | 12 | R682 / 84 | stesso gruppo, associazione individuale non provata |
| CAM_PCLK | 8 | 17 | 17 | diretto / 96 | CSI0_PIXCLK -> IPU1_CSI0_PIXCLK |
| CAM_HD | 16 | 9 | 9 | diretto / 90 | CSI0_MCLK -> IPU1_CSI0_HSYNC |
| CAM_VD | 18 | 7 | 7 | diretto / 97 | CSI0_VSYNC -> IPU1_CSI0_VSYNC |
| CAM_XCLK | 12 | 13 | 13 | J42-99, non J43 | GPIO_5 -> CCM_CLKO1, tuple Android 230/600 |
| CAM_PWDN | 17 | 8 | 8 | diretto / 49 | CSI0_DATA_EN -> GPIO5_IO20 |
| RESETn | 19 | 6 | 6 | diretto / 93 | CSI0_DAT6 -> GPIO5_IO24 |
| I2C0_SCL (nome CleO) | 20 | 5 | 5 | R123 / 4, I2C1_SCL | controller I2C1 della radio |
| I2C0_SDA (nome CleO) | 22 | 3 | 3 | R132 / 2, I2C1_SDA | controller I2C1 della radio |
| PWM0 | 1 | assente | 24 | diretto / 98 | non pilotato nella baseline |
| CAM_5V | 2,21 | nessuna connessione diretta | 23,4 | rail Q69/Q70, non bus CSI | su CleO alimenta LED, non CN13 |
| CAM_3V3 | 14,15 | 11 diretto; 10/4 via LDO | 11,10 | rail Q71/Q72, non bus CSI | CN13-10 = CAM_1V2, CN13-4 = CAM_2V8 |
| GND | 10,23,24 | 15,2; pin 0 schermo | 15,2,1 | massa | CN13-1/23/24 disegnati NC |

I nomi D0..7 sono etichette di net **fra connettori**. La figura 3 non contiene
un simbolo OV5640 con pad del die: non dimostra ne D[7:0] ne D[9:2].
CN3 e J56 hanno numerazione speculare per funzione; CN13 riusa la numerazione
dei segnali J56 ma **non** il pinout delle alimentazioni. Non si deve quindi
dedurre che J56 sia collegato direttamente a CN13. Il flat/unita non e stato
misurato. La figura mostra anche CAM_PWDN collegato a GND sull'adattatore,
mentre la tabella CN3 lo descrive come ingresso attivo alto; CN13-10 reca
l'etichetta `1V8` ma la net e `CAM_1V2`. Queste contraddizioni del riferimento
restano distinte dalla popolazione osservata e non autorizzano modifiche ai rail.

Il riferimento `hardware/10. Board/10.5 RN_CB.DSN` contiene i nomi
CSI0_DAT12..19 e le etichette parallelo OV5642/MIPI OV5640; il PDF
`10.6 rn_cb.pdf` non fornisce lo schema completo del SoM. La catena B/N chiude
J56 -> resistenze -> J43; D chiude la selezione software dei pad. La relazione
fisica individuale J43 -> pad SoM resta un anello non provato. Per questo la
tabella non attribuisce arbitrariamente CAM_D0 a DATA12. Nessuna correzione
di bit-order o `data-shift` discende dal riesame CleO.

**Ipotesi discriminante ram24:** acquisizione dell'intervallo non attivo HREF.
Il [datasheet OV5640 v2.03, tabella 7-18, pp. 7-36/37](https://docs1.toradex.com/103996-omnivision-ov5640-datasheet.pdf)
descrive il valore di blanking `0x200` e le permutazioni di `4745`.
Assumendo temporaneamente il collegamento canonico D[9:2], un dato costante
a die `0x200` predice esattamente ram22: normale `80`, rotazione destra 2
(`4745=02`) `20`, rotazione sinistra 2 (`04`) `00`, inversione bit (`01`) `00`.
Il solo cambio PCLK lascia invariato un dato statico. Questa e una spiegazione
condizionale dei risultati ram20-22, **non** la prova del fan-out o del blanking:
`4730=00` disabilita CCIR656, e il comportamento del blanking in questo modo
non e stato misurato. Un'altra origine di dato costante resta possibile.

Il codice Linux `ov5640_set_power_dvp()` imposta `4740=22` con HREF dichiarato
alto; `fill_csi_bus_cfg()` in `drivers/gpu/ipu-v3/ipu-csi.c` traduce lo stesso
flag in `hsync_pol=0`. Nel percorso corrente
`drivers/staging/media/imx/imx-media-csi.c::csi_idmac_setup_channel()` usa
`ipu_cpmem_set_image()`, non passthrough, e
`drivers/gpu/ipu-v3/ipu-cpmem.c::ipu_cpmem_set_fmt()` seleziona UYVY
PFS `0xa`, BPP `3`. Non c'e una conversione RGB richiesta da questo graph.
La candidata inverte **solo** `cfg.hsync_pol` sul CSI0 parallelo UYVY;
non cambia polarita sensore, PCLK, VSYNC, pinmux, formatter o packing DMA.
E una sonda dell'intervallo accettato, non un fix da promuovere offline.

Ram23 e stata valutata come controllo a valle, ma resta non avviata: genera
RGB in un graph UYVY e il suo test non definisce una corrispondenza esatta fra
componenti generate ed esportate. Un risultato negativo o colori inattesi
sarebbero ambigui; raw diversi dimostrerebbero soltanto una risposta a valle,
non il corretto packing di tutte le componenti. Per la prima nuova prova si
preferisce ram24, che mantiene interpretabili scena e barre UYVY.

Build riproducibile: `bash tools/ram-test-6.18/camera/build-ram24.sh`.
Pacchetto: `firmware/ram-test-6.18/artifacts-ram24-camera-href/`,
con `manifest.json` (SHA-256/CRC/size), `payload.tar` e sorgente CSI esatto.
Seconda build `artifacts-ram24-camera-href-repro` byte-identica anche per payload.
Rimossa la sola patch HREF, il kernel ricompilato e byte-identico al ram20:
il confronto verifica anche l'assenza di modifiche residue ram21/23.
Confronto automatico `tools/ram-test-6.18/camera/verify-ram24.py`: DTB/config
identici a ram20; modulo OV5640 in-tree invariato
`932a3998dc06834696b9547959a8d8cf94ecdfeb90d0c1a4476dbaa3eabe2d49`;
nell'initramfs cambiano soltanto `usr/bin/camera-capture.sh` e il nuovo
`usr/bin/href-export.sh`. Restano intatti TinyALSA, strumenti FM/audio,
firmware e utenti delle altre periferiche. Build ARM, schema/assert DT,
fixture GPIO, sintassi shell, integrita/PNG/nuove etichette host passano.
Suite host: 16 pass, un test ARM XMODEM saltato; non e un nuovo collaudo live.
Log e render di audit sono sotto `firmware/reference/camera/audit/`.

| Artefatto ram24 | Byte | CRC U-Boot |
| --- | ---: | --- |
| zImage | 5076784 | `956016fa` |
| initramfs.cpio.gz | 17986275 | `8dd85f06` |
| board.dtb | 40072 | `c310b81b` |

Procedura prevista e poi eseguita live il 2026-10-10:
COM8 e stata aperta con cattura e arresto autoboot armati in
`firmware/evidence/serial/2026-10-09T-module6-ram24-camera-href-live/`;
il POR e stato osservato e l'autoboot arrestato in U-Boot. Su richiesta
dell'operatore la prova e stata rinviata: il trasferimento YMODEM del solo
kernel e stato cancellato dopo 841728 byte in RAM. La sessione
`...-ram24-camera-href-safe-stop/` mostra `xyzModem ... 0(CAN)` e ritorno al
prompt `LNK001#`. Nessun CRC, `bootz`, preflight, bind, frame o cleanup Linux
ram24 e stato eseguito. La radio e ora spenta secondo l'operatore; la
connessione seriale host risultava ancora aperta. Il nuovo test e ripartito da
POR e ha trasferito integralmente la terna, senza usare il kernel parziale.
Armare COM8 115200 8N1 e arresto autoboot prima del POR. Trasferire
la terna agli indirizzi del contratto RAM, verificare i tre CRC e avviare:

```text
crc32 0x12000000 0x004d7730
crc32 0x12c00000 0x011272e3
crc32 0x18000000 0x00009c88
setenv bootargs 'console=ttymxc3,115200n8 earlycon rdinit=/init'
bootz 0x12000000 0x12c00000:0x011272e3 0x18000000
```

Dopo `camera-preflight.sh` e `camera-start.sh CAMERA_PREFLIGHT_OK`, una sola
operazione host `{"op":"capture-camera-href"}` acquisisce sei batch nello
stesso bind: scena/barre normali, scena/barre HREF invertito, scena/barre
ripristinate. Il parametro `camera_href_invert` viene consumato solo a
stream setup, ammette 0/1 e torna a 0; readback CSI fail-closed e dump OV5640
precedono ogni stream. Il dump CSI completo deve differire solo per bit 1:
`04008a00` -> `04008a02` -> `04008a00`; il log iniziale prima di set_dest puo
non avere ancora il campo destinazione `04`. Pattern atteso `503d=00/84`.
Il watchdog limita ogni batch a 30 s. Export di sei raw 614400 byte con hash
target/host indipendenti, JSON Y/U/V e sei PNG; il filtro pixel puo respingere
le baseline anche quando la variante e utile: esaminare ciascun esito.

Gate discriminante: barre corrette e/o scena riconoscibile nella sola fase
invertita, con baseline finale tornata invalida, supportano causalmente HREF.
Servira poi una candidata fissa e ripetizione da POR prima della promozione.
Frame tutti uniformi non distinguono definitivamente sensore, flat e ingresso
CSI; il prossimo controllo sara un testgen con formato nativo coerente oppure
misura PCLK/HREF/VSYNC e dati su J56 durante `503d=84`. Il software da solo non
certifica continuita o livelli elettrici. Nessun successo da probe/DMA/hash.
Cleanup unico con modulo rimosso, rail senza consumer, safe-check, storage
interno non montato e `tainted=0`; se fallisce, nessun rebind: POR necessario.
Niente flash, saveenv, scrittura eMMC o modifica hardware. Confidenza alta
sui file e sulla riproducibilita offline, ancora limitata sulla causa fisica.

### Risultato live ram24, 2026-10-10

Sessione: `firmware/evidence/serial/2026-10-10T-module6-ram24-camera-href-live/`,
con `SHA256SUMS` per transcript, sei raw, sei JSON e sei PNG.
COM8 115200 8N1 ha catturato un nuovo `Reset cause: POR` e l'arresto autoboot.
Kernel, initramfs e DTB sono stati ritrasferiti integralmente in RAM; i CRC
U-Boot `956016fa`, `8dd85f06`, `c310b81b` coincidono col manifesto. Linux
6.18.52 ha avviato `rdinit=/init`. Il preflight ha mostrato CMA 128 MiB,
rail camera senza consumer e nessun mount interno; `camera-safe-check.sh` ha
restituito 0. Non e stata eseguita una nuova misura elettrica sui pin J56.
Un solo `camera-start.sh CAMERA_PREFLIGHT_OK` ha identificato OV5640 con
XCLK 24 MHz, rail richieste, SCCB split/STOP e un solo media graph.

Una sola operazione host `capture-camera-href` ha acquisito dieci frame per
ciascuna delle sei fasi nello stesso bind. Il readback CSI ha seguito
`04008a00` normale, `04008a02` invertito e `04008a00` ripristinato; il
readback OV5640 ha confermato il pattern `503d=00/84`. I sei raw UYVY sono
di 614400 byte ciascuno; gli SHA-256 dichiarati dal target coincidono con
quelli verificati dall'host. L'host ha creato sei JSON Y/U/V e sei PNG,
aperti e ispezionati localmente.

| Fase | Scena | Barre interne |
| --- | --- | --- |
| HREF normale | quartetti UYVY identici, grigio a bande, Y/U/V 113..134 | uniforme `0x80`, nessuna barra |
| HREF invertito | libreria riconoscibile, molto scura; Y 2..104, U 78..152, V 114..153, zero quartetti identici | sette barre verticali nette e colori corretti; Y 4..255, U/V 0..255, zero quartetti identici |
| HREF ripristinato | ritorno al grigio a bande, quartetti identici, Y/U/V 112..136 | di nuovo uniforme `0x80`, byte-identica alla baseline |

Il controller host riporta `Pixel gate failed` per le quattro immagini
normali/ripristinate: e l'esito atteso del confronto A/B/A, non un errore
di trasporto o del cleanup. Le due immagini HREF invertite richiedevano
ispezione visiva, ora eseguita: scena riconoscibile e barre corrette.
L'operatore conferma che la libreria ripresa e nella sua stanza e che la
stanza era poco illuminata; questa osservazione rafforza l'identificazione
della scena, senza costituire una misura dell'esposizione del sensore.
L'inversione della sola polarita HREF al CSI causa dunque il passaggio da
pixel invalidi a un'immagine leggibile in questo boot. La scena scura non
qualifica esposizione, colore o qualita fotografica. Il risultato sostiene
fortemente l'ipotesi di acquisizione del blanking nella configurazione
precedente, ma non prova il fan-out D[9:2] del die o livelli e continuita
elettrica. Ram23 resta non avviata.

L'export ha concluso `CAMERA_EXPORT_STATUS ... status=0` dopo un unico
cleanup. La verifica successiva, di sola lettura, ha dato
`SAFE_STATUS=0`, `TAINT=0`, `INTERNAL_STORAGE_MOUNTED=0`, driver rimosso
e 3V3_CAM/5V_CAM a zero consumer. Nessun rebind, flash, `saveenv` o scrittura
eMMC. La camera non e ancora promossa: il prossimo test discriminante piu
semplice e una candidata RAM con HREF invertito fisso, ripetuta da POR, con
scena riconoscibile, barre corrette e lo stesso cleanup. Dopo tale ripetizione
si potra qualificare il percorso VGA; la causa elettrica precisa resta aperta.

All'inizio del progetto ram20, ram19 era l'ultima baseline live con trasporto,
export e cleanup riusciti;
nessuna baseline ha ancora prodotto una foto valida. La candidata **ram20**
ha aggiunto osservabilita, senza cambiare pinmux, rail, clock, polarita o formati.
Non e una correzione dimostrata delle immagini grigie.

La revisione di RN_BOARD fogli 7/23, netlist e schema CleO pagina 8 conferma
il pinout J56 e i collegamenti seguenti. Le resistenze sono da schema;
continuita e popolazione della radio non sono state misurate in questa sessione.

| Bit modulo | J56 | Resistenza | J43 |
| --- | ---: | --- | ---: |
| CAM_DOUT0 | 19 | R681 | 82 |
| CAM_DOUT1 | 21 | R680 | 80 |
| CAM_DOUT2 | 22 | R687 | 89 |
| CAM_DOUT3 | 20 | R684 | 88 |
| CAM_DOUT4 | 18 | R683 | 86 |
| CAM_DOUT5 | 16 | R686 | 85 |
| CAM_DOUT6 | 14 | R685 | 81 |
| CAM_DOUT7 | 12 | R682 | 84 |

Il DT Android e la candidata selezionano CSI0 DATA12...19. I nomi
CAM_DOUT0...7 del modulo **non identificano** automaticamente D0...7 del die:
lo schema CleO mostra i connettori, non il fan-out interno del sensore. Il
[driver OV5640 Linux](https://raw.githubusercontent.com/torvalds/linux/v6.18/drivers/media/i2c/ov5640.c)
richiede D[9:2] per otto bit e abilita gia le linee con `3017=7f`, `3018=fc`.
L'aggiunta cieca di `data-shift=2` non rimappa i fili: il percorso IPU CSI
esaminato non usa quel campo per effettuare uno shift. La relazione interna
flat/die del modulo montato resta un'incognita, non un errore provato.

Il [datasheet OmniVision, tabella 7-15](https://files.waveshare.com/upload/d/da/OV5640_DataSheet.pdf)
indica sia `4300=32` sia `4300=3f` come UYVY; non c'e motivo documentale per
sostituire il valore mainline. Il formato interno CSI `AYUV8_1X32` e previsto
per la conversione del flusso UYVY a otto bit, non prova un bus fisico a 32 bit.
La [patch upstream DVP](https://www.spinics.net/lists/devicetree/msg208656.html)
documenta la mappatura e le polarita; le
[note applicative OmniVision](https://www.arducam.com/downloads/modules/OV5640/OV5640_Software_app_note_parallel.pdf)
richiedono coerenza dei segnali tra sensore e ricevitore.

La ricerca di casi simili ha trovato un
[OV5640/ADV212 con immagine grigia](https://ez.analog.com/video/f/q-a/7126/adv212-encoding-the-whole-image-is-gray/17463)
in cui il supporto ADI richiama il framing dei sincronismi. Il ricevitore e
pero diverso dall'IPU. Un caso
[NXP RAW8 con DMA attivo e immagini corrotte](https://community.nxp.com/t5/i-MX-Processors/RAW8-GREY-image-from-MIPI-CSI-sensor-has-displacements-to-right/td-p/925849)
riguarda MIPI e stride, non questo DVP UYVY. Nessuno dei due dimostra una
correzione applicabile alla radio: giustificano verificare configurazione e
pixel oltre ai completamenti DMA.

La conclusione ram19 va qualificata: il pattern grigio rende insufficiente
una spiegazione solo ottica, ma senza readback di `503d` e dei registri DVP
non prova che il pattern richiesto sia effettivamente uscito dal sensore.
Confidenza alta su identita, trasporto seriale e valori dei file; bassa sulla
causa dei pixel uniformi. I raw ram19 rianalizzati hanno statistiche Y/U/V
identiche: scena 125..129, pattern 128 su tutte le componenti.

Ram20 legge i registri dopo ripristino di modo/formato/controlli, prima dello
stream-on, con alimentazione runtime PM attiva e mutex del driver. Usa SCCB
split/STOP gia verificato. Registra uscite DVP, PLL, dimensioni/timing,
formatter, ISP e `503d`; un errore di lettura o pattern diverso dal controllo
richiesto ferma la cattura. Espone anche il dump CSI gia esistente, inclusi
`CSI_SENS_CONF` e `CSI_TST_CTRL`, senza scritture aggiuntive. Il driver conserva
il gate ID prima di ogni tabella specifica. Il graph negoziato e il formato
video effettivo entrano nel transcript.

Il controller host conserva raw, PNG e JSON con range, media, valori distinti
e otto bande verticali separati per Y/U/V. Un range <=8 in tutte le componenti
produce `FAIL_NEAR_UNIFORM` **dopo** export e cleanup: l'integrita SHA-256 non
puo essere confusa con il successo fotografico. Superare questo filtro
richiede comunque ispezione visiva; non certifica automaticamente le barre.

Il test discriminante ram20 e stato un solo POR, preflight, bind e
`capture-camera` con scena illuminata e contrastata. Attesi nel readback:
`300e=18`, `3017=7f`, `3018=fc`, `4730=00`, `4740=22`, `4300=3f`,
`501f=00`, VGA `3808..380b=02 80 01 e0`, e `503d=00`/`84` per scena/barre.
Sono attese derivate dal codice, non misure live. Se divergono, investigare
inizializzazione/SCCB/runtime PM prima del cablaggio. Se coincidono ma i frame
restano grigi, controllare dump CSI e poi una sola ipotesi di campionamento
PCLK; eventuali modifiche richiedono una nuova candidata, senza rebind nello
stesso boot. Un'analisi elettrica D[9:2] richiede lo schema del modulo effettivo
o misure strumentali, non e sostituibile dal solo DT.

### Pacchetto ram20 e boot

Directory locale: `firmware/ram-test-6.18/artifacts-ram20-camera-register-audit/`.
Build ripetibile da WSL: `bash tools/ram-test-6.18/camera/build-ram20.sh`.
Kernel config e DTB sono byte-identici a ram19; nell'initramfs cambiano solo
`modules/ov5640.ko` e `usr/bin/camera-capture.sh`. Il kernel aggiunge il dump
CSI. OV5640 e in-tree, vermagic `6.18.52-radionovelli-ram6-time32`, SHA-256
`932a3998dc06834696b9547959a8d8cf94ecdfeb90d0c1a4476dbaa3eabe2d49`.

| Artefatto | Byte | CRC U-Boot |
| --- | ---: | --- |
| zImage | 5076712 | b1bc4719 |
| initramfs.cpio.gz | 17985239 | 0d8cab36 |
| board.dtb | 40072 | c310b81b |

Dopo trasferimento ai tre indirizzi del contratto comune:

```text
crc32 0x12000000 0x004d76e8
crc32 0x12c00000 0x01126ed7
crc32 0x18000000 0x00009c88
setenv bootargs 'console=ttymxc3,115200n8 earlycon rdinit=/init'
bootz 0x12000000 0x12c00000:0x01126ed7 0x18000000
```

Usare la sequenza preflight/start/export/cleanup sotto descritta sostituendo
ram19 con ram20 e verificando il nuovo manifesto. Verificati offline: build
ARM, modulo in-tree/vermagic, manifesti, confronto
delle entry initramfs, schema/assert DTB, sintassi shell/Python e 11 test host.
La seconda build ha riprodotto byte per byte kernel, DTB, initramfs e payload.
Il filtro host respinge anche i due raw autentici di ram19. Questi controlli offline precedevano il test live, il cui risultato e sopra. Niente flash, `saveenv` o mount
interni; nessuna regressione delle altre periferiche e stata collaudata qui.

## Evidenze separate

### Progetto elettrico

Lo schema `hardware/10. Board/10.4 rn_board.pdf`, foglio 23, e la netlist
`hardware/3. DOC_17LK10401B_RN_BOARD_V4/OTHER/NEUTRAL-RN_BOARD_04.txt`
dimostrano J56 Molex `52437-2471`, FFC 24 vie 0,5 mm bottom-contact, due rail
commutate e il bus parallelo:

| J56 | Segnale | J56 | Segnale |
| ---: | --- | ---: | --- |
| 1-2 | GND | 13 | CAM_XCLK |
| 3 | CAM_SDA | 14 | CAM_DOUT6 |
| 4 | 5V_CAM | 15 | GND |
| 5 | CAM_SCL | 16 | CAM_DOUT5 |
| 6 | CAM_RESET# | 17 | CAM_PCLK |
| 7 | CAM_VD/VSYNC | 18 | CAM_DOUT4 |
| 8 | CAM_PWDN | 19 | CAM_DOUT0 |
| 9 | CAM_HD/HREF | 20 | CAM_DOUT3 |
| 10-11 | 3V3_CAM | 21 | CAM_DOUT1 |
| 12 | CAM_DOUT7 | 22 | CAM_DOUT2 |
| 23 | 5V_CAM | 24 | CAM_PWM0 |

Q71/Q72 commutano `3V3_CAM`; Q69/Q70 commutano `5V_CAM`. Le resistenze di
pull-down sugli enable e la topologia MOSFET dimostrano rail spente con enable
basso e abilitate con enable alto. I 100 uF sono a monte dei MOSFET,
sui rail di ingresso, non sulle uscite commutate.

### Descrizione firmware legacy

Il DT Android recuperato in
`firmware/ram-test-6.18/android-original-audit.dts` contiene, diversamente da
quanto indicava il primo handoff, `ov564x@3c` su I2C1, CSI ID 0, clock CKO a
24 MHz, PWDN GPIO5_IO20 e reset GPIO5_IO24. Il pinctrl seleziona esattamente
CSI0 DATA12...19, PIXCLK, VSYNC, HSYNC e il tuple raw `0x230/0x600`, che su
i.MX6DL e `GPIO_5/CCM_CLKO1`. RN_BOARD foglio 7 collega CAM_XCLK a J42-99.
`ov564x` non identifica
il modello: nei driver NXP 4.1.15 sia OV5640 sia OV5642 accettano quell'alias.

Il binario U-Boot
`u-boot.imx.emmc_LNK001-R3-LLAD00A1-devel-md_d455535600`, estratto dal locale
`firmware/UBOOT.zip`, contiene la stringa `Cleo-Camera Module TURN OFF ...`.
SHA-256 del binario: `368E093DB404F4DF61EF9378F07C40DB255B89A242D49FBC591D517C07BD6110`.
La stessa routine porta bassi legacy GPIO 8 e 110, cioe GPIO1_IO08 e
GPIO4_IO14: sono i due enable camera descritti dal progetto.

### Identita del modulo: evidenze discordanti

Il datasheet FTDI `FT_001308`, conservato localmente come
`firmware/reference/camera/DS_CleO-Camera.pdf` con SHA-256
`FCE123903245ED6EFDC3E06CCBC12AE54AB1E511140B2CC224E467728B31E3E6`,
identifica `CleO-CAM1`, OV5640 5 MP e FFC 24 vie 0,5 mm. Il pinout CN3 del
modulo corrisponde esattamente a J56 in ordine inverso: CN3 pin 1 e J56 pin 24
sono PWM0, fino a CN3 pin 24 e J56 pin 1 GND. Non e una semplice somiglianza
di famiglia, ma prova la compatibilita del progetto, non quale modulo sia stato
effettivamente montato.

Il sorgente Cadence `hardware/10. Board/10.5 RN_CB.DSN` contiene invece le
etichette `CSI CMOS Sensor OV5642 5M Pixel` per il ramo parallelo e
`MIPI CMOS Sensor OV5640 5M Pixel` per il ramo MIPI. J56 espone il ramo
parallelo. Il BOM disponibile riguarda RN_CB e non identifica il modulo camera
installato; l'etichetta di progetto non basta quindi a dichiarare OV5642 sulla
radio osservata.

Lo schema del modulo di riferimento CleO dimostra inoltre che:

- `CAM_3V3` alimenta i regolatori onboard: lo schema etichetta le uscite
  CAM_2V8 e CAM_1V2; il testo commerciale cita un regolatore core 1,5 V.
  Questa contraddizione vendor non autorizza a imporre tensioni sul sensore;
- su CleO-CAM1 `CAM_5V` alimenta il driver dei quattro LED bianchi;
- PWDN e attivo alto, RESETn attivo basso, HD e VD attivi alti;
- PWM0 controlla l'illuminazione.

Questa descrizione del modulo CleO non prova la popolazione dell'unita osservata.
Lo schema RN_BOARD aggiornato porta sia `3V3_CAM` sia `5V_CAM` direttamente a
J56 e l'operatore non osserva LED flash. La candidata ram17 tratta quindi
entrambe come ingressi del modulo; `CAM_PWM0` resta non pilotato. Sul riferimento
CleO il segnale entra nell'EN del driver RT9300A, il cui datasheet ammette il
floating per disabilitare i LED.

### Unita osservata

L'operatore ha confermato modulo e flat inseriti correttamente, rail spente e
nessuna illuminazione visibile prima del probe. La telemetria INA226 prova un
nuovo assorbimento sulla 3,3 V quando GPIO1_IO08 e alto. Le prove ram15 sul pad
GPIO_0 non produssero ACK; ram16 sul GPIO_5 corretto ha invece letto OV5640,
completato il media graph e, con la patch bus caricata in RAM, acquisito dieci
frame VGA. Non sono disponibili
misure dirette ai pin J56 o una forma d'onda XCLK: 3V3_CAM, XCLK, PWDN, RESETn,
SCL e SDA non sono misurabili direttamente perche non sono disponibili
multimetro o oscilloscopio. Ram24 ha prodotto scena e barre valide con HREF
invertito al CSI, senza misure elettriche individuali sulle linee DVP.

## Implementazione Linux 6.18

La candidata usa il driver mainline `ov5640` e il media driver i.MX5/6 ancora
in staging nel kernel 6.18.52:

- `CONFIG_MEDIA_SUPPORT=y`, controller/V4L2 e supporto camera;
- `CONFIG_VIDEO_MUX=y` e `CONFIG_MUX_MMIO=y` per il mux parallelo descritto
  da `ipu1_csi0_mux` e il relativo provider IOMUXC;
- `CONFIG_VIDEO_IMX_MEDIA=y` per IPUv3 CSI0;
- `CONFIG_VIDEO_OV5640=m` per impedire qualsiasi power-on automatico;
- endpoint DVP 8 bit verso `ipu1_csi0_mux`;
- DATA12...19, PCLK, HSYNC e VSYNC identici al pinctrl Android;
- XCLK CKO a 24 MHz sul pad GPIO_5/CCM_CLKO1 coerente con il DT Android e
  J42-99; le precedenti candidate usavano erroneamente GPIO_0;
- PWDN GPIO5_IO20 attivo alto e RESET GPIO5_IO24 attivo basso, come nel DT
  Android recuperato;
- regolatore 3,3 V su GPIO1_IO08 e regolatore 5 V su GPIO4_IO14, entrambi non
  `boot-on` e consumati esclusivamente dal nodo camera;
- `DOVDD` e `DVDD` sono proxy del rail modulo 3,3 V; `AVDD` e proxy del rail
  modulo 5 V. Non descrivono le tensioni interne del die. Il bulk abilita i
  consumer in parallelo ma attende che entrambi i rail abbiano completato i
  rispettivi 10 ms di startup prima della sequenza GPIO; il cleanup spegne 5 V
  prima di 3,3 V;
- GPIO5_IO20 e unicamente PWDN; il precedente doppio uso hog/PWDN e stato
  eliminato.
- patch locale del probe OV5640: abilita solo XCLK, alimentazione, PWDN e RESET,
  riproduce la sequenza GPIO dei driver NXP OV5640/OV5642, tenta tre volte la
  lettura di `0x300a/0x300b` e poi spegne; la lettura usa due trasferimenti con
  STOP come i driver NXP OV5640/OV5642, non il repeated-start del mainline.
  Nessuna funzione di scrittura dati SCCB e raggiungibile nell'helper d'identita;
- soltanto dopo ID `0x5640` il probe esegue la normale inizializzazione OV5640.
  ID `0x5642` o lettura fallita causano stop, rail off e nessuna cattura.
- `get_mbus_config()` restituisce i flag paralleli gia analizzati dal DT; questo
  soddisfa il requisito esplicito di `imx-media-csi` senza codificare una seconda
  copia delle polarita nel driver;

L'initramfs aggiunge `ov5640.ko`, `media-ctl`, `v4l2-ctl` e sei script.
Non esiste un loader automatico: al prompt iniziale sensore, XCLK e rail
restano spenti. `camera-start.sh` richiede il token esplicito
`CAMERA_PREFLIGHT_OK`.

## Baseline ram19 conservata

La baseline live ram19 e conservata nella directory locale esclusa da Git
`firmware/ram-test-6.18/artifacts-ram19-camera-photo-pattern-final/`. Kernel,
DTB e modulo OV5640 sono byte-identici a ram17/ram18; cambia soltanto
l'initramfs.

| Artefatto | Byte | CRC U-Boot | SHA-256 |
| --- | ---: | --- | --- |
| `zImage` | 5076648 | `de5eada5` | `7f361bce25ad3ccaa622d4c42a373d0ef57ae2b93afedadfcb0e5b6087d4d0f4` |
| `initramfs.cpio.gz` | 17985028 | `aa298df9` | `f63bad03e9c71421ac56f4c2dc2b89b5a7242b53ae06102e687ed64132480591` |
| `board.dtb` | 40072 | `c310b81b` | `ccc6f7bae2b6bb48e47f3199f1a5da9eefdf5d1bfd516459ad4e539a0b8f4606` |

Comando previsto dopo trasferimento e CRC:

```text
crc32 0x12000000 0x004d76a8
crc32 0x12c00000 0x01126e04
crc32 0x18000000 0x00009c88
setenv bootargs 'console=ttymxc3,115200n8 earlycon rdinit=/init'
bootz 0x12000000 0x12c00000:0x01126e04 0x18000000
```

## Procedura live ram19, conservata come baseline

1. La prova storica ha usato ram19 completa, con modulo in-tree e manifesto
   riportati sopra.
2. Avviare questa candidata ram19 da POR con cattura seriale, senza eMMC, e
   lanciare `camera-preflight.sh`. Senza strumenti, `camera-safe-check.sh` deve
   confermare bassi entrambi i GPIO enable; questo prova lo stato dei controller,
   non la tensione fisica su J56. Questo passo e gia riuscito una volta sulla
   candidata ram17; dopo ogni spegnimento va comunque ripetuto, perche il
   sistema e gli artefatti risiedono esclusivamente in RAM.
3. Solo se il preflight e coerente:

   ```text
   camera-start.sh CAMERA_PREFLIGHT_OK
   ```

   Il log deve contenere `identity module rails requested: 3V3_CAM + 5V_CAM`,
   seguito da XCLK 24 MHz, PWDN basso e RESETn alto. Il marker prova che entrambe
   le richieste regolatore sono riuscite e hanno completato lo startup; senza
   strumenti non prova le tensioni fisiche su J56. Il driver usa runtime
   PM: circa un secondo dopo il probe puo spegnere rail e clock; questo e
   normale. Non forzare power/control per aggirare il driver. Se l'ID e
   `0x5642`, registrare `CAMERA_ID=0x5642` e fermarsi: il vecchio driver NXP
   non e stato portato alla cieca nello stack 6.18. Se l'ID e `0x5640`, il bind
   deve creare il subdevice `ov5640 ...-003c`.
4. Nel controller seriale host `plink-session.mjs`, eseguire:

   ```text
   {"op":"capture-camera"}
   ```

   Lo script acquisisce dieci frame scena, abilita `test_pattern=1` sul
   subdevice OV5640 senza unbind, acquisisce dieci frame di barre colore e
   ripristina `test_pattern=0`. Trasferisce gli ultimi due frame UYVY da 614400
   byte via base64 seriale, con token e SHA-256 indipendenti, poi esegue cleanup
   automatico. Il computer verifica lunghezza/hash/stato cleanup, conserva i
   raw, converte entrambi in PNG tramite FFmpeg, registra range e numero di
   valori byte e richiede l'apertura nel visualizzatore Windows.
5. Aprire/ispezionare effettivamente `camera-<token>-scene.png` e
   `camera-<token>-pattern.png`. Il primo deve mostrare la scena reale e il
   secondo barre colore riconoscibili. L'evento `camera-viewer-requested`
   prova solo la richiesta al sistema operativo: non dimostra visualizzazione.
   Registrare la conferma visiva nella sessione e in questo documento.
   Il collaudo funzionale camera e concluso soltanto quando la scena e
   realmente aperta e riconoscibile e il pattern conferma il percorso digitale.
6. Non ripetere unbind/rebind nello stesso boot: ram17 ha provocato un Oops
   V4L2 in questa condizione. Se l'export fallisce, verificare il cleanup,
   spegnere e ripartire da POR con una nuova candidata. Risoluzioni superiori, orientamento/QR
   e regressioni delle altre periferiche restano verifiche successive di
   qualifica/integrabilita;
   non sono ulteriori condizioni del collaudo funzionale della foto.

## Gate e incognite

La camera passa a `verificata: foto VGA via seriale` soltanto con scena e pattern
interno riconoscibili. Ram19 ha gia chiuso acquisizione fresca, doppio
trasferimento integro, apertura sul computer e cleanup pulito, ma entrambi i
frame sono uniformi. Il test discriminante e stato il readback ram20 descritto sopra: il codice
abilita gia D[9:2] e il valore `503d=84` e confermato live. Manca la prova
del fan-out interno del modulo e del dato prima del trattamento IPU.
Non cambiare piu variabili elettriche insieme.

## Risultato live 2026-09-28/29

Sessione canonica ram19:
`firmware/evidence/serial/2026-09-29T-module6-ram19-camera-photo-pattern-final-live/`.
Ram19 e stata trasferita integralmente da POR e i CRC U-Boot `de5eada5`,
`aa298df9`, `c310b81b` hanno coinciso col manifesto. Preflight, doppia rail,
XCLK 24 MHz, SCCB split/STOP, ID OV5640 e graph unico sono riusciti. Nello stesso
bind sono stati acquisiti ed esportati due frame UYVY da 614400 byte; l'host ha
verificato separatamente lunghezza e SHA-256, creato i PNG e li ha aperti.
L'ispezione mostra scena quasi uniforme 125..129 (cinque valori) e pattern
interno completamente uniforme 128. Il cleanup ha confermato modulo rimosso,
rail a zero consumer, nessun mount eMMC e `tainted=0`. Questa prova localizza il
difetto ma non qualifica i pixel camera.

La sessione precedente ram17 e
`firmware/evidence/serial/2026-09-28T-module6-ram17-camera-photo-final-live2/`.
Ram17 ha superato i CRC `de5eada5`, `904a3b18`, `c310b81b`, boot RAM, preflight
e safe-check con `tainted=0`, quindi ha identificato OV5640 con rail doppia,
XCLK 24 MHz e SCCB split/STOP. La prima esecuzione ha catturato dieci frame
UYVY, 6144000 byte, ed esportato un frame da 614400 byte con digest dichiarato
`ddf8c4efa15cedde1e21267176f59f969b1b277b2c6e77351907c34a4e2b565b`.
Il target ha concluso `status=0`, rail a zero consumer, modulo rimosso e
`tainted=0`; l'host non ha creato raw/PNG perche il printk
`random: crng init done` aveva contaminato il base64 ed e stato rifiutato.
Una ricostruzione forense successiva ha rimosso solo quella esatta riga dal
transcript e ha prodotto
`camera-bdf172f413da7846-forensic-recovered.uyvy/.png`; i 614400 byte hanno lo
stesso digest dichiarato dal target. L'immagine aperta e quasi uniforme: range
123..129, sette valori unici, media 126,704 su entrambi i byte pari/dispari e
solo 618 variazioni fra byte adiacenti. Non rappresenta una scena e non supera
il gate fotografico.

Dopo questo cleanup, un secondo `camera-start.sh` nello stesso boot ha creato
un ulteriore media graph. Il successivo `v4l2-ctl` e terminato con Oops NULL in
`prepare_ext_ctrls`; il marker finale non e arrivato e il controller e scaduto.
La shell non ha poi risposto agli interrupt, quindi non esiste cleanup formale
per il retry: lo spegnimento fisico e obbligatorio. Questo esito non regredisce
il primo percorso di cattura, ma dimostra che il rebind nello stesso boot non e
un percorso supportato per il collaudo.

Ram18 incorpora i due fix emersi: mascheramento/ripristino del console loglevel
nel solo blocco dati e scelta dell'ultimo media graph. I due script sono stati
anche trasferiti in RAM e verificati con SHA-256 `09e7030a...` (export) e
`ded4f84c...` (capture); il retry non puo pero qualificarli perche il kernel era
gia passato attraverso unbind/rebind. Il frame grigio ha reso insufficiente una
semplice ripetizione ram18: ram19 aggiunge la coppia scena/pattern interno nello
stesso bind e un solo cleanup.

La precedente sessione di solo preflight e
`firmware/evidence/serial/2026-09-28T-module6-ram17-camera-photo-final-live/`.
La candidata ram17 completa ha superato i CRC U-Boot `de5eada5`, `904a3b18` e
`c310b81b` ed e stata avviata con `rdinit=/init`. Il preflight osservato live ha
confermato Linux 6.18.52, modulo OV5640 SHA-256
`2a923fa09f99998c8463f92c0b8d993c317abc4a3eee07ce7ae5aaac48428cd3`,
CMA 128 MiB, nessun mount eMMC, rail disabilitate, GPIO enable bassi e
`tainted=0`; ha concluso con `RAM17_PREFLIGHT_PASS`. La radio e stata spenta
prima del probe e dell'export, quindi non esistono una foto ram17 o un cleanup
post-cattura da promuovere. Il ledger `commands.jsonl` conserva trasferimenti e
comandi, ma `rx.bin` e `readable.log` di questa sessione sono vuoti: al prossimo
boot la cattura seriale deve conservare anche l'output ricevuto.

Poiche lo spegnimento perde il contenuto RAM, ogni nuova prova riparte dal
trasferimento degli artefatti. Ram20 ha misurato la configurazione effettiva;
ram21 e ram22 hanno poi isolato passthrough, PCLK e ordine dati. Non cambiare
piu variabili elettriche insieme.

La sessione ram16/patch bus e
`firmware/evidence/serial/2026-09-28T-module6-ram16-camera-dualrail-gpio5-live/`.
Kernel, initramfs e DTB ram16 hanno superato i CRC U-Boot e il boot non ha
montato eMMC. Il probe ha riportato XCLK 24 MHz, superato il gate d'identita e
registrato `ov5640 0-003c`. La cattura iniziale si e fermata per
`get_mbus_config()` mancante; il modulo corretto trasferito in RAM ha eliminato
l'errore e acquisito dieci frame VGA UYVY, 6144000 byte, SHA-256 `e77d2752...`.
Il cleanup aggiornato con unbind ha spento entrambe le rail e rimosso il modulo.
Il taint 4096 deriva esclusivamente dal caricamento incrementale del modulo non
impacchettato, quindi impone il reboot ram17 prima del collaudo finale.

La cattura canonica e
`firmware/evidence/serial/2026-09-28T-module6-ram15-camera-photo-final-live3/`;
il boot completo e nella sessione `...-final-live/`. Evidenze osservate:

- artefatti caricati con CRC U-Boot corretti; Linux 6.18.52 interamente in RAM;
- preflight completo, CMA 128 MiB, quattro nodi video, rail off e nessun mount
  eMMC;
- sequenza finale: `xclk=24000000`, `pwdn_raw=0`, `reset_raw=1`, tre NACK su
  `0x300a`;
- `i2ctransfer -f` a `0x3c` senza ACK; scansione alimentata con soli dispositivi
  preesistenti `0x40`, `0x44`, `0x51` (`UU` a `0x3c` indica soltanto il client
  riservato dal driver);
- 5V_CAM alta contemporaneamente non cambia il risultato;
- tutte le quattro combinazioni raw di PWDN/RESET sono rimaste senza ACK e
  senza indirizzi camera alternativi; la 3,3 V assorbe circa 28 mA in ogni stato;
- il modulo finale `d9014e73...` con letture SCCB separate da STOP e attesa
  `t4` di 20 ms e stato trasferito e provato isolatamente: tre NACK anche qui;
- una diagnostica del GPIO1_PSR durante CKO ha campionato solo livello basso.
  Poiche il pad e muxato come uscita CLKO e non come GPIO/SION, questo non prova
  da solo l'assenza della forma d'onda; ha motivato il parent clock esplicito;
- cleanup finale riuscito, rail basse, modulo assente e `tainted=0`.

Non e stata acquisita ne trasferita una foto. La periferica resta non
collaudata; l'esito localizza il problema prima del media graph, del DMA e del
formato immagine.

La candidata successiva `ram15-camera-photo-sccb-clockfix-final` e stata poi
caricata integralmente in RAM con CRC U-Boot `de5eada5`, `be5b62a5` e
`30e951c2`. Il boot ha confermato Linux 6.18.52, CMA 128 MiB, nessun mount eMMC,
rail camera inattive e il parent esplicito OSC24M -> CKO2 -> CKO a 24 MHz.
Il modulo impacchettato ha dichiarato `SCCB split transfers with STOP`, ma tutte
le tre letture ID sono rimaste NACK. Il cleanup automatico ha lasciato entrambe
le rail spente, modulo rimosso e `tainted=0`. La correzione clock/SCCB e quindi
validata come eseguita, ma non risolve l'assenza di risposta elettrica.

Una successiva finestra diagnostica limitata a tre secondi ha verificato il
clock mentre il probe era ancora alimentato: `cko`, `cko2`, `cko2_podf` e
`cko2_sel` mostravano tutti contatori prepare/enable pari a 1, frequenza
24 MHz e consumer `0-003c`; il regolatore 3,3 V mostrava tre consumer attivi.
Il framework prova dunque che il gate clock e abilitato durante il NACK, anche
se senza oscilloscopio non puo provare la forma d'onda sul pin J56-13. Cleanup
ancora riuscito con rail spente e `tainted=0`; il build offline e stato poi
ripristinato al modulo finale SHA-256 `d9014e73ec3fff28d2d255145887c9ed7ecdab79ed264ec1a41fb0df16557c2b`.

Il nodo `camera@21` comparso nel log del rescue 6.6 non e la webcam J56: il DTB
locale decompilato lo identifica come decoder analogico `adi,adv7180` dietro il
mux della carrier RN_CB. Non costituisce quindi un indirizzo alternativo
OmniVision e non modifica l'evidenza del DT Android `ov564x@3c` su I2C1.

## Revisione offline dello stack

- Kernel: VIDEO_MUX richiede V4L_PLATFORM_DRIVERS; MUX_MMIO implementa
  il provider `mmio-mux`. Entrambi devono essere built-in. Il precedente
  boot senza provider e conservato nella cattura locale
  `firmware/evidence/serial/2026-09-27T-module6-ram15-camera-live/`.
- DMA: `imx-media-capture.c` usa `vb2_dma_contig_memops`. CMA/DMA_CMA
  con 128 MiB riduce il rischio di fallimento dei buffer contigui, soprattutto
  ad alta risoluzione. Verificare CmaTotal/CmaFree live e regressione display.
- Power/PWDN: il DT Android usa GPIO5_IO20 come PWDN. Il precedente hog sullo
  stesso pin avrebbe impedito il percorso completo ed e stato rimosso insieme
  al gruppo pinctrl duplicato. Entrambi i rail J56 sono ora consumer del nodo
  camera e devono essere verificati bassi prima e dopo il test.
- Clock: il nuovo DT seleziona esplicitamente CKO2 da OSC24M e instrada CKO a
  CKO2; GPIO_5/CLKO1 espone questo mux come nel tuple Android `0x230/0x600` e
  nel percorso J42-99 -> CAM_XCLK. La frequenza assegnata resta 24 MHz. Il
  precedente GPIO_0 spiegava perche il clock framework risultava attivo senza
  provare una forma d'onda sul pin J56-13.
- Driver: il mainline `ov5640.c` originale inizializza registri prima del chip
  ID; la patch locale sposta una lettura fail-closed davanti a ogni tabella e
  viene verificata staticamente durante la build. Dopo ID valido il driver
  gestisce reset attivo basso/PWDN attivo alto, DVP UYVY e autosuspend. Le tre
  supply modellano i due enable del modulo (due handle condividono 3V3_CAM e uno
  usa 5V_CAM): non dichiarano le tensioni interne del die. Il driver non imposta
  tensioni.
- Scripts: preflight e cleanup controllano gli enable nei rispettivi GPIO
  controller; il cleanup esegue unbind prima di `rmmod`. Errori/segnali tentano
  cleanup e ne riportano l'esito. Un watchdog shell limita la cattura a 30 s
  senza dipendere dall'applet `timeout`, risultata assente live. Ram19 richiede
  due batch esatti da 6144000 byte e conserva l'ultimo frame di ciascuno;
  imposta il test pattern tramite il controllo V4L2 del subdevice e lo
  ripristina prima del cleanup.
- Builder: estrae solo APK elencati e verificati, in una directory temporanea
  nuova; non cancella ricorsivamente un percorso derivato dal workspace.
- Il reboot software ha terminato con `Reboot failed -- System halted`:
  pianificare POR fisico e ritrasferimento completo; non presumere DRAM
  conservata dopo spegnimento.

Fonti pubbliche confrontate con il sorgente locale Linux 6.18.52:

- [Datasheet ufficiale Bridgetek CleO-CAM1](https://brtchip.com/wp-content/uploads/2021/09/DS_CleO-Camera.pdf)
- [Driver OV5640 NXP 4.1.15](https://raw.githubusercontent.com/nxp-imx/linux-imx/imx_4.1.15_2.0.0_ga/drivers/media/platform/mxc/capture/ov5640.c)
- [Driver OV5642 NXP 4.1.15](https://raw.githubusercontent.com/nxp-imx/linux-imx/imx_4.1.15_2.0.0_ga/drivers/media/platform/mxc/capture/ov5642.c)
- [Driver OV5640 mainline Linux 6.18](https://raw.githubusercontent.com/torvalds/linux/v6.18/drivers/media/i2c/ov5640.c)
- [CSI i.MX media di Linux 6.18](https://raw.githubusercontent.com/torvalds/linux/v6.18/drivers/staging/media/imx/imx-media-csi.c)
- [API V4L2 subdevice di Linux 6.18](https://raw.githubusercontent.com/torvalds/linux/v6.18/include/media/v4l2-subdev.h)
- [Binding DT OV5640 di Linux 6.18](https://raw.githubusercontent.com/torvalds/linux/v6.18/Documentation/devicetree/bindings/media/i2c/ovti,ov5640.yaml)
- [Datasheet ufficiale RT9300A/B](https://www.richtek.com/assets/product_file/RT9300A%3DRT9300B/DS9300AB-05.pdf)

Verifica ripetibile del pacchetto:

```text
python3 tools/ram-test-6.18/camera/verify-artifacts.py firmware/ram-test-6.18/artifacts-ram20-camera-register-audit --audit
```

Eseguire anche `common/check-dt.sh` sul build corrispondente. La candidata
non puo essere dichiarata finale di produzione o priva di bug prima dei gate live.

Verifiche offline eseguite su `ram19-camera-photo-pattern-final`: modulo in-tree
con vermagic corretto, simbolo `ov5640_get_mbus_config`, schema e asserzioni
del DTB impacchettato inclusi entrambi i
rail, controllo statico dell'ordine power -> ID -> power-off -> init,
assenza di primitive di scrittura nell'helper ID, sintassi shell/Python, fixture
GPIO, test seriale e conversione FFmpeg, hash manifest, opzioni kernel,
identita byte-per-byte degli script impacchettati e riproducibilita completa del
payload. Il verificatore rifiuta esplicitamente il marker del hold diagnostico.
Ram19 e il suo rebuild sono byte-identici per tutti gli artefatti e payload.
Il test host copre entrambi i frame, contaminazione, truncation, token, cleanup
e conversione FFmpeg (9/9); `check-dt.sh` passa sul DTB invariato. Gli ioctl
V4L2, SCCB, completamenti DMA, coppia scena/pattern, doppio export, apertura PNG
e cleanup sono stati osservati live su boot pulito ram19. Restano invalidi i
pixel ricevuti, uniformi anche con il pattern interno.
