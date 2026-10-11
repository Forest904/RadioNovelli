# Stato delle periferiche

Matrice sintetica dei percorsi osservati live. `Verificato` vale soltanto per il percorso indicato; progetto elettrico, firmware storico o solo probe non bastano.

**U18-U20: bundle separato preparato e non collaudato sulla radio.** Il binario
U22 installato ne contiene le funzioni. Le relative righe riportano implementazione
e verifiche offline; i tre gate live restano aperti. La lettura microSD RAM
gia qualificata non costituisce collaudo del nuovo indice/player applicativo.

| Periferica | Stato | Percorso verificato | Residuo |
| --- | --- | --- | --- |
| console J62/UART4 | verificato | U-Boot e Linux su `ttymxc3`, 115200 8N1 | nessuno |
| boot RAM | verificato | YMODEM -> CRC U-Boot -> zImage/initramfs/DTB -> `rdinit=/init`, senza eMMC | mantenere non persistente durante il bring-up |
| eMMC | U26/U28a verificata come base di sviluppo persistente | `8GSD4R`, circa 7,28 GiB, CID live; p10 `uppylite` scelta dall'utente, Linux 6.18/UI installati con hash riletti e 294398 KiB liberi; POR con autoboot U-Boot non interrotto, mount p10 `ro`, UI attiva; update seriale persistente e rollback live; p6 rescue conservata | FM UI U10 verificata separatamente; rete/media non rieseguiti end-to-end |
| dati applicativi U27 | collaudata per v1 sulla r16 | COM8 dopo POR finale: app r16 `9116a929...a74154`, preferenze e Wi-Fi con SHA-256 invariati, Home silenziosa, Wi-Fi automatico con IP `10.99.2.70` e DNS `10.99.2.23`, bond Beats valido e `U27_RECONNECT attempt=1 result=connected` con BlueZ `Paired/Trusted/Connected: yes` e A2DP Source. Il timeout intermittente di `ifconfig wlan0 up` e stato corretto da 1,5 a 6 s; il POR finale ha misurato 1590 ms. Provati live dati assenti/corrotti, AP e Beats indisponibili, rollback U25, FM/Stop e Web/Stop sulle Beats. p10 `ro`, amplificatore spento, nessun `aplay`, `tainted=0`; initramfs `2f85d138...3b1e7f`, bootloader e p6 rescue conservati | L'utente accetta Italia fissa per v1 e CD non riascoltato senza disco. Password errata, Dimentica e fault eMMC non indotti live; la successiva disconnessione Beats coincide con cuffie riposte o usate altrove, confermato dall'utente. [prove](ram-test-6.18/prototype_ui.md#u27-persistenza-preferenze-reti-e-bond--collaudata-per-v1) |
| MAX98089 | verificato nei percorsi provati | ALSA 48 kHz -> playback/capture -> cuffie e mixer speaker | microfoni e route non ancora chiusi |
| TPA3116D2 | verificato | GPIO power/fault/unmute -> amplificatore -> cleanup inverso | qualifica potenza/distorsione strumentale |
| speaker interni L/R | verificati | MAX98089 -> TPA3116D2 -> speaker interni, toni e FM udibili | separazione stereo con sorgente adatta |
| speaker esterni L/R | verificati | route separate -> RL2/J34 sinistro, RL1/J33 destro | nessuno |
| cuffie L/R | verificate | MAX98089 -> jack, scale separate e T4B INB1/INB2 udibile | jack detect non qualificabile sul cablaggio attuale |
| microfoni | sospesi | MIC2 acquisisce, ma senza voce riconoscibile | microfono noto su J19 o headset compatibile |
| T4B FM | U10 audio e U11 v1 UI chiuse live; U12 chiusa per il perimetro v1 provato | UART5 PIO -> T4B -> MAX98089 -> speaker; U11 Search nei due versi, slider e card, scansioni ordinate 76/79. U12: due passate su frequenze buone/scarse, strength e stereo raw sovrapposti; nessuna frequenza di solo fruscio identificata, quindi catalogo U11 conservato senza soglia. App U12 `30e5f7bd...ac9adb88` installata da sola con r16 come `previous`; scansione ordinata di 66 candidati e cleanup `safe=1`, aggiornamento da Impostazioni, slider/card, 101,9 e 104,5 ascoltate 9/10, Stop e Home silenziosa confermati dall'utente. Dopo POR: hash app riletto, scansione ordinata 67, Home silenziosa e catalogo popolato confermati dall'utente, GPIO sicuri, p10 `ro`, `tainted=0` | Filtro di ascoltabilita non qualificato: occorre acquisizione audio T4B con controllo di solo fruscio. Nessun `FM_SEARCH` nel log U12, percio ricerca T4B nei due versi non riesercitata dopo U11. [prove](ram-test-6.18/prototype_ui.md#u12-qualita-del-catalogo-e-rds-same-tune) |
| RDS | baseline storica verificata; UI U12 con fallback live | a 87,6 MHz PI/PS `R1`/radiotext coerenti nella baseline; 98,7: PI `0x5241`, PS NAK `fa`, senza nome attribuito. In 46 misure U12 nessun RDS same-tune valido; app U12 mostra frequenza se PS/PI/radiotext non sono coerenti e ripetuti sulla sintonia corrente. L'utente conferma assenza di nomi inventati su 101,9 e 104,5 | Ramo positivo del nome UI e seconda stazione RDS same-tune da provare live; nessuna qualifica di freschezza dei buffer tuner. [prove](ram-test-6.18/prototype_ui.md#u12-qualita-del-catalogo-e-rds-same-tune) |
| DAB controllo | verificato | UART5 -> AutoSearch 0..40 -> Searching/Sorting/Playing -> Stop; MCU `0.0.8.10` | rischio teorico seriale a otto bit dopo wrap |
| DAB ricezione/audio | ascolto speaker verificato; r8/r9 avviate live in RAM | tre servizi freschi e ascolto indice 0 nella prova precedente; r8 esatta dopo POR con CRC/inspect/cleanup; r9 dopo POR: AutoSearch 0..40 con 57 servizi freschi e catalogo di 57 nomi in quattro multiplex. Con alimentatore, Radio1 ascoltata dalla UI, volume, mute/unmute e Stop confermati; FM 98,7 MHz ascoltata dalla stessa UI con Stop e cleanup sicuro. App DAB `2a00a4b4...ae7f6a7` installata su p10 con 57 nomi e previous U12; Radio1 DAB e FM 94,2 MHz ascoltate dalla release persistente, stop/start e catalogo 57 verificati, p10 `ro`, `tainted=0` | I 57 nomi riutilizzati nella riprova UI non costituiscono una seconda scansione fresca; 4 RADIO (EMMEDAB) senza audio riconoscibile, altre voci riferite funzionanti senza conferma puntuale; frequenze per servizio e margine RF ignoti; POR dopo installazione non ancora provato; [ricerca e collaudo](ram-test-6.18/dab-status.md) |
| Wi-Fi WL1837 | percorso Linux e U13 UI v1 verificati | USDHC1/SDIO -> `wl18xx` -> `wlan0` -> WPA2/DHCP/DNS/IP/HTTP; dalla UI ricerca, lista touch scorrevole e connessione WPA2 confermata dall'utente, `wpa_state=COMPLETED`, IP/DNS/route live; stop con Wi-Fi rilasciato e p10 smontata; cold boot POR con U13 persistente, Home visibile e nessun autoconnect | Password errata/rete assente ed errore DNS alla connessione provati sul PC, non indotti live; reti salvate rinviate a U27; RF/throughput, enterprise, WPA3-only, captive portal e `regulatory.db` fuori gate |
| catalogo Web U14 | verificato live per selezione/esplorazione v1 | update della sola app via COM8 con SHA-256 riletto; 1617 voci Italia, 2 della selezione Roma iniziale; utente conferma scorrimento e pagine Italia, selezioni Italia/Roma e tre stati assente/vuoto/invalido con ritorno Home; backend registra selezioni senza playback, p10 `ro`, `tainted=0` | Roma non esaustiva; 1531 controlli dichiarati dalla directory non sono prove stream; ascolto e residui U15 nella riga seguente |
| Web audio U15 | chiusa per v1, solo Web -> PCM -> speaker interni | FFmpeg statico installato come sola app, current SHA-256 `baecf196...fdff13`, previous candidata `0f014275...62bd24a`, p10 `ro`, `tainted=0`; 23 CTest PC; audio MP3 HTTP/HTTPS, AAC-LC, HE-AAC v1/v2 e HLS confermato dall'utente; volume/mute, touch, Stop e cleanup `safe=1` sulle emittenti live; blocco ora 1970, errori URL/TLS e perdita rete durante HLS con messaggi/silenzio confermati; catalogo normale 1617/2 ripristinato | Per HTTPS resta l'attestazione manuale per boot: RTC nel kernel verificato, ma app non usa ancora la validita dell'ora OS; eventuale sincronizzazione di rete dopo batteria esaurita da integrare. HE-AAC v1/v2 live con campioni finiti (Stop specifico non isolato); singola sorgente HLS con timeout intermittenti; raro Stop FM senza ACK: hardware sicuro osservato, recupero nuova release provato PC ma non nel ramo live; taglio rete seriale ha dato cleanup Wi-Fi non confermato, audio sicuro; nessun'altra uscita promossa |
| Musica/CD U16 | chiusa v1, CD verso speaker interni | TOC e durate, selezione, scorrimento verticale, ascolto, Stop e disco assente: tutti i test confermati superati dall'utente il 6 ottobre 2026, incluse le prove svolte nell'altra chat; ultima release identificata `070711b2...b3b0312` | qualifica limitata agli speaker interni; conferma finale utente distinta dai transcript locali |
| Controlli CD U17 | chiusa v1 | Pausa/Riprendi, Precedente/Successiva, Seek +/?, Repeat traccia, Casuale, fine disco ed Espelli: tutti i test confermati superati dall'utente il 6 ottobre 2026; collisione ID CD/Web risolta e comandi 0/1/2/3 osservati sulla `070711b2...b3b0312`; 25/25 CTest passati | chiusura accettata sulla conferma utente delle prove nell'altra chat; transcript e hash di quelle prove non acquisiti qui; nessuna nuova coppia sorgente/uscita |
| display LVDS | verificato | IPUv3 -> LDB -> LVDS -> 1024x600 RGB565, otto barre stabili da POR | nessuno nel profilo corrente |
| backlight | verificato con limite | PWM1/GPIO_9 -> regolazione visibile fino al minimo | zero software resta acceso al minimo; spegnimento con alimentazione radio |
| UI display/timeout/standby U23 | conclusa live sulla r4 `50b89fd7...33b633` | Slider a quattro livelli percepibili (PWM 0/8/9/10), zero ancora acceso; FM udibile durante timeout, primo touch consumato, standby silenzioso con player/T4B/amp sicuri, wake in Home senza autoplay confermati dall'utente; p10 `ro`, `tainted=0`, cleanup finale | Prova standby/GPIO completa su r1 e timeout/FM/slider confermati su r4; Web/CD/BT non riascoltati su U23, conservano i gate U22; preferenze U27 e arresto U24 separati; [evidenza](ram-test-6.18/prototype_ui.md) |
| UI arresto ordinato U24 | percorso FM e boot persistente verificati live | r4 `0767e48e...d5ac3`: FM udibile, pressione lunga con messaggio, audio fermo, ricevuta cleanup, GPIO sicuri, sync, p10 smontata e halt; kernel `Power off not available: System halted instead`. Launcher `7ad594c4...6470d` nell'initramfs `b2ad3206...ae78`; boot automatico da POR con Home senza autoplay, p10 `ro`, `tainted=0` | Ripetere arresto dal boot U24 automatico, Web/CD/BT e fault live; spegnimento elettrico non dimostrato. Un POR ha fallito inizializzazione PMIC, il successivo e riuscito; [prove e recupero](ram-test-6.18/prototype_ui.md#u24-arresto-ordinato--percorso-fm-e-boot-persistente-verificati-live) |
| touch | verificato | I2C3 `0x38` -> `edt_ft5x06` -> eventi raw, bordi e cinque punti; U05 LVGL: quattro bersagli, dodici righe e scorrimento confermati live | uso UI sotto carico audio/rete |
| manopole | verificate | GPIO quadratura -> due `rotary-encoder` -> `REL_DIAL` in entrambi i versi | integrazione con audio reale nella UI |
| power/mute | verificati | push sinistro -> `KEY_POWER`; push destro -> `KEY_MUTE`; press/release attivi bassi | integrazione con audio reale nella UI |
| LED manopole | verificati | I2C3 `0x60` -> PCA9685 canale 0 -> entrambi gli anelli -> OE/registri ripristinati | altri canali/colori quando richiesti dalla UI |
| Bluetooth/BLE | verificato | ram13q: WL1837MOD su UART3 PIO/RTS-CTS 3 Mbit/s -> HCI BR/EDR+LE -> BlueZ/BlueALSA A2DP Source -> Beats Fit Pro; `bondable`, bond/trust, SDP Audio Sink, stereo 60 s, reconnect, Wi-Fi+A2DP 120 s, regressione FM e cleanup completo `tainted=0` | profili diversi da A2DP Source e qualifica RF/throughput restano fuori gate; [procedura](ram-test-6.18/bluetooth-status.md) |
| Pairing Bluetooth UI U21 | percorso principale verificato live; gate di errore aperti | Bundle `r2` installato via COM8 con SHA; runtime verificato, helper Source avviato, Beats Fit Pro cercate/associate/connesse con Audio Sink e PCM BlueALSA; disconnessione/riconnessione, perdita link rilevata con ritardo, Dimentica annullato e confermato, nuova associazione; stop/start app conserva bond/link/PCM e cleanup confermato; Wi-Fi IP/ping e Web sugli speaker con link BT attivo | 48 risultati quasi tutti con nome-indirizzo; cancel durante Pair, rifiuto/device assente, secondo bond, servizio indisponibile/helper stop e POR non provati; bond RAM (U27). Nessun audio inviato alle Beats: Web/CD verso BT richiesti in U22, FM dopo PCM; [piano](ram-test-6.18/prototype_ui.md#u21-pairing-bluetooth-dal-display) |
| Web/CD -> Bluetooth UI U22 | entrambe le coppie ascoltate live con Beats Fit Pro; milestone accettata | Web HTTPS con Wi-Fi: link prima di Play e durante speaker, volume/mute/Stop, perdita senza fallback e ripresa. CD-DA: 44,1 kHz S16 stereo convertiti nell'app a 48 kHz A2DP; ascolto nelle Beats con speaker muti, volume/mute/Stop, minuto continuo, perdita e ripresa nella stessa sessione via seriale. r9 `7aaad889...fd54d0` installata con SHA; cinque tentativi massimi per letture CD transitorie `EIO`, osservate live e recuperate. Stop finale: nessun `aplay`, GPIO sicuri, p10 `ro`, `tainted=0` | CD speaker->Beats durante Play non osservato: tentativo BlueZ fallito con `le-connection-abort-by-local`, quindi resta una regressione mirata; latenza e errore A2DP persistente da misurare. FM->BT bloccata fino a PCM T4B riconoscibile; [procedura](ram-test-6.18/prototype_ui.md#u22-web-e-cd-verso-bluetooth-ascolto-live-verificato) |
| microSD J7 | verificata | USB2244 `0424:2240` -> U13 port 4 -> `2184200.usb` -> blocco rimovibile `/dev/sdN` (osservato `/dev/sda`, partizione `/dev/sda1`); exFAT letto `ro`, doppio SHA-256, copia audio seriale e cleanup `tainted=0`. Distinta dall'eMMC `/dev/mmcblk2`, mai montata | nessuno nel collaudo fondamentale; [procedura](ram-test-6.18/storage-media-status.md) |
| Indice microSD U18 | candidata offline, gate live aperto | scanner ricorsivo annullabile, identita USB, BLKROSET/mount RO, lista unica virtuale e test PC di errori/rimozione simulata; fino a 2048 file | preflight persistente senza reader `0424:2240` enumerato: prima identificarlo; mount reale, inserzione/rimozione, omonimi e touch da collaudare; [bundle](ram-test-6.18/prototype_ui.md#u18-u19-e-u20-bundle-microsd-candidata-offline) |
| WAV microSD U19 | candidata offline, gate live aperto | PCM U8/S16/S24/S32/F32 LE mono/stereo, 8..96 kHz, decoder reale PC/ARM-QEMU, controlli e sink simulato, EOF/errori/seek | nessun ascolto SD sulla radio; speaker, controlli fisici, cambio sorgente e cleanup reale da provare |
| MP3 microSD U20 | gate live aperto | FFmpeg condiviso col Web, CBR/VBR mono/stereo 8..48 kHz campionati, durata/seek/EOF PC e ARM-QEMU; codice incluso nell'app U22 installata | nessun ascolto SD sulla radio; ascolto/tempi SoC da provare, seek lineare dall'inizio e durata MP3 eventualmente stimata |
| lettore CD-RW/DVD-RW J8 | verificato per CD audio | BOM: `CyberNova rwDVD-drive`; unita osservata: bridge Initio `13fd:1140`, `MATSHITA DVD-RAM UJ-85JS FWR7`, `/dev/sr0`. Da cold boot RAM sono verificati identita, media/TOC, lettura CD-DA, eject/reinserimento, WAV ascoltato sul PC, preflight con amplificatore spento e musica corretta su entrambi gli speaker a volume 6/31; cleanup completo e `tainted=0` | lettura DVD dati, masterizzazione CD/DVD e DVD-Video non ancora verificati; [stato e procedura congelata](ram-test-6.18/storage-media-status.md) |
| camera | R16 C2 da POR: anteprima, verso orizzontale, galleria e cleanup verificati | R8: scena/barre e 24 foto persistenti; r12: anteprima, animazione e due scatti fino a 26 foto. R15 ha escluso le miniature come causa del blocco e qualificato BlueALSA in autoboot; r16 separa limite setup e primo frame: tre `CAM_FIRST_FRAME`, movimento/verso confermati dall'utente, cambio pagina fluido, galleria/1:1/touch confermati. `Concludi test`: `state=5 safe=1 count=26 corrupt=0`, helper/OV5640 assenti, p10 `ro`, taint 0. BlueALSA Source in autoboot; Wi-Fi, Beats, FM, volume e Stop confermati senza start manuale. Bundle riprodotto, 43/43 test offline. | Refresh anteprima percepito lento e tempo di scatto da ridurre: FPS/latenza non misurati r16. Aggiungere schermo intero, swipe, zoom e rotazione; rifinire/verificare Elimina. Quota 33.061.392/33.554.432 byte: scatti rifiutati e messaggio generico; riesaminare poi layout/spazi senza perdere 26 foto. C1 20 scatti, CD, altra luce, rollback e boot persistente aperti. [ricerca e procedura](ram-test-6.18/camera-status.md) |
| RTC PCF85063 | kernel persistente RTC installato; `hctosys` valido e rifiuto power-loss verificati | I2C0 `0x51` -> `rtc0`; con OS=0 Linux ha preso 2026-10-06 18:23:00 UTC al boot (`hctosys=1`); dopo POR/WDOG senza batteria OS=1 e `hwclock` rifiuta; con batteria principale collegata e cavo diretto scollegato, Linux resta acceso e RTC/Linux avanzano concordi fino al controllo 18:33:23 UTC, `tainted=0` | la batteria principale alimenta la radio durante la prova: nessun problema d'ora osservato in questo uso, ma radio realmente spenta/retention non verificate. U24 deve qualificare lo spegnimento; U15/U25 devono integrare attendibilita ora OS, regolazione/scrittura RTC e fonte di rete dopo esaurimento batteria; [prova](ram-test-6.18/prototype_ui.md#rtc-prova-live-e-integrazione-os) |
| UI data/ora e diagnostica U25 | percorso v1 verificato live per ora, HTTPS/Web e FM | r2: sync NTP su richiesta con RTC/Linux concordi e marker `ui-network-ntp`, HTTPS e audio Web confermati; r3: Salva touch/rilettura riusciti, errore di fuso corretto; r4: ora italiana e UTC coerenti sul display, FM udibile e Stop confermati; release corrente `4a6ecd78...2ee5aa` rimuove solo il titolo duplicato, hash riletto, Home senza autoplay, p10 `ro`, amplificatore sicuro, nessun `aplay`, `tainted=0` | rifinitura titolo compilata e verificata nel diff, senza nuovo test visivo su richiesta; SNTP multi-server non autenticato, retention a radio davvero spenta non qualificata; CD non ripetuto senza disco; [piano](ram-test-6.18/prototype_ui.md#u25-dataora-e-diagnostica--candidata-u24-r4) |
| INA226 3,3/5 V | verificato limitatamente | letture circa 3,2825 V e 5,0125 V | confronto con multimetro |
| LTC2944 batteria | design confermato | bus/indirizzo da schema | scaling, sense resistor e letture live |
| modem Telit | candidata RAM progettata, non verificata live | LE910-EU V2, U19 porta 3, SIM J9, GPIO e percorso Android AT/PPP ricostruiti offline | cold boot ram14: PWRMON, USB/AT, SIM/PIN, registrazione, PPP/IP/DNS/HTTP, cleanup e regressioni; [ricerca e procedura](ram-test-6.18/cellular-status.md) |
| Ethernet | porta assente | MAC presente, nessun MagJack/carrier | adattatore USB-Ethernet |

La sessione del 29 settembre ha validato due riprese di 180 s: CD traccia 2
a raw 12/31 e FM 87,9 MHz a raw 14/14. La manopola destra ha controllato
live il volume speaker in entrambi i versi su FM e CD, fino a 0..31, senza
distorsione percepita. Il cleanup ha chiuso con `tainted=0`; la candidata
RAM integrata `ram11l-video-knob` attende un proprio cold boot.

## Prossima milestone

**U26 -> U28a: sistema di sviluppo su eMMC**, prima della ripresa UI U10.
Kernel/initramfs/DTB e userspace devono preservare tutte le periferiche
validate; l'app sara persistente e aggiornabile separatamente via seriale.
Avvio automatico Linux/UI configurato; partizione app sovrascritta senza
backup su richiesta, bootloader conservato. Installazione su p10, rilettura hash,
boot eMMC automatico da POR, update seriale persistente e rollback riusciti.
Nessuna nuova promozione hardware deriva dal piano. Candidata U28a da ram13q con app
separata, manifesti e gestore update/rollback; test host e boot RAM superati.
Dettagli, recupero e gate nel
[documento UI](ram-test-6.18/prototype_ui.md#prossima-milestone-linux-su-emmc-e-aggiornamento-separato-dellapp).

## Documenti operativi

La [UI LVGL](ram-test-6.18/prototype_ui.md) ha completato U01-U04 sul PC
(requisiti, wireframe, stile approvato e simulatore) e U05/U06/U08/U09 live
(display/touch, encoder e pulsanti, tastiera/password e carosello Radio).
I gate live hanno concluso con cleanup sicuro e `tainted=0`; U07 ha
verificato sul PC rilascio asincrono, stop prioritario e blocco dopo errore
di cleanup. Le ultime rifiniture delle card U09 sono verificate solo sul PC.

U10 e collaudata per il percorso FM reale dalla UI: da POR automatico su
p10, Home silenziosa, selezione FM 98,7, stazione chiaramente udibile,
volume nei due versi, mute/unmute e Stop confermati dall'utente. La correzione
inizializza MAX98089 via PCM/ALSA senza campioni prima del routing; il
registro `0x51` passa da `0x01` a `0x81`. Update app SHA-256 e rollback
precedente disponibili; cleanup, GPIO sicuri, p10 `ro` e `tainted=0`.
RDS resta un limite separato: a 98,7 MHz PI `0x5241` ma PS NAK `fa`;
nessun nome o identita Virgin e stato verificato sulla Radio4G. Le prove
silenziose precedenti restano evidenza storica, non una regressione della
golden FM/audio. Dettagli nel [documento UI](ram-test-6.18/prototype_ui.md).

Il piano distingue questi risultati dalle integrazioni ancora da provare
(player MP3/Web, combinazioni sorgente/uscita e persistenza). Le scritture
eMMC sono autorizzate dall'utente; lo stato di collaudo resta invariato.
Procedure ed evidenze sono nel [documento UI](ram-test-6.18/prototype_ui.md).

- [Audio, FM e speaker](ram-test-6.18/audio-fm-validated.md)
- [Wi-Fi e rete](ram-test-6.18/wifi-network-validated.md)
- [Display, touch e controlli](ram-test-6.18/display-touch-controls-validated.md)
- [Storage e media](ram-test-6.18/storage-media-status.md)
- [Bluetooth](ram-test-6.18/bluetooth-status.md)
- [Camera](ram-test-6.18/camera-status.md)
- [Cellulare LTE](ram-test-6.18/cellular-status.md)
- [DAB](ram-test-6.18/dab-status.md)

La golden baseline audio/FM non va retrocessa per periferiche ancora aperte. Aggiornare questa matrice solo dopo un risultato live osservabile e ripetibile.
