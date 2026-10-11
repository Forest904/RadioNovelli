# Roadmap verso il prototipo

## Obiettivo

Portare la Radio4G a un prototipo Linux completo, riusando i percorsi gia verificati e mantenendo invariato l'hardware. Ogni nuovo modulo deve partire dall'ultima baseline valida, lasciare gli altri percorsi funzionanti e concludersi con cleanup e `tainted=0`. Il sistema di sviluppo su eMMC U26/U28a e installato e collaudato; segue la ripresa UI.

## Metodo

1. Consolidare offline schema, DT, kernel e strumenti.
2. Costruire un insieme riproducibile kernel/initramfs/DTB/userspace con stati iniziali sicuri e provarlo in RAM.
3. Avviare da POR con cattura seriale. Le procedure RAM congelate restano senza scritture; la fase eMMC autorizzata segue identificazione del target, layout e recupero del piano UI. Sono autorizzate modifiche mirate alla configurazione di avvio U-Boot; il bootloader resta invariato.
4. Verificare identita, driver, funzione osservabile, cleanup e regressioni proporzionate.
5. Aggiornare [stato periferiche](peripheral-status.md) e il documento del modulo.

## Moduli collaudati

| Modulo | Stato | Percorso qualificato |
| --- | --- | --- |
| 1. Audio/FM | verificato, salvo microfoni | T4B UART5 PIO -> FM -> MAX98089 -> amplificatore/cuffie/speaker; [procedura](ram-test-6.18/audio-fm-validated.md) |
| 2. Wi-Fi/rete | verificato | WL1837 SDIO -> `wl18xx` -> WPA2/DHCP/DNS/IP/HTTP; [procedura](ram-test-6.18/wifi-network-validated.md) |
| 3. Display/touch/controlli | verificato | LVDS 1024x600, backlight regolabile, touch a cinque punti, encoder, power/mute e anelli LED; [procedura](ram-test-6.18/display-touch-controls-validated.md) |
| 4. Storage e media | verificato nei percorsi fondamentali | J7/USB2244 -> `/dev/sdN` -> lettura microSD exFAT realmente `ro`, doppio hash e copia seriale; J8/Initio/MATSHITA -> CD-DA -> MAX98089 -> TPA3116D2 -> speaker; cleanup storage/audio/USB `tainted=0`; [procedura](ram-test-6.18/storage-media-status.md) |
| 5. Bluetooth | verificato | WL1837 UART3 PIO/RTS-CTS 3 Mbit/s -> HCI BR/EDR+LE -> BlueZ/BlueALSA A2DP Source -> Beats Fit Pro; bond, audio stereo, reconnect, coesistenza Wi-Fi, regressione FM e cleanup; [procedura](ram-test-6.18/bluetooth-status.md) |

Limiti accettati del Modulo 3: il backlight resta al minimo finche la radio e alimentata; orientamento UI e canali/colori LED aggiuntivi appartengono all'integrazione applicativa.

Il volume speaker FM/CD controllato dalla manopola destra e verificato live
su entrambi i versi. Resta il cold boot della candidata integrata
`ram11l-video-knob`; procedure nei documenti [FM](ram-test-6.18/audio-fm-validated.md)
e [CD](ram-test-6.18/storage-media-status.md).

## Base di sviluppo su eMMC: U26/U28a

Base concordata **U26 -> U28a**, completata prima di U10 e delle nuove
funzioni UI. Il sistema installato comprende kernel Linux 6.18, initramfs, DTB e userspace con
moduli, firmware e servizi per le periferiche gia validate. L'app e
persistente e aggiornabile separatamente via seriale, con hash e rollback.

U26 identifica partizione app/layout eMMC e registra la configurazione
U-Boot per recupero; la partizione app e sovrascrivibile senza backup
per scelta esplicita dell'utente, conservando bootloader e altre aree;
U28a integra la candidata, verifica in RAM, installa e collauda boot
automatico Linux/UI da eMMC, regressioni delle periferiche e aggiornamento della sola app dopo POR.
La p10 scelta dall'utente ora contiene il sistema; un POR con autoboot non
interrotto ha avviato Linux/UI, e update seriale persistente e rollback sono
riusciti. La p6 rescue e il bootloader sono conservati. Le regressioni si
sono concentrate su avvio, input, stato sicuro, storage e app. In seguito
FM e stata verificata nella UI da POR; rete e media non sono stati
riprovati end-to-end. Ram13q/UI U05 restano riferimenti dei
percorsi qualificati, non garanzia implicita di ogni funzione. U10 FM/audio
e stata collaudata dopo POR; RDS UI resta limitato.

Si riusa il Linux 6.18 gia sviluppato, senza una nuova distribuzione e
senza dual boot richiesto. Configurazione di avvio modificabile, bootloader
conservato e Wi-Fi per gli update rinviato. Dettagli nel [piano operativo UI](ram-test-6.18/prototype_ui.md#prossima-milestone-linux-su-emmc-e-aggiornamento-separato-dellapp).
U27 riguarda successivamente i dati applicativi; U28b integra avvio/arresto
del prodotto. Nuovi collaudi potranno aggiornare anche kernel/initramfs/DTB
con recupero e regressioni, preservando le baseline RAM originali.

## Moduli successivi alla base eMMC

Per la UI, U16/U17 CD sono concluse per v1. **U18-U20 sono implementate,
ma il collaudo sulla radio resta da eseguire.** Il bundle separato e preparato;
la app U21 installata ne include gia il codice. I test PC/ARM-QEMU non chiudono
i gate di indice microSD, ascolto WAV e ascolto MP3. Alla ripresa verificare
prima l'enumerazione del reader USB2244 nel sistema persistente, poi
eseguire i tre gate live e le
regressioni FM/Web/CD. [Dettagli e criteri](ram-test-6.18/prototype_ui.md#u18-u19-e-u20-bundle-microsd-candidata-offline).

U21 ha installato via seriale la app `6f6ea885...14695e` e verificato live
il percorso principale Bluetooth UI con Beats Fit Pro: pairing, link A2DP,
disconnessione/riconnessione, perdita, dimentica e nuova associazione.
Restano prove di errore e stop dei servizi. U22 porta Web e CD alle cuffie
Bluetooth connesse secondo la nuova richiesta dell'utente; FM segue una
prova separata di acquisizione PCM T4B. Non promuovere il routing dal solo
link o PCM BlueALSA. [Stato e gate](ram-test-6.18/prototype_ui.md#u21-pairing-bluetooth-dal-display).

Le estensioni DVD dati, masterizzazione e DVD-Video non fanno parte del
collaudo fondamentale del Modulo 4 e restano non qualificate. Anche la
fase eMMC U26/U28a e collaudata come base persistente, non come v1 completa.

### 6. Camera, RTC e batteria

- camera: ram16 su GPIO_5/CLKO1 ha ottenuto ACK e identificato OV5640; ram17 ha
  completato graph e DMA. Ram19 da POR ha acquisito nello stesso bind scena e
  barre colore interne OV5640, verificato entrambi gli export e aperto i PNG;
  scena 125..129 e pattern uniforme 128 localizzano il residuo nel
  percorso/configurazione sensore/DVP/CSI. Il cleanup e riuscito con
  rail senza consumer, eMMC non montata e `tainted=0`. Ram20 da POR ha confermato pattern 503d=84 ma esportato ancora barre uniformi
  128 e scena con tutti i quartetti UYVY identici; cleanup sicuro. Ram21 ha
  negoziato il passthrough e acquisito i frame, ma il pattern resta uniforme
  con U sempre zero. Ram22 ha completato sei varianti PCLK/ordine DVP nello
  stesso bind: tutti i raw sono uniformi (`80`, `20` o `00`), ma `4745` cambia
  il valore. Ram24 da nuovo POR ha invertito solo HREF al CSI: nello stesso bind
  la libreria e riconoscibile e le barre sono corrette; ripristinando HREF
  tornano i raw grigi. I sei export sono integri e il cleanup e sicuro. Una
  candidata fissa con HREF invertito ha superato il gate scena/barre da POR.
  C1 Camera Lab r8 ha prodotto 12 foto RAM; C2 r8 ha prodotto 24 foto
  persistenti nello stesso bind, con galleria e audio FM verificati e foto
  integre dopo POR. C2 resta selezionata solo temporaneamente in U-Boot;
  r12 ha verificato autoboot, anteprima, cambio pagina e archivio a 26 foto.
  R13 ha trovato Camera bloccata e richiesto start Bluetooth manuale.
  R15 ha confermato BlueALSA in autoboot e identificato il timeout Camera
  durante il setup. R16 da POR ha tre primi frame, movimento e verso della
  preview confermati, galleria e cleanup sicuri; Wi-Fi, Beats e FM verificati
  dall'utente. La quota di 32 MiB rifiuta nuovi scatti senza perdere foto.
  Il percorso r16 e accettato, ma il refresh dell'anteprima e percepito lento;
  misurare FPS e durata dello scatto prima di velocizzarli. Estendere la
  galleria con schermo intero, swipe, zoom, rotazione e rifinitura di Elimina;
  poi riesaminare partizioni, riserva aggiornamenti e quota per una raccolta
  di dimensione d'uso realistica, preservando le 26 foto.
  Esposizione e colore in altre luci, CD e rollback restano da qualificare.
  Ram23 con testgen
  CSI resta non avviata. Non ripetere il bind nello stesso boot: ram17 ha
  causato un Oops V4L2 in questa condizione;
  [procedura](ram-test-6.18/camera-status.md);
- RTC: kernel/DTB persistenti con PCF85063 e `hctosys` installati; ora valida
  copiata a Linux al boot, flag power-loss correttamente rifiutato. La retention
  fallisce nei cicli POR/WDOG senza batteria principale. Con batteria collegata
  la radio resta accesa senza cavo diretto e RTC/Linux avanzano concordi;
  nessun problema d'ora osservato nel funzionamento standalone a batteria.
  U24 ha verificato l'halt Linux con p10 smontata; poweroff elettrico non
  disponibile secondo il kernel. La retention a radio spenta resta aperta; l'uso
  dell'ora OS per HTTPS e il recupero dopo batteria esaurita attendono U15/U25;
- validare LTC2944 e INA226 con parametri da schema e confronto strumentale.

Criterio: dati coerenti e ripetibili, distinguendo driver-bound da funzione verificata.

### 7. Cellulare

- power sequence sicura del Telit;
- identita USB/UART e SIM detect;
- registrazione rete e dati con SIM di test.

Candidata ram14 progettata offline: GPIO da DT Android di produzione, USB
CDC-ACM/option, AT, PIN senza persistenza, PPP sul contesto 3 e cleanup
fail-closed. Criterio: modem identificato, collegato con IP/DNS/HTTP realmente
instradati su `ppp0` e riportato in stato sicuro; [ricerca e procedura](ram-test-6.18/cellular-status.md).

### 8. DAB

Il controllo e la ricezione DAB sono verificati in RAM: due scansioni 0..40
hanno trovato tre servizi freschi e il primo e stato udito sugli speaker
interni dall'utente nella prova precedente. La r8 esatta ha completato boot
dopo POR e inspect; la r9 ha completato boot, scansione fresca con 57 servizi
nel nuovo luogo e catalogo di 57 nomi in quattro multiplex. Stop e cleanup
sicuri, senza scritture eMMC in quella fase. La riprova r9 con alimentatore
ha confermato Radio1 udibile, volume, mute/unmute, Stop e FM 98,7 MHz dalla
UI; 4 RADIO in EMMEDAB non ha dato audio riconoscibile. Restano frequenze
per servizio, EMMEDAB e margine RF. La sola app DAB e stata installata su
p10 con catalogo da 57 voci e rollback U12; Radio1 DAB e FM 94,2 MHz sono
state udite dalla UI persistente, con stop/start e cleanup verificati. Resta
il POR dopo l'installazione. Non
ripetere scansioni senza scopo e non eseguire automaticamente ClearDB:
AutoSearch ricostruisce il DB tuner. Vedere [stato DAB](ram-test-6.18/dab-status.md).

## Gate della persistenza

Le scritture eMMC su p10 e la configurazione di avvio sono state completate.
Identificazione del target, recupero del nuovo sistema, verifica della
candidata e regressioni mirate sono documentati nel piano UI. Non e necessario completare prima
la UI, U10 o la persistenza applicativa U27. Il loro stato non viene promosso
con l'installazione. Le procedure RAM congelate mantengono il proprio contratto.

Il primo prototipo utile deve:

- avviarsi senza dipendere da Android;
- mostrare una UI e ricevere touch/controlli;
- riprodurre FM e audio locale;
- avere rete funzionante;
- leggere un supporto esterno;
- spegnere e ripristinare radio e amplificatore in sicurezza;
- dichiarare esplicitamente le funzioni ancora aperte.
