# Sistema e UI del prototipo

Linux 6.18 e LVGL avviano una Home silenziosa dalla eMMC. L'app si aggiorna
separatamente via seriale; preferenze, reti Wi-Fi e bond Bluetooth sopravvivono
al POR sulla radio precedente. Sulla nuova unita l'autoboot e la Home sono
verificati; update/rollback e retention dei dati richiedono nuove prove.
La [matrice periferiche](../peripheral-status.md) distingue risultati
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
| Bluetooth U21/U22 | Pairing e Web/CD nelle Beats Fit Pro nelle prove precedenti | Intermittenze audio chiuse sulla conferma utente del 15 ottobre; stato Impostazioni non aggiornato, casi di errore e switch CD ancora aperti |
| Display U23 | Quattro livelli, timeout che conserva FM, standby e wake in Home | Zero PWM resta acceso al minimo |
| Arresto U24 | FM fermata, cleanup, sync, smontaggio e halt | Spegnimento elettrico non dimostrato; Web/CD/BT da riprovare |
| Ora U25 | Regolazione manuale, sync NTP, RTC/Linux concordi, HTTPS e FM | Italia fissa v1; retention a radio realmente spenta aperta |
| Persistenza U26-U28a/U27 | Autoboot, app update/rollback, preferenze, reti, bond e reconnect dopo POR | Non equivale a integrazione completa U28b/U29/U30 |
| Camera C1/C2 | Vecchia unita: VGA, galleria e scatti p4 v15; nuova unita: anteprima VGA | Nuova unita: scatto bloccato dalla verifica p4 |
| Microfoni | Vecchia unita: J18/J19 e duale in RAM, WAV p4 v15 | Nuova unita: registrazione bloccata dalla verifica p4; bias dopo FM/DAB aperto |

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

### Nuova radio in uso dal 15 ottobre 2026

Questa e l'unita di lavoro corrente. Non applicare a essa CID, UUID p4,
contenuti di p6, archivio Camera/Microfono o recupero U-Boot della radio
collaudata in precedenza, descritta piu sotto. Identita osservata via COM8:

| Elemento | Nuova radio osservata |
| --- | --- |
| eMMC | `8GSD4R`, CID `150100384753443452137d1358903400` |
| p10 | U-Boot `mmc 1:a`, Linux `/dev/mmcblk2p10`, start `3272704`, size `716800` settori, ext4 `uppylite`, UUID `0d52e73e-cf1f-43d0-a574-ae29aab6fb90` |
| p4 | `/dev/mmcblk2p4`, start `3997696`, size `10883072` settori, ext4 `data`, UUID `436b6660-170a-4ad0-b345-cf950b83b59f` |
| p6 | UUID `0f85c7ae-e514-440c-a0bf-983f48e7dd30`; contiene `backup/` e `recovery/`, non i file `/boot/rescue-*` della vecchia unita |

Su p10 il vecchio root Ubuntu 16.04.2 e stato rimosso per scelta esplicita
dell'utente, senza backup. Ora contiene il bundle v15 adattato in
`/bundles/p4-e49c0872ee18733a/`, marker `/radio4g-layout` =
`radio4g-u28a-v1`, app in `app/releases/297e55fc6f90a0a54d35d0c7e42a8881dfb8a0b6ccb59b4b28a1f20d91393ee0/`
e `app/current` e `app/previous` diretti a tale release. Il pacchetto
trasferito e rimasto come `/.radio4g-v15-payload.tar.gz` su p10. Kernel
`eb11745e6b52d87773d2589e029b608a4ad1c133dd9f6ba0a34200facb8773bb`,
DTB `a14368d05a50c91bac13af73a2b6962812b9aea29dbf5bed59e91b6f6764af78`
e initramfs installato
`0ee67f251c887ac6896389acbf6649847d275dd83b21d82728a3c2043ee911ce`
sono stati verificati su p10. L'app esterna e stata poi corretta nei 16 byte
dell'UUID p4, resa eseguibile e verificata con il nuovo SHA sopra. Il
manifesto nel tar originale descrive la versione precedente dell'app, non
questa correzione in loco.

L'ambiente U-Boot iniziale aveva CRC non valido e `bootcmd=boota mmc1`.
Ora `radio4g_path=/bundles/p4-e49c0872ee18733a/boot` e
`bootcmd=run bootcmd_radio4g` sono salvati con `saveenv`; il comando legge
il trio da p10, passa l'UUID p10 a Linux e, se il caricamento fallisce,
stampa `RADIO4G_BOOT_FAILED`. **Questa unita non ha un fallback p6 Linux
configurato.** Un reset dopo `saveenv` ha mostrato il countdown U-Boot senza
intervento, il caricamento da p10, `radio4g-ui: OK`, mount p10/p4 RO e Home
visibile confermata dall'utente. Restano disponibili arresto dell'autoboot
su COM8 e boot di manutenzione via YMODEM; non assumere `bootcmd_rescue`.

Su p4 sono state create soltanto `/radio4g/v1/camera/` e
`/radio4g/v1/microphone/`, vuote all'ultimo controllo. Il vecchio contenuto
Android di p4 e la partizione sistema p5 sono rimasti intatti, come scelto
dall'utente per completare prima p10. Non serve riformattare p4 per il
difetto osservato: UUID e geometria coincidono, il superblock era `clean`
e il remount RW/RO manuale e riuscito.

**Blocco p4 da risolvere alla prossima connessione.** Anteprima OV5640
funzionante, ma salvataggio Camera fallito con `CAM_CHILD job=2 status=768`
(exit 3/`ENODEV`) e messaggio `Archivio p4 assente, errato o non scrivibile`;
nessuna foto creata. L'utente riferisce lo stesso errore di archivio per
Microfono e nessuna registrazione. La verifica offline dell'initramfs
installato ha trovato ancora una copia dell'UUID p4 *binario* della vecchia
unita (`2050957e-f703-4505-9f4c-41047bf8f2c6`) in ciascuno di
`usr/bin/radio4g-ui`, `usr/bin/radio4g-camera` e
`usr/bin/radio4g-microphone`; il nuovo UUID binario non compare in essi.
La correzione della sola app esterna p10 non poteva modificare i due servizi
nell'initramfs. Questa e la causa piu probabile del rifiuto, da confermare
con un test di scrittura dei servizi dopo la correzione completa.

Il fix offline e ora preparato ricompilando tutti e tre i programmi da
un unico profilo d'identita, con verifica delle sequenze UUID, SHA-256 e API;
vedere la candidata integrata sotto. Non ripetere la patch della sola app.
Prima di scrivere, rileggere su COM8 CID, geometria, UUID, U-Boot e hash
installati. Installare su p10 il nuovo boot trio con staging, hash e sync;
selezionarlo temporaneamente in U-Boot e salvare la nuova selezione solo
dopo il collaudo, lasciando recuperabile il percorso v15 attuale. P4
richiede solo le directory dati gia autorizzate.
Al POR controllare mount p4 RO, scatto con record/hash e riapertura dopo POR,
poi WAV/sidecar, ascolto e riapertura dopo POR. Chiudere con cleanup,
smontaggio p4/p10, `tainted=0` e GPIO sicuri. Nessuna prova della vecchia
unita promuove queste funzioni sulla nuova.

Alla fine della sessione l'app e stata fermata, p4 e p10 sincronizzate e
smontate, `tainted=0`, amplificatore/DAB sicuri, poi `halt -f` e
`System halted`. Evidenza locale in
`firmware/evidence/serial/2026-10-15-new-radio-p10-*` e artefatti adattati
in `firmware/ui-prototype/initial-v15-new-radio/`, fuori Git.

### Candidata integrata v1 per la nuova radio

#### R8 browser confezionato offline

R8 e confezionato offline come `p4-a32950a9df488be5` in
`firmware/ui-prototype/v1-browser-r8/`; non e installato ne qualificato
sulla radio. R7 `p4-f18f3d3cd80c5b95` resta conservata come candidata
precedente; la baseline installata e il rollback rimangono v15. Nessuna
connessione alla radio o modifica eMMC/U-Boot durante questo lavoro.

La scelta richiesta e Chromium mantenuto: sorgente **155.0.8059.84**, archivio
ufficiale SHA-256 `e2073b7171d9b8b05f4d024ad84f8ae65c568e7514b3cb7a5e80fb824d761104`.
I pacchetti ARMv7 esaminati erano precedenti alla release corrente; non sono
stati adottati. Il binario target e `headless_shell` del medesimo sorgente
Chromium, non un motore diverso: la UI LVGL fornisce tutti i controlli e
non occorre la finestra desktop di `chrome`. La build completa di `chrome`
ha inoltre superato la memoria WSL disponibile; il target ridotto
`headless_shell` conserva il protocollo DevTools e ha superato sul PC
TLS, UI e sandbox/cleanup con eseguibile ufficiale della stessa versione.
La compilazione ARM hard-float da sorgente e terminata. Il binario risponde
a `--version` sotto QEMU Cortex-A9; questo non dimostra avvio completo,
prestazioni, consumo RAM o sostenibilita sulla radio.
[Release Linux upstream del 15 ottobre 2026](https://chromereleases.googleblog.com/2026/10/stable-channel-update-for-desktop_01886704284.html),
[requisiti di build](https://chromium.googlesource.com/chromium/src/+/HEAD/docs/linux/build_instructions.md).

Integrazione implementata offline: LVGL conserva framebuffer e touch; Chromium headless
restituisce frame tramite DevTools pipe privata, senza porta TCP. Barra dell'app
sempre accessibile con Back distinto da Pagina precedente, indirizzo/ricerca e
tastiera touch. Le ricerche senza URL usano Bing: nella prova PC headless
ha restituito risultati, mentre Google e DuckDuckGo hanno mostrato verifiche
anti-bot. Un URL esplicito HTTP/HTTPS resta libero; la risposta del motore
sulla rete della radio non e ancora nota. Audio legacy arrestato prima
dell'avvio, browser muto, nessuna
ripresa automatica. Wi-Fi r7 e servizi di rete restano responsabili dell'uplink;
captive portal esclusi. Il rendering e software: nessuna dipendenza da un
compositor, X11, Wayland o accelerazione Vivante non qualificata. I frame PNG
1024x480 sono richiesti al massimo due volte al secondo; con tastiera aperta
il viewport scende a 1024x216 e il campo attivo viene portato in vista.
Questo compromesso privilegia il mantenimento della UI; fluidita, video e
pagine pesanti restano limiti da misurare. Back e sempre nella UI LVGL,
separato dal processo browser e dalla cronologia delle pagine.

Il target osservato e i.MX6DL rev. 1.3, Cortex-A9 ARMv7 con NEON, ABI
hard-float, 792 MHz e 2 GiB di DRAM. Il boot storico riporta 1917644 KiB
disponibili su 2097152 KiB, con CMA 128 MiB: non e una misura del
`MemAvailable` durante l'app attuale. Display RGB565 1024x600 e touch
FT5x06 evdev restano di proprieta LVGL. Il nuovo userspace dinamico Debian
13 armhf (glibc 2.41) e confinato nel runtime browser: non sostituisce
libc o librerie dei servizi legacy. Le 108 dipendenze sono fissate per
versione e SHA-256 in `tools/prototype-ui/browser/runtime-packages.json`.

Il launcher root nell'initramfs avvia il worker con UID/GID 490, root
read-only, namespace mount/PID/IPC/UTS e `no_new_privs`; Chromium deve
creare la propria sandbox userns/seccomp. Non sono previsti `--no-sandbox`,
helper setuid o eccezioni TLS. Sono esposti soltanto null/zero/random/urandom,
senza framebuffer, input, ALSA o archivi dell'app. La rete disponibile e
condivisa; il resolver viene associato all'apertura (riaprire Browser se una
riconnessione cambia il file DNS). Quando `/etc/resolv.conf` non esiste,
il launcher monta un file vuoto nel proprio namespace: la pagina iniziale
rimane disponibile anche offline e i nomi Internet falliscono senza bloccare
la UI. Camera/Microfono occupati impediscono
l'apertura; FM/DAB/Web/CD/SD vengono fermati prima di avviare Chromium.
Wi-Fi, PPP e gestione dell'ora continuano a funzionare; il browser non
avvia o riconfigura tali servizi. Nessuna ripresa automatica dell'audio.
Il servizio di aggiornamento app r8 richiede che `--browser-api` restituisca
`radio4g-browser-v1`:
un eseguibile UI precedente non puo sostituire da solo la UI r8 lasciando
attivo un runtime browser incompatibile.

Limiti per sessione: cgroup 768 MiB, niente swap, 256 task; `/run` tmpfs
256 MiB e `/dev/shm` tmpfs 64 MiB. Profilo/cache/font cache sono volatili
sotto `/run/browser`, temporanei sotto `/run/tmp`; cache disco 16 MiB,
cache media 8 MiB. Download, selezione file, nuove finestre e permessi
camera/microfono/geolocalizzazione sono negati. Il runtime squashfs viene
verificato SHA-256 e montato RO con loop/nosuid/nodev; BusyBox r7 non dispone
di `mount -o loop`, percio un helper ARM statico collega l'immagine a un
dispositivo loop con `LO_FLAGS_AUTOCLEAR`. Non si salva cronologia
o profilo su eMMC. Chiusura/EOF distruggono il profilo; morte del supervisor
distrugge il namespace PID e i discendenti. Riapertura riparte da una
sessione vuota. Il runtime squashfs occupa circa 186 MiB. Il budget geometrico
p10 del bundle passa conservando v15 e il trasferimento precedente, ma lo
spazio libero effettivo della nuova radio non e stato misurato. Nessun
ridimensionamento o uso aggiuntivo di p4/p6 e implicito.

Il kernel baseline manca dei requisiti sandbox: preparato output separato con
namespace, seccomp e cgroup, oltre a loop e squashfs/xz per il runtime RO.
La ricompilazione di controllo del kernel originale riproduce esattamente
lo SHA r7 `eb11745e6b52d87773d2589e029b608a4ad1c133dd9f6ba0a34200facb8773bb`.
Il kernel candidato e stato ricompilato in due output indipendenti:
zImage `fd190c302155314b4bc0bd10fca71d27578adbbce4653c1abd8032b92999104a`,
config `1ca0999f7534d0f4bc05292974e9f9191a9a017e37226cd70372800e643517c0`.
Il confronto configurazione ammette 35 differenze esplicite e conserva
time32, driver, DTB e baseline UART5 PIO/TinyALSA.
Non e una verifica delle periferiche con il nuovo kernel.

Verifiche gia eseguite offline: 55/55 CTest, inclusi staging simulato con
runtime, identita errata, corruzione, spazio insufficiente e copia fallita;
Chrome for Testing PC della stessa
versione con pipe privata, pagina HTTP locale, input UTF-8, campo password,
tastiera touch, ridimensionamento, Back/riapertura e crash del worker;
rete disabilitata simulata, pagina irraggiungibile e recupero; HTTPS pubblico
accettato e certificato locale autofirmato rifiutato. Nel test del launcher
su Linux PC, due SIGKILL/riaperture lasciano il cgroup vuoto; renderer
con UID 490, user namespace distinto, seccomp mode 2 e `no_new_privs`.
Lo stesso test passa anche simulando l'assenza di `/etc/resolv.conf`. Un test
separato sul PC monta e smonta l'immagine squashfs RO tramite il nuovo helper,
verificando il distacco automatico del loop; il mount sul kernel radio rimane
da provare.
Python ARM 3.13.5 in qemu-user esegue importazioni, ctypes e thread e carica
121 CA pubbliche Mozilla del 25 settembre 2026 con OpenSSL 3.5.7. Questi test non qualificano il kernel
target, l'avvio del browser ARM o le prestazioni della radio.

Chromium usa il proprio Chrome Root Store, fissato dalla release sorgente;
il bundle PEM Mozilla del 25 settembre 2026 viene acquisito da
[curl CA Extract](https://curl.se/docs/caextract.html), bloccato per SHA-256
e corredato di licenza MPL 2.0. Viene attivato senza maintainer script,
al posto della raccolta piu vecchia inclusa nel pacchetto Debian.
Sostituire il PEM dell'audio Web non
aggiorna automaticamente le radici del browser. Data/ora errate devono
produrre errore TLS, mai bypass: regolare/sincronizzare l'ora nell'app.
La policy RO include `SSLErrorOverrideAllowed=false`, gestore password
disabilitato, `DownloadRestrictions=3` e
`AllowFileSelectionDialogs=false`
([policy download](https://chromeenterprise.google/policies/download-restrictions/)).
`headless_shell` potrebbe non caricare le policy Chrome desktop: non si
assume che le applichi. Il bridge non offre bypass dei certificati e
rifiuta download, permessi e selezione file; il profilo e soltanto RAM.
Il test PC della variante headless ha rifiutato il certificato autofirmato
e accettato una CA pubblica con impostazioni TLS normali.
L'aggiornamento di Chromium, radici e dipendenze richiede una nuova release
offline verificata; aggiornamenti automatici del browser sono disabilitati.
[Politica upstream delle radici](https://chromium.googlesource.com/chromium/src/+/main/net/data/ssl/chrome_root_store/faq.md).
L'eseguibile ARM, la chiusura delle dipendenze ELF, il budget geometrico p10
e il confezionamento riproducibile sono verificati offline. Due build di
kernel e app, due squashfs e due payload coincidono byte per byte;
`verify-r8.py` e `verify-v1.py` passano. Il bundle contiene 17 file
verificati per hash e conserva la pipeline Wi-Fi r7, Camera, Microfono,
DTB e init. Restano aperti spazio libero reale p10, RAM e prestazioni,
sandbox e periferiche sul nuovo kernel, TLS/ora e rollback live.
Il primo test discriminante futuro e il boot
del nuovo kernel/initramfs interamente in RAM, senza `radio4g.uuid` e senza
mount eMMC: dalla console verificare namespace, seccomp, cgroup, loop,
squashfs e regressioni minime dei dispositivi. Questo test **non** avvia
Chromium: il runtime e un'immagine separata e richiede un trasferimento
in RAM o un successivo staging verificato. Solo con quel runtime disponibile
si potra provare pagina iniziale, sandbox, Back/riapertura, RAM, cleanup,
poi URL/ricerca e TLS su una connessione gia disponibile. Nessuna prova
eseguita ora.

La candidata precedente e **r7 `p4-f18f3d3cd80c5b95`**, directory locale
`firmware/ui-prototype/v1-wifi-r7/`. Estende r6 con WPA/WPA2/WPA3
Personal, Open/OWE, Enterprise e WEP legacy, profili v2 e importatore
certificati. [Contenuto, verifiche e limiti Wi-Fi](wifi-network-validated.md#candidata-r7-costruita-offline).
52/52 CTest, build host/ARM, configurazioni supplicant e importatore ARM,
identita/API, hash, confronto completo con r6 e pacchetto riprodotto
byte-identico. Nessun nuovo handshake AP/RADIUS o risultato hardware.
Camera/Microfono, kernel/DTB/firmware e librerie sono identici a r6.
Usare `boot-temporary.txt`, `boot-rollback.txt`, `recovery-ram.txt` e
`stage-p10.sh` di r7; rollback verso la v15 installata. R6 resta conservata.
Prima discriminante Wi-Fi: WPA2 poi SAE-only con PMF in RAM senza mount
eMMC; i gate p4/POR/cleanup restano necessari per il sistema persistente.

Baseline precedente **r6 `p4-466a92d53729acdc`**, directory locale
`firmware/ui-prototype/v1-names-time-r6-ready/`, sviluppo della r5 descritta
sotto. Non installata e non collaudata live; r5 conservata integra.
Nell'initramfs rispetto a r5 cambiano solo `radio4g-ui` e il percorso bundle
in `radio4g-boot`; kernel, DTB, configurazione e gli altri entry sono identici.
Identita p4 e fix LTE/Microfono/cleanup della r5 restano inclusi.

- Bluetooth: alias leggibile, altrimenti `Name`, senza dipendere dall'ordine
  delle proprieta D-Bus. Alias uguale al MAC (anche con trattini) non oscura
  il nome remoto. In assenza di entrambi: `Dispositivo senza nome`, con MAC
  separato per distinguere le righe. I nomi tardivi seguono il polling gia
  presente durante la discovery; nessun pairing/collegamento automatico
  introdotto per ottenere un nome. Riferimento: [Device1 BlueZ](https://bluez.readthedocs.io/en/latest/device-api/).
- Wi-Fi: ripristino delle reti salvate UTF-8 attraverso lo stesso decoder
  della scansione, eliminando il precedente rifiuto dei byte non ASCII.
  SSID assente/non decodificabile: `Rete nascosta`/`Nome rete non leggibile`
  con BSSID distinto, selezione disabilitata; SSID reali e chiavi esadecimali
  non vengono rinominati. Il parser precedente gia usava SSID, non BSSID:
  la causa precisa delle reti segnalate con nome simile a MAC resta incerta.
- Ora: al primo uplink Wi-Fi con IP o LTE online avvia il worker NTP esistente,
  anche da Home. Il link consente il tentativo, non attesta Internet:
  solo risposte NTP valide e concordi consentono aggiornamento RTC/Linux e
  successiva attestazione HTTPS. Nessun requisito HTTPS per interrogare NTP.
  Retry monotoni a 1, 2, 4, 8, poi 15 minuti; dopo successo rinnovo a 12 ore.
  Nessun nuovo tentativo senza uplink o in standby, nessun worker duplicato;
  ritorno rete rispetta il backoff. Comando manuale conservato, regolazione
  manuale serializzata rispetto al worker. Un tentativo gia attivo puo
  terminare dopo perdita rete/ingresso standby. SNTP resta non autenticato.

Verifiche r6: build host/ARM, 51/51 CTest e 8/8 test mirati rieseguiti,
test parser/Wi-Fi, D-Bus privato con nome
ritardato e alias-MAC/personalizzato, scheduler offline/retry/rinnovo,
identita dei tre binari ARM eseguita in QEMU, quattro test staging e
manifesti r5/r6 verificati. Log locali `firmware/ui-prototype/v1-r6-*.log`,
confronto entry in `v1-r6-comparison.json`. Nessuna prova hardware nuova.

Prossimo test discriminante aggiuntivo: boot temporaneo r6, Wi-Fi salvato
con IP e Home aperta; osservare `UI_TIME_AUTO` e `UI_TIME_NETWORK`, RTC/Linux
concordi e Web HTTPS senza aprire Data e ora. Provare poi rete locale senza
Internet/NTP e ripristino, retry senza raffiche; LTE resta un gate separato.
Scansionare Bluetooth con almeno un secondo dispositivo dal nome noto,
aspettare fine discovery e confrontare `Name`/`Alias` con UI; Beats e bond
restano una regressione. Confrontare SSID grezzo/UI per una rete segnalata,
una accentata e una nascosta, poi reconnect dopo POR. Nomi non trasmessi
non sono ricostruibili dal MAC. Restano obbligatori i gate p4 e cleanup sotto.
Per questa candidata usare `boot-temporary.txt`/`boot-rollback.txt` del
bundle r6; il rollback resta verso la v15 installata, non verso r5.

Baseline precedente r5, preparata offline `p4-eba1163e404863c6`, in
`firmware/ui-prototype/v1-fixes-r5/`; non installata e non collaudata live.
Sostituisce come candidata `v1-cellular-r4` (`p4-c42ae8ff13c07609`), conservata
integra. Corregge i difetti riprodotti in `v1-review-verification/`:

- Microfono: gli ID di WAV, sidecar e transazioni incomplete sono riservati;
  il servizio supera un `.wav.tmp` residuo anche dopo restart, senza cancellarlo.
- `Spegni modem` conserva la selezione Wi-Fi quando gia attiva. La UI
  disabilita le azioni non applicabili prima di fermare l'ascolto e mostra
  eventuali rifiuti del backend.
- PPP: un helper pubblica atomicamente PID/tempo d'avvio prima di autorizzare
  l'exec del figlio. La morte del lanciatore chiude la pipe e impedisce
  l'avvio senza ownership; il cleanup conserva il rifiuto dei PID estranei.

Log aggiunti: fase, PID, tempi monotoni, errno, risultato e timeout LTE;
controllo p4 fallito (CID/geometria/UUID/clean/mount) e fase di salvataggio
Camera/Microfono. `radio4g-debug` esporta su console una selezione limitata,
senza PIN/APN/password o risposte AT/PPP grezze. Eventi LTE in
`/run/cellular/events.log`, rotazione a 64 KiB con una generazione precedente;
app e Camera conservano 64 KiB della sessione precedente al restart.
Il log corrente completo app/Camera non ha nuova rotazione live.
Tutto resta volatile in `/run`: acquisire prima del POR, nessuna scrittura
eMMC automatica per i log. Il cleanup fallito resta un fault, non viene ignorato.

Kernel/DTB v15 invariati. UI, Camera e Microfono sono ricompilati da un solo
profilo CID/UUID p4, senza patch binarie. Il gestore verifica API e identita
dei tre programmi rispetto al marker immutabile dell'initramfs prima di
avvio/update/rollback della sola app; le vecchie app incompatibili sono rifiutate.

Integrazioni aggiunte: pagina Dati mobili e servizio SIM/APN/PPP asincrono,
selezione esclusiva Wi-Fi/LTE, controllo perdita rete e cleanup in standby/
arresto; modem spento al boot. APN volatile, PIN mascherato senza retry,
roaming bloccato. [Contratto e limiti LTE](cellular-status.md#integrazione-app-v1-preparata-offline).
Volume Bluetooth dalla manopola destra: PCM scalato dalla radio e guadagno
BlueALSA esplicito ad ogni apertura; overlay Bluetooth. Non forza i controlli
locali delle cuffie. [Dettagli](bluetooth-status.md#volume-comandato-dalla-radio-candidata-offline).
Batteria/energia e finitura UI restano aperte.

Correzioni incluse: stato Bluetooth osservato e refresh di Impostazioni/
Diagnostica; reconnect verificato con `Connected: yes`; MIC Bias disattivato
con readback nel routing/cleanup FM/DAB; chiusura dei player prima del Wi-Fi,
timeout di cleanup Wi-Fi estesi e ownership conservata per ritentare dopo
un errore. Un fault resta segnalato e `tainted` non viene aggirato. La causa
del warning/recovery SDIO precedente non e dimostrata risolta.

Verifiche offline: 51/51 CTest; 11 test del gestore persistente (incluso
rifiuto di identita incompatibile) e 4 test staging (copia interrotta, hash/
CID errati, conservazione boot precedente). Identita/API ARM eseguite in
QEMU, 18 script analizzati dal BusyBox target, manifesti e due payload
identici byte per byte. Runtime PPP 2.5.2 avviato in QEMU, provider OpenSSL
legacy incluso; test SIM/PIN/APN/roaming/ownership/cleanup e catena manopola->PCM
Bluetooth, pagina Dati mobili e PIN mascherato nel simulatore. Aggiunti test
di recupero Microfono, stato Wi-Fi, connect/status/off simulato, interruzioni
reali del lanciatore PPP con processo fittizio, export limitato e assenza di
segreti nei nuovi log. Dopo l'ultima rifinitura rieseguiti i test cellulari.
Log e verifiche in `firmware/ui-prototype/v1-fixes-r5-validation/`.
Questi risultati non chiudono i gate hardware.

`stage-p10.sh` verifica CID/geometria/UUID/hash vecchi e nuovi/spazio,
ferma l'app, copia in staging, verifica, sync, rename e ritorno RO; conserva
il trio attuale e non scrive p4/p6 o l'ambiente U-Boot. Selezione temporanea
`/bundles/p4-eba1163e404863c6/boot`; il percorso precedente resta
`/bundles/p4-e49c0872ee18733a/boot`. `boot-temporary.txt`,
`boot-rollback.txt` e `recovery-ram.txt` nel bundle contengono i comandi:
nessun `saveenv`. Il recupero RAM omette `radio4g.uuid` e quindi non monta
storage. Il rollback ripristina Home v15 ma anche il suo blocco di salvataggio
p4; i nuovi dati restano conservati.

Primo test discriminante: rilettura identita e hash live, boot temporaneo,
`--storage-check`, scatto e WAV dalla UI, hash e riapertura dopo POR.
Poi microSD RO/WAV/MP3/rimozione, FM/DAB->Microfono e MIC Bias, DAB dopo POR,
CD speaker->BT durante Play, stato cuffie, preferenze/reti/bond/RTC dopo POR,
update/rollback, cambi sorgente/standby/perdita rete/arresto integrato.
`radio4g-v1-check` raccoglie osservazioni in sola lettura senza avviare audio.
FM/DAB->BT resta non qualificato: non e stato introdotto un percorso PCM
presunto. U30/finitura grafica esclusa da questa candidata.

### Radio precedente: baseline U26/U28a e collaudo v15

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

### Inventario p4 live e candidata offline

Il preflight e stato svolto su COM8/Prolific USB-UART, con una sola cattura
`firmware/evidence/serial/p4-storage-inventory-live/`. COM3 era una porta
Bluetooth locale e non si apriva; nessun comando e stato inviato su COM3.
Boot RAM 6.18, CID/UUID/settori invariati, superblock ext4 p4 e p10 `clean`
e `tainted=0`. Entrambe le partizioni sono state montate separatamente
`ro,noload,nosuid,nodev,noexec`, senza replay del journal, poi smontate;
nessuna eMMC montata alla fine. Nessuna scrittura, fsck o formattazione.

p4 contiene un vecchio filesystem Linux (`bin`, `boot`, `etc`, `usr`, `var`
e altre directory), da conservare. File visibili circa 136 MiB; `df`
riporta 4.789.800 KiB disponibili ai processi non riservati. Il superblock
riporta 4.959,2 MiB liberi includendo 265,7 MiB riservati. Nessuna directory
Radio4G era presente al primo livello. p10 contiene 26 directory Camera,
104 file e 33.061.392 byte; ogni file ha SHA-256 nel manifesto
`camera-p10.sha256` (SHA-256 del manifesto
`ede183a5bae9b700503c63fcabb7e2562099e95da69506e543727988c06fd09a`).
I nove file U27 di preferenze, Wi-Fi e due slot bond restano su p10; non
risulta un archivio Microfono persistente. `df` p10: 75.512 KiB disponibili.
Il trio `/boot/u27-2f85d138ea52` e l'app corrente corrispondono agli hash
in `boot-app-p10.sha256`; link app corrente
`releases/2a00a4b497af04ae8384269af538f8175251077832dfe6386a54f20ccae7f6a7`.
Questa lettura non prova assenza di errori futuri sotto scrittura.

La candidata usa `/data` per p4 e `/data/radio4g/v1/` privata, con `camera/`
e `microphone/`; `/persist` p10 mantiene boot, app, rollback, preferenze,
Wi-Fi e bond U27. Il mount p4 e `ro,noload`; la transazione verifica di nuovo
CID, UUID del superblock e geometria, acquisisce lock, rimonta RW, fsync/sync
e ritorna RO. Nessun fallback di scrittura su p10 o RAM. Kernel r4, DTB
Camera, initramfs e binari UI/Camera/Microfono richiedono un bundle coerente.

Bundle candidato offline: `firmware/ui-prototype/p4-candidate-offline-v14/`,
ID `p4-fd3aaafab6c748fc`, con `SHA256SUMS`, inventario, copia
conservativa, staging p10 e scambio atomico del boot trio. Il packager e
`tools/prototype-ui/package-p4.py`. Lo scambio usa `renameat2(RENAME_EXCHANGE)`
tra `/persist/boot/u27-2f85d138ea52` e il boot nuovo in
`/persist/bundles/ID/boot`, lasciando la versione precedente nel bundle.
L'ambiente U-Boot non cambia. Prima di attivare occorre confermare live che
`radio4g_path` punti a `/boot/u27-2f85d138ea52`. Lo scambio del trio
consente il collaudo POR senza modificare U-Boot.

Budget massimo iniziale 4 GiB **subordinato all'inventario**: almeno 512 MiB
liberi non riservati restano margine, oltre a blocchi ext4 riservati e
contenuti preesistenti. La candidata limita Camera a 256 MiB/128 foto e
Microfono a 256 MiB/64 WAV. Il resto non e assegnato automaticamente.

Offline: build ARM statica dei tre programmi, test galleria/servizio Camera,
Microfono e stato U27, verifica SHA-256 del bundle, sintassi degli script,
API Camera/Microfono via ARM-QEMU e prova di `renameat2` su due directory.
Un ext4 temporaneo su WSL ha accettato `ro,noload` -> remount RW -> sync ->
remount RO. La prima esecuzione del test servizio Camera ha rivelato che
il fixture serializzava ancora 32 record; corretto a 128, il test passa.
Identita errata, volume assente/RO, ENOSPC, I/O, interruzione durante
transazione e arresto con storage attivo restano da discriminare sulla
radio senza togliere alimentazione durante scritture.

Sequenza eseguita dopo autorizzazione esplicita: conferma di
`radio4g_path` in U-Boot senza modificarlo, boot RAM e una cattura COM8,
mount p10 e p4 RO, controllo identita/clean/manifesto, migrazione con
confronto di 104 hash e metadati, staging e attivazione. Un errore interrompeva la sequenza:
nessuna rimozione degli originali o delle directory preesistenti. Il boot
precedente resta nello slot scambiato e il rollback usa
`rollback-p10.sh` dopo l'eventuale esportazione verificata dei nuovi scatti.

L'utente ha autorizzato le scritture p4/p10 dopo il preflight live e scelto
di conservare i 26 scatti su p10, copiandoli localmente su p4 per la
candidata. La lunga esportazione seriale non e richiesta. Gli hash letti su
p10 coincidono con copie locali: kernel e initramfs in
`firmware/ui-prototype/evidence-u27/bundle-r10/system/`, DTB in
`firmware/ram-test-6.18/artifacts-dab-r9/system/`, app in
`firmware/ui-prototype/evidence-dab-r9-persistent/`. Prima del rollback
`export-p4-camera.sh` crea in RAM archivio e manifesti SHA-256 dell'intera
galleria; `capture-backup` li trasferisce e verifica sul PC. Solo dopo
l'esportazione verificata si abilita `rollback-p10.sh`: la vecchia app legge
p10, mentre la galleria p4 rimane intatta.

Una successiva esportazione seriale Camera e stata interrotta su richiesta
dell'utente perche le foto non sono prioritarie: le catture incomplete
`p4-storage-backup-live/` e `p4-storage-backup-live-2/` **non sono backup**.
Nell'ultima osservazione di quella sessione p10 era montata `ro,noload`
in `/run/radio4g-p10-inspect`; COM8 e stata chiusa senza conferma live dello
smontaggio. Il nuovo POR ha confermato che il mount e il processo di
esportazione erano assenti, poi `tainted=0`.
Gli originali su p10 non sono stati rimossi.
La rinuncia alla copia esterna non era stata assunta come autorizzazione a
scrivere p4. Nel nuovo POR, una sola cattura COM8 e stata aperta in
`firmware/evidence/serial/2026-10-12-p4-live-v14/`. U-Boot ha confermato
`radio4g_path=/boot/u27-2f85d138ea52` senza `saveenv`. La baseline RAM6b
ha superato i tre CRC ma non espone eMMC; il suo `reboot -f` e terminato
con `System halted`. Dopo POR, il trio p10 e stato caricato in RAM con
`rdinit=/bin/sh` temporaneo. Nessuna eMMC montata all'avvio, nessuna
esportazione residua, `tainted=0`. CID, geometria, UUID, ext4 `clean` e
mount p4/p10 `ro,noload` coincidono con l'inventario precedente; p4 ha
4.789.800 KiB disponibili, p10 75.512 KiB. I quattro hash live di boot/app
coincidono con le copie locali e il digest dell'elenco ordinato dei 104
hash Camera e `4c5f372d35b014b0b8afce1ef2d5f315baa7baec26a3ffd403cbdc92b5b2e84a`.
Nessuna scrittura eMMC effettuata nel preflight. Dopo l'autorizzazione,
`migrate-p4.sh` ha verificato 104 hash ma si e fermato sul confronto della
dimensione allocata delle directory: 1024 byte su p10, 4096 su p4. Il
controllo e stato corretto per ignorare solo quel campo; permessi,
proprietari, link, orari, percorsi e hash sono risultati uguali. La copia
temporanea e stata promossa a `/data/radio4g/v1/camera` con sync e ritorno
RO: 26 directory/104 file su entrambe le partizioni, originali p10 intatti.
P4 restano 4.757.236 KiB disponibili. Script corretto nei sorgenti e nel
bundle offline; hash del solo helper aggiornato nel manifesto.

I quattro artefatti candidati sono stati trasferiti via XMODEM e verificati
SHA-256 in RAM. `stage-p10.sh` ha creato
`/persist/bundles/p4-fd3aaafab6c748fc/` (27.888.678 byte di payload) e
verificato gli hash dopo sync: p10 restano 48.264 KiB disponibili. Lo
scambio atomico ha posto il nuovo trio nel percorso U-Boot invariato e il
vecchio trio nello slot del bundle; app vecchia e dati U27 restano su p10.
Un primo tentativo di `activate-p10.sh` non ha scritto nulla perche
`boot-exchange` era in `/tmp` invece che nella directory sorgente prevista;
ricollocato in RAM e verificato, il secondo tentativo ha concluso con
`RADIO4G_P4_BOOT_ACTIVATE_SYNCED`. Dopo l'attivazione p4/p10 sono state
smontate, ext4 `clean`, `tainted=0`, GPIO sicuri.

Il POR fisico successivo ha avviato `p4-fd3aaafab6c748fc` dal percorso
U-Boot invariato; p10 era `/persist` RO e p4 `/data` RO con `norecovery`.
La galleria ha letto 26 miniature e l'utente ha aperto una foto a schermo
intero anche dopo l'errore Camera. L'anteprima ha prodotto 202 frame;
lo scatto ha acquisito 10 frame UYVY (6.144.000 byte) ma il controllo finale
ha richiesto una riga `CSI_SENS_CONF:` assente dal log kernel. Lo script e
uscito con errore, ha eseguito cleanup sicuro e bloccato altri bind fino
al POR: nessuna 27a foto e stata salvata. `CSI_HREF_FIXED` risultava
`expected=00008a02 actual=00008a02`, `tainted=0`. L'assenza del log
non prova il valore finale del registro dopo `set_dest`.

La UI ha registrato un WAV stereo di 10 s in
`/data/radio4g/v1/microphone/` (1.920.044 byte); SHA-256 del WAV e
`1c7e238e65737a6431443d0a9ac52e5d4655c5f216e5d362e322a7879db719a3`,
coincidente con il sidecar. L'utente ha confermato registrazione e playback
udibili. La persistenza dopo un altro POR, il limite di quota e gli errori
di volume/identita restano da provare. L'utente ha riferito regressione
positiva di FM, DAB, Web, Wi-Fi, Bluetooth e input sullo stesso boot,
senza misure dedicate; a quella data i due bug Bluetooth erano aperti
(intermittenze poi chiuse sulla conferma utente del 15 ottobre).
Arresto finale: `radio4g-app shutdown` RC0, p4 e p10 smontate con stato
ext4 `clean`, GPIO audio/DAB sicuri, `tainted=0`, poi `halt -f` e
`System halted`. Cattura unica e `MANIFEST.sha256` sotto
`firmware/evidence/serial/2026-10-12-p4-live-v14/`.

Prima del collaudo live, la revisione `p4-e49c0872ee18733a` era preparata offline in
`firmware/ui-prototype/p4-candidate-offline-v15/`: mantiene kernel/DTB,
aggiorna initramfs e app, corregge il testo UI a 128 foto/256 MiB e rende
esplicita la mancanza dell'audit CSI, conservando il check HREF e i 10
frame. Rispetto a v14 cambiano nell'initramfs solo `radio4g-boot`,
`radio4g-camera-hardware` e `radio4g-ui`; kernel, DTB e configurazione
sono identici. Gli script di scambio/rollback v15 si aspettano come boot
precedente proprio v14, che legge p4; il rollback v14 verso U27 continua
a richiedere l'esportazione verificata dei nuovi scatti. Manifesto SHA-256
verificato in quella fase; i risultati live sono riportati sotto.
Revisione offline del 13 ottobre: `stage-p10.sh` verifica anche gli hash
del boot v14 attivo e la root dell'app v14, richiede spazio per il payload
piu 16 MiB, copia il catalogo DAB dalla app v14 e confronta la copia.
Staging in directory temporanea su p10, hash prima della promozione con
rename; un'interruzione lascia il temporaneo per ispezione, senza
selezionarlo al boot. `activate-p10.sh` e `rollback-p10.sh` conservano
il controllo degli hash sui due slot; i trap sui segnali escono con errore.
Manifesto del bundle aggiornato e verificato. L'ID e gli artefatti
kernel/initramfs/DTB/app non sono cambiati; preflight e autorizzazione
alle scritture v15 sono stati ottenuti nel collaudo riportato sotto.

Il 13 ottobre v15 e stata autorizzata e collaudata live: 14 hash host del
bundle corretti; CID, geometria, UUID, ext4 clean, `radio4g_path`, boot e
app v14 confermati prima della scrittura. P10 aveva 48.264 KiB disponibili
contro 43.628 KiB richiesti dallo script. Il bundle completo in RAM ha
superato gli SHA-256; `stage-p10.sh` RC0 ha verificato gli artefatti nel
temporaneo e nella directory promossa, copiando il catalogo DAB v14.
`activate-p10.sh` RC0 ha scambiato il trio: initramfs v15
`1e281565cf79ce7e890a64536d5a353b9a7b8d3955297154fa257740535f88ca`
nel percorso U-Boot invariato, initramfs v14
`edfe68c3e5b0d0ad2252f3ddf71541a87ac64732c45ea1ac4213cdde8e82e8ff`
nello slot v15; kernel e DTB identici. L'app v14 resta nel proprio bundle.
P10 restavano 21.016 KiB dopo lo staging. Sync, smontaggio, ext4 clean,
GPIO sicuri e `tainted=0` hanno preceduto il POR; il boot successivo ha
selezionato app v15 `4913e52c0d180af2e2522c7038e45b4d36fe2c279d7b48be6f037f74e9c937e0`.

Nello stesso boot v15 la Camera ha salvato tre nuovi record p4 (27 e 28
scena, 29 barre), tutti con quattro file e verifica dell'archivio senza
corrotti; l'utente ha visto la nuova foto. Un solo bind Camera nel boot,
poi finish sicuro. Il WAV v14 e stato riaperto e ascoltato dopo POR; il
nuovo WAV `m000002-s2-g0-f0.wav`, 1.920.044 byte, hash
`885119654f188b06151c6b13cc784ed50ba473d87e2397f8f8ed6cdb06f57084`,
coincide col sidecar ed e stato ascoltato. P4 restavano 4.749.708 KiB.
Una successiva scansione dopo POR ha trovato 29 foto valide, ma apertura
visiva dei nuovi record e riapertura del nuovo WAV dopo POR restano aperte.
Anche quote limite, fault di volume/identita e rollback v15->v14 non sono
stati esercitati. Durante il boot di prova il Wi-Fi SDIO ha fallito la
recovery con warning kernel e `tainted=512`; l'arresto automatico ha
rifiutato il cleanup Wi-Fi. UI e stata fermata, p4/p10 smontate clean,
GPIO sicuri, poi halt. Non attribuire quel guasto alle segnalazioni Bluetooth allora
aperte. Evidenza nella cattura unica
`firmware/evidence/serial/2026-10-13-p4-v15-live/` con manifesto SHA-256.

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
In 46 misure U12 nessun RDS same-tune valido. PS e PI devono essere coerenti e ripetuti sulla stessa sintonia; il
RadioText e opzionale. Nome positivo UI ancora da provare.
La baseline RDS a 87,6 MHz resta valida; PI `0x5241` a 98,7 con PS NAK `fa`
non prova il nome della stazione. Ricerca T4B non riesercitata dopo U11.
Evidenze: `u10-codec-live/`, `u10-codec-resume/`, `u11-slider-scan/`,
`u11-slider-scan2/`, `u11-quality/`, `u12-live/` sotto `firmware/evidence/serial/`.

La candidata offline aggiunge retry RDS ogni 5 s dopo un ciclo, con PS
indipendente da RadioText assente, NAK o variabile. Frequenza e PI delimitano
la lettura; PS variabile/PI diverso annullano il nome. Stop e cambio sorgente
azzerano i dati; il refresh UI rileva anche variazioni sulla stessa frequenza.
Le card FM mostrano il nome solo per la sintonia osservata e mantengono la
frequenza come riferimento/fallback. Non si assegnano nomi alle altre card
senza ricezione e non si risintonizza in background.

Telemetria ogni 5 s: `STREAM_GetSignalStrength` (`0x15`, tre byte) e, solo
in DAB, `STREAM_GetSignalQuality` (`0x48`, un byte), con verifica modo e
frequenza/indice prima e dopo. La card in ascolto mostra `Segnale N raw`
o `Qualita N raw`; le altre `n/d`. Zero e un valore valido, NAK/errore
rimuove la misura senza fermare l'audio. Non si attribuiscono percentuali,
soglie buono/scarso o dB senza qualificazione T4B. **SNR FM non disponibile**:
nessun comando SNR identificato nelle fonti locali del protocollo; strength
non e SNR. La UI dichiara `SNR n/d`. Questi formati restano da verificare live.

**Jack automatico bloccato dal cablaggio documentato:** nella netlist RN_BOARD
V4, `JACK_SENSE` collega R647-1/U32-45, mentre `JACK_SENSE_OLD` collega
J26-9/TP154-1. Non e dimostrato un ingresso leggibile che cambi inserendo il
jack. Nessun polling o routing automatico attivato su un segnale non collegato.
Prossimo test discriminante: confrontare lo stato jack del codec a jack
estratto/inserito, con speaker in stato sicuro, e verificare la revisione
fisica della nuova unita. Un valore fisso non autorizza la commutazione;
a hardware invariato l'automatismo potrebbe non essere realizzabile.

## Media, rete e Bluetooth

**Bluetooth:** intermittenze audio chiuse il 15 ottobre 2026 sulla conferma
utente di ultimo ascolto fluido, senza nuova misura in questa sessione.
Resta aperto il testo di stato nelle Impostazioni non aggiornato con cuffie
connesse. [Stato e prossimo test](bluetooth-status.md#bug-attuali-segnalati).
Le coppie FM/DAB->BT della segnalazione precedente richiedono ancora
identificazione della build/routing effettivi e qualifica dedicata.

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
nessun nuovo scatto per quota. P4 v14 ha mostrato galleria/anteprima, ma
lo scatto e fallito al controllo CSI finale. V15 ha salvato tre nuovi record
p4 e la scansione dopo POR li ha trovati validi. [Camera](camera-status.md)
contiene vincoli, bundle, hardware e prove. [Microfoni](audio-fm-validated.md#microfono):
voce verificata RAM r4, WAV v14 riaperto dopo POR e nuovo WAV v15
salvato/riprodotto; riapertura del nuovo WAV dopo POR e bias dopo FM/DAB
restano aperti.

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
La dimostrazione finale v1 richiede anche i gate funzionali U29; il bug di stato
Bluetooth mantiene una verifica dedicata e non si chiude con il polishing.

## Architettura e build

Su Windows, le Task VS Code `Radio4G: simulatore (compila e avvia)` e
`Radio4G: simulatore (compila e testa)` usano Ubuntu-24.04/WSL e una build
host dedicata per workspace. L'avvio GUI segue il superamento di CTest;
comandi e prerequisiti nel [README app](../../../tools/prototype-ui/README.md).
Questo accesso al simulatore non estende la copertura hardware o i gate live.
L'editing C/C++ usa VS Code in WSL con profili host/ARM e database CMake
generati dalla Task `Radio4G: prepara IntelliSense (WSL)`. Include e macro
restano distinti per target; la verifica sintattica offline non promuove hardware.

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
