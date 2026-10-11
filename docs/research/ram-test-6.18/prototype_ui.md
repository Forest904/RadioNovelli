# Sistema e UI del prototipo

Linux 6.18 e LVGL avviano una Home silenziosa dalla eMMC. L'app si aggiorna
separatamente via seriale; preferenze, reti Wi-Fi e bond Bluetooth sopravvivono
al POR. La [matrice periferiche](../peripheral-status.md) distingue risultati
live, conferme dell'utente e verifiche solo offline.

## Funzioni e limiti

| Funzione | Risultato | Limite ancora aperto |
| --- | --- | --- |
| UI U01-U09 | Base LVGL, display/touch, encoder, pulsanti, tastiera/password e carosello | Contratti asincroni provati sul PC; rifiniture visive non tutte ricollaudate live |
| FM U10-U12 | Ascolto, slider/card, ricerca avanti/indietro, scansione ordinata, volume/mute/Stop e POR | Filtro qualita e nome RDS UI positivo non qualificati |
| Wi-Fi U13 | Ricerca, lista touch, WPA2, DHCP/DNS e POR | Errori password/DNS non indotti live nella qualifica U13 |
| Web U14/U15 | Catalogo Italia/Roma e MP3 HTTP/HTTPS, AAC-LC, HE-AAC v1/v2, HLS | Catalogo non garantisce stream attivo; singolo HLS con timeout intermittenti |
| CD U16/U17 | TOC, tracce, pausa/ripresa, seek, repeat/shuffle, eject e disco assente | Parte della chiusura deriva da conferma utente di prove in altra chat |
| microSD U18-U20 | Scanner, WAV e MP3 implementati/testati offline | Nessun ascolto UI sulla radio; reader assente nel preflight persistente |
| Bluetooth U21/U22 | Pairing e Web/CD nelle Beats Fit Pro nelle prove precedenti | Bug attuali: audio intermittente regolare su FM/DAB/Web riferito dall'utente e stato Impostazioni non aggiornato; casi di errore e switch CD ancora aperti |
| Display U23 | Quattro livelli, timeout che conserva FM, standby e wake in Home | Zero PWM resta acceso al minimo |
| Arresto U24 | FM fermata, cleanup, sync, smontaggio e halt | Spegnimento elettrico non dimostrato; Web/CD/BT da riprovare |
| Ora U25 | Regolazione manuale, sync NTP, RTC/Linux concordi, HTTPS e FM | Italia fissa v1; retention a radio realmente spenta aperta |
| Persistenza U26-U28a/U27 | Autoboot, app update/rollback, preferenze, reti, bond e reconnect dopo POR | Non equivale a integrazione completa U28b/U29/U30 |
| Camera C1/C2 | VGA, anteprima r16, galleria e 26 foto persistenti | Bundle selezionato temporaneamente; quota piena e prestazioni da migliorare |
| Microfoni | J18/J19 e duale registrati/ascoltati nella UI RAM r4 | Nessuna installazione persistente; bias dopo FM/DAB da correggere |

L'Italia e il perimetro del catalogo Web preparato sul PC: 1617 voci Italia,
2 nella selezione Roma iniziale, non esaustiva. Nessun editor di URL sulla
radio. Multilingua, temi aggiuntivi, directory Web consultate dalla radio,
preferiti/preset/coda modificabile e Bluetooth ricevente non sono impegni v1.

## Matrice audio

| Sorgente | Speaker interni | Speaker esterni / cuffie cablate | Bluetooth |
| --- | --- | --- | --- |
| FM | UI verificata | Endpoint esterni provati; T4B in cuffia udibile, integrazione UI non qualificata | Bloccata fino a PCM T4B riconoscibile |
| DAB | Radio1 verificata in RAM e app persistente | Non qualificata dalla UI | Non qualificata |
| Web | Verificato | Coppie non abilitate | Beats Fit Pro, anche collegamento durante Play |
| CD | Verificato | Coppie non abilitate | Beats Fit Pro, link prima di Play; switch durante Play aperto |
| microSD WAV/MP3 | Solo test offline | Non abilitate | Non abilitata |

Web/CD danno priorita al Bluetooth connesso; perdita link senza fallback
automatico agli speaker. CD 44,1 kHz S16 stereo viene convertito a 48 kHz
A2DP. Presenza del PCM BlueALSA e ascolto sono prove distinte.

## Sistema persistente e recupero

U26/U28a sono completate. Il target autorizzato e esclusivamente p10;
non formattare altre aree, modificare la tabella partizioni o riscrivere
il bootloader. Prima di una nuova scrittura rileggere l'identita effettiva.

| Identificatore | Valore osservato |
| --- | --- |
| eMMC | `8GSD4R`, CID `150100384753443452137c5b58e83400` |
| Selettore U-Boot / Linux | `mmc 1:a` / `/dev/mmcblk2p10` |
| p10 | start `3272704`, size `716800` settori; ext4, label `uppylite` |
| UUID p10 | `0d52e73e-cf1f-43d0-a574-ae29aab6fb90` |
| Marker | `/radio4g-layout` = `radio4g-u28a-v1` |
| Mount | `/persist`, normalmente `ro` |
| Rescue p6 | settori `2183168..3231743`, UUID `f43c9abd-6ddd-4258-a9e0-9940e5fcb872` |

U-Boot interpreta la partizione in esadecimale: `1:a` e p10, `1:10` e p16.
`bootcmd=run bootcmd_radio4g` carica il trio da `radio4g_path`, passa l'UUID
al kernel e usa `bootcmd_rescue` da p6 se il caricamento fallisce.
Questo fallback non garantisce recupero da un errore avvenuto dopo il boot.
L'ultima selezione persistente documentata e `/boot/u27-2f85d138ea52`;
il bundle Camera r16 e stato provato con selezione temporanea, senza `saveenv`.
Rileggere ambiente e hash live prima di assumere quale app sia corrente.

Configurazione precedente:
`firmware/evidence/serial/u26-u28a-emmc-connected/uboot-environment-before.txt`.
Per tornare manualmente alla rescue da U-Boot:

```text
setenv bootcmd 'run bootcmd_rescue'
saveenv
```

Il comando modifica l'ambiente persistente: usarlo per il recupero, non per
una prova RAM. `bootcmd_rescue` e file p6 sono conservati. Restano disponibili
YMODEM, gli [indirizzi RAM](README.md#contratto-comune) e gli artefatti locali
U28a in `firmware/ram-test-6.18/artifacts-u28a-development-r4/`.
Usare dimensioni e CRC del manifesto del bundle scelto, non quelli di un'altra release.

Layout applicativo: `/app/releases/SHA256/`, link relativi `/app/current`
e `/app/previous`; dati separati in `/radio4g-data/`. Kernel/initramfs/DTB,
moduli, firmware e servizi devono restare un insieme coerente. Un bundle
camera o un nuovo driver non si distribuisce come sola app.

### Capacita eMMC osservata

Ispezione seriale in sola lettura: eMMC 7.818.182.656 byte (7456 MiB),
CID e geometria p10 invariati. Radio avviata in RAM senza eMMC montata,
`tainted=0`; `boot0`/`boot1` con `force_ro=1`.

| Area | Dimensione partizione | Blocchi liberi nel filesystem |
| --- | ---: | ---: |
| p1 / p2 | 16 MiB ciascuna | Ruolo/contenuto da verificare |
| p3 estesa | 1912 MiB | Contenitore p5..p10, non spazio aggiuntivo |
| p4 `data` | 5314 MiB | 4959,2 MiB, di cui 265,7 riservati |
| p5 `system` | 1024 MiB | 532,4 MiB; filesystem effettivo 992,1 MiB |
| p6 `RESCUE` | 512 MiB | 487,5 MiB, di cui 25,6 riservati |
| p7 `device` / p8 / p9 | 8 / 6 / 2 MiB | Contenuto da preservare finche non identificato |
| p10 `uppylite` | 350 MiB | 95,2 MiB, di cui 17,5 riservati |
| Coda fuori partizioni | 190 MiB | Non equivale a spazio filesystem utilizzabile |

Contatori letti direttamente dai superblock, senza mount: includono metadati
nell'allocato e non sono un inventario dei file. p4 e p5 hanno etichette del
layout precedente; contenuti attuali non ispezionati. I primi 8 MiB precedono
p1 e non vanno trattati come spazio libero. `boot0`/`boot1` sono aree hardware
separate, 31,875 MiB ciascuna; posizione effettiva di U-Boot e ambiente ancora
da accertare, non deducibile dalla loro presenza o da `force_ro`.

Per ampliare i dati, valutare prima il riuso del filesystem p4 esistente,
con directory dedicata, senza modificare tabella, p10 o boot. Richiede
inventario contenuti, salvataggio/migrazione, transazioni dati e verifica
applicativa; p4 non e inclusa nella precedente autorizzazione di scrittura p10.
Allargare p10 richiederebbe invece intervenire sul contenitore esteso e sulla
p4 adiacente: non e un semplice resize nel vuoto. Prima di ripartizionare
servono mappa delle aree di boot/ambiente, backup verificato MBR/EBR e aree
interessate, rescue da POR e piano settori/rollback preciso.

Evidenza: `firmware/evidence/serial/emmc-layout-inspection-live/`, transcript,
contatori decodificati e manifesto SHA-256. Nessuna scrittura eMMC o `saveenv`
eseguita nell'ispezione; nessuna nuova qualifica funzionale delle periferiche.

### Aggiornamento e arresto

Trasferire l'app sotto `/tmp` via seriale e confrontare SHA-256 host/target.
Il gestore ferma la UI, richiede cleanup, verifica la release, commuta il
link con rename e conserva `previous`; termina con sync e remount `ro`.

```sh
radio4g-app update /tmp/FILE SHA256
radio4g-app start
radio4g-app stop
radio4g-app rollback
radio4g-app shutdown
```

`FILE` e `SHA256` sono segnaposto. Update e rollback della sola app sono
verificati live, anche dopo POR; non cancellano i dati U27. Per spegnere
attendere cleanup, sync e marker di smontaggio `U24_STORAGE_UNMOUNTED`
(`U28A_STORAGE_UNMOUNTED` nel launcher iniziale), poi halt. Non basta vedere
Home o un processo terminato. Il kernel ha riferito
`Power off not available: System halted instead`; `reboot -f` ha fallito,
quindi per le prove di boot e stato necessario un POR fisico.

`radio4g-install` richiede dispositivo/CID/geometria/UUID e scrive file nel
filesystem esistente; non formatta. Il trasporto `push-xmodem` controlla
CRC/EOT e SHA-256: l'applet BusyBox `rx` usata ha exit status invertito,
percio il solo codice di uscita non prova il trasferimento.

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

La UI inizializza MAX98089 via PCM/ALSA senza campioni prima del routing:
registro `0x51` da `0x01` a `0x81`. Sono confermati FM udibile, volume nei
due versi, mute/unmute, Stop e Home silenziosa. Conservare le
[invarianti FM/audio](audio-fm-validated.md#invarianti-obbligatorie).

U11 ha verificato ricerca nei due versi e scansioni ordinate 76/79;
U12 scansioni 66/67 anche dopo POR e fallback alla frequenza. Strength e
stereo raw non distinguono qualita/fruscio: nessuna soglia introdotta.
In 46 misure U12 nessun RDS same-tune valido. PS/PI/radiotext devono essere
coerenti e ripetuti sulla stessa sintonia; nome positivo UI ancora da provare.
La baseline RDS a 87,6 MHz resta valida; PI `0x5241` a 98,7 con PS NAK `fa`
non prova il nome della stazione. Ricerca T4B non riesercitata dopo U11.
Evidenze: `u10-codec-live/`, `u10-codec-resume/`, `u11-slider-scan/`,
`u11-slider-scan2/`, `u11-quality/`, `u12-live/` sotto `firmware/evidence/serial/`.

## Media, rete e Bluetooth

**Bug Bluetooth aperti:** l'utente segnala audio a tratti con cadenza costante
su FM, DAB e Web, e testo di stato nelle Impostazioni non aggiornato anche
con cuffie connesse; il Wi-Fi aggiorna correttamente la propria voce.
[Segnalazioni e prossimo test](bluetooth-status.md#bug-attuali-segnalati).
Le coppie FM/DAB->BT riportate nella segnalazione richiedono riconciliazione
con la matrice precedente e identificazione della build/routing effettivi.

Web: errori URL/TLS, ora 1970 e perdita rete HLS hanno prodotto messaggi e
silenzio. HE-AAC v1/v2 ascoltati con campioni finiti, senza isolare ogni Stop.
U25 ha poi verificato ora valida e HTTPS, superando il vecchio vincolo di
attestazione manuale per boot nel percorso collaudato. Raro Stop FM senza
ACK: stato hardware sicuro osservato, recupero software provato solo sul PC.

CD U16/U17 e chiuso sulla conferma utente del 6 ottobre 2026, incluse prove
in altra chat senza transcript/hash acquisiti qui. Il manifesto locale di
`u17-hit-test` presenta tre discrepanze, segnalate nell'[indice delle evidenze](../README.md#fonti-ed-evidenze);
non e una verifica crittografica riuscita di quella cattura. U22 ha ascoltato CD nelle
Beats con speaker muti e cinque retry massimi su `EIO` transitorio; perdita
link e ripresa provate anche via seriale. Lo switch CD durante Play ha
incontrato `le-connection-abort-by-local` e resta da dimostrare.

U18-U20 sono inclusi nelle app successive, ma il bundle separato e i tre
gate live restano non collaudati. Scanner ricorsivo fino a 2048 file con
identita USB, BLKROSET e mount RO; WAV PCM U8/S16/S24/S32/F32 LE mono/stereo
8..96 kHz; MP3 CBR/VBR 8..48 kHz tramite FFmpeg. Seek MP3 lineare dall'inizio,
durata talvolta stimata. Prima prova: reader `0424:2240`, poi mount reale,
WAV, MP3, controlli, rimozione, cambi sorgente e cleanup. Nessuna scrittura SD.

U21 ha verificato pairing, disconnessione/reconnect, perdita, Dimentica e
nuova associazione. Cancel durante Pair, rifiuto/device assente, secondo bond
e helper indisponibile restano gate di errore. La persistenza e in U27.
Dettagli e prove: [Wi-Fi](wifi-network-validated.md),
[storage/CD](storage-media-status.md), [Bluetooth](bluetooth-status.md).
Evidenze UI conservate sotto `firmware/evidence/serial/u13-*`, `u14-*`,
`u15-*`, `u16-*`, `u17-*`, `u18-u20-live/`, `u21-*`, `u22-*`.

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

## DAB, Camera e microfoni

La app DAB persistente ha ricaricato 57 voci dopo stop/start e riprodotto
Radio1 e FM 94,2 MHz. POR successivo ancora da qualificare. Catalogo in
`/persist/app/dab-catalog.tsv`, in RAM `/run/dab-catalog.tsv`; frequenze zero
perche non affidabili. Nessun ClearDB automatico. [Risultati DAB](dab-status.md).

Camera C2 r16: anteprima, orientamento e galleria da POR con boot temporaneo;
nessun nuovo scatto per quota. [Camera](camera-status.md) contiene vincoli,
bundle, hardware e prove. [Microfoni](audio-fm-validated.md#microfono):
voce verificata RAM r4, bias dopo FM/DAB e archivio persistente ancora aperti.

## Interazione e stile approvati

Display 1024x600, navigazione Home/Radio/Musica/Impostazioni, mini-player
legato alla sorgente realmente in ascolto. Esplorare una card o cambiare
scheda non avvia audio; selezione touch esplicita. Manopola destra volume e
mute; sinistra navigazione/sintonia, pressione breve standby e lunga arresto
senza eseguire anche l'azione breve. Dopo timeout il primo touch risveglia.

Riferimento visivo approvato: [componenti U03](ui-wireframes/v2/components.html)
e [tema](ui-wireframes/v2/theme.css), utili per mantenere coerenza LVGL.
Fondo/superficie/selezione `#faf6ef/#fffcf7/#f2d4bc`, testo `#35312d`,
secondario `#6f675e`, focus `#805334`, errore `#8b392b`. Titolo 28 px,
testo 21 px, dettagli 18 px; font DejaVu Sans nella build. Touch minimo
48x48, margini 24, spaziature 8/16/24, angoli 10 px. Focus e ascolto distinti,
stati comprensibili senza affidarsi al colore. Il mock resta un riferimento
grafico: comportamenti simulati o superati non sono requisiti hardware.

## U30: polishing UI del prototipo v1

Milestone aperta dedicata al design e alla bellezza del prototipo: riprodurre
fedelmente le immagini in `ui-wireframes/`, andando oltre una UI soltanto
funzionale. Riferimenti principali: [Home](ui-wireframes/v1/01-home.png),
[Radio](ui-wireframes/v1/02-radio.png), [Musica](ui-wireframes/v1/03-musica.png)
e [Impostazioni](ui-wireframes/v1/04-impostazioni.png). Componenti e tema v2
supportano l'implementazione; le immagini restano il riferimento per la resa
visiva richiesta. Eventuali differenze necessarie per le funzioni attuali
vanno rese esplicite nel confronto, senza ripristinare comportamenti superati.

Perimetro: composizione, proporzioni, gerarchia, tipografia, palette, icone,
card, spaziature, allineamenti, controlli e stati selezionato/attesa/errore.
Estendere la stessa coerenza alle pagine Camera, galleria e Microfono.
Conservare leggibilita, bersagli touch e reattivita, senza regredire audio,
navigazione, stato delle connessioni o sequenze di arresto.

Chiusura: confronto affiancato di tutte le schermate principali a 1024x600
con le immagini, correzione delle differenze visive non motivate, assenza di
testi troncati/sovrapposizioni, verifica di resa RGB565 e touch sulla radio,
poi approvazione visiva dell'utente. Il solo simulatore non chiude la milestone.
La dimostrazione finale v1 richiede anche i gate funzionali U29; i due bug
Bluetooth mantengono verifiche dedicate e non si chiudono con il polishing.

## Architettura e build

Thread LVGL senza attese hardware: richieste asincrone identificate,
stato osservato separato da quello desiderato e un solo proprietario audio.
Stop prioritario; cleanup non confermato blocca una nuova attivazione.
Esplorare il catalogo non cambia ascolto; nessun autoplay dopo errore o boot.
Password e chiavi non vanno nei log. Sorgenti in `tools/prototype-ui/`.

Da WSL/Linux, con dipendenze predisposte:

```sh
bash tools/prototype-ui/build-web-media.sh host
bash tools/prototype-ui/build-web-media.sh arm
bash tools/prototype-ui/build-bluetooth-client.sh host
bash tools/prototype-ui/build-bluetooth-client.sh arm
bash tools/prototype-ui/build.sh
bash tools/prototype-ui/build-linux.sh
```

`build.sh` esegue CTest; `run.sh` avvia il simulatore. `RADIO_UI_BUILD_DIR`
seleziona l'output; usare filesystem Linux per estrazione/build LVGL.
Packager: `package-ram.py`, `package-persistent.py`, `package-u27.py`,
`package-bluetooth.py`; usare `--help` e manifesti del bundle pertinente.
Build/test PC e ARM-QEMU non chiudono gate live. Recupero, baseline e
copertura di ogni release restano distinti dal numero di test superati.
