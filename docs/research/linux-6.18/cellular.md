# Cellulare LTE

Traffico LTE e Web Radio osservati con SIM. Ripetere perdita e ripresa rete, coesistenza Wi-Fi e rilascio del modem.

## Chiusura della sessione LTE del 23 novembre 2026

Collaudo accettato nel perimetro concordato: connessione Fastweb con SIM/PIN e APN,
DNS e HTTP su ppp0, ascolto Web Radio confermato, indicatore nelle Impostazioni,
pagina stabile, ritorno al Wi-Fi e arresto con LTE attivo. Standby, perdita e
recupero della copertura e durata oltre la finestra misurata restano prove future.
La dicitura finale "Dati mobili connessi tramite LTE" descrive il collegamento
attivo. Verificata nel test host e nel binario ARM; ultima modifica testuale
ancora da osservare sul display.

Bundle locale pinnato fuori Git:
`firmware/ui-prototype/lte-20261123-final/radio4g-lte-final.tar`
(SHA-256 `e91a18b5d0861500202917bad6c6c2228e3a04b6c417ac7e25d020e4d55e3efb`).
Archivio di consegna composto dal payload base L01-L04 e da lte-overlay.tgz.
Per riprodurre la versione LTE servono entrambi: dopo il boot base, caricare in
RAM la UI e i tre helper dell'overlay come nella prova di arresto. Il payload
base da solo avvia la sua UI precedente. SHA256SUMS identifica i due archivi;
cold-SHA256SUMS identifica i quattro componenti.

## Installazione persistente sulla radio

Slot eMMC attivo in quella sessione: `p4-bb4720d565220646`. Dopo il boot di prova, U-Boot ha
salvato su MMC(1) il percorso `/bundles/p4-bb4720d565220646/boot`.
Dopo reset WDOG, l'autoboot ha caricato il nuovo slot. Su COM8 gli SHA-256
dell'app in esecuzione e dei tre helper corrispondono a cold-SHA256SUMS;
modem spento e kernel tainted=0. Il test di traffico LTE documentato sotto
risale alla qualifica in RAM. Percorso U-Boot precedente conservato per
rollback manuale: `/bundles/p4-e49c0872ee18733a/boot`.
Il boot salvato corrente è invece
`/bundles/p4-aa3e6c84d2ac3793/boot`, verificato dopo POR il 6 dicembre;
[stato dell'unità](application.md#stato-corrente-della-radio-di-sviluppo-6-dicembre-2026).


## Verifica dell'arresto con LTE attivo

Sul pannello sono confermati la stabilita della pagina Dati mobili e lo stato
Connesso nella lista Impostazioni. Nel precedente arresto con LTE attivo,
la fase rete ha segnalato cleanup non confermato mentre lo spegnimento fisico
era ancora in corso. La candidata di prova usa anche per l'attesa del worker
cellulare il budget di 150 s della fase rete. Il test host copre un refresh
in corso e uno spegnimento simulato di 5,5 s. Sul dispositivo dopo POR, con DNS e HTTP riusciti via ppp0, il comando
di arresto del servizio e partito durante il controllo periodico LTE. Il modem
ha completato off in 8,61 s (usb-release=0). L'app ha confermato il cleanup
cellulare e rete (fase rete 8690 ms, totale 9257 ms). Prima di halt erano
assenti pppd, ppp0 e route, con modem spento, kernel tainted=0 e p4/p10
smontate. Cattura COM8 in firmware/evidence/serial/lte-live-20261123-05/,
prova LTE_SHUTDOWN_BEGIN, candidata RAM shutdown-lte.tgz.

## Primo tentativo UI con SIM FASTWEB del 23 novembre 2026

Boot temporaneo L01-L04 e helper GPIO corretto in RAM. Dal display, Attiva
modem ha chiuso Wi-Fi prima dell'accensione. Il probe ha richiesto il PIN
dopo 27 s. Un invio dal display e riuscito; dopo altri 27 s il probe ha
confermato la registrazione e l'operatore FASTWEB. Connetti dati ha validato
la sintassi APN e avviato pppd. Il servizio ha osservato il processo ma
nessuna route predefinita su ppp0; poi ha perso il processo e ha completato
lo spegnimento ordinario (usb-release=0, MODEM_POWERED=0, tainted=0).
La prima cattura non distingue dial e negoziazione PPP. Prossima prova con
esito chat e log pppd in RAM. DNS e traffico Internet ancora da verificare.
Cattura locale: `firmware/evidence/serial/lte-live-20261123-03/`.

Alla riattivazione dopo il cleanup PPP, la UI ha mostrato SIM bloccata.
Una lettura diretta di `AT+CPIN?` ha restituito `SIM PIN`; il tentativo per
questo avvio era gia stato usato con successo. La correzione nei sorgenti
assegna il codice 15 al limite locale e conserva 12 per il probe SIM PUK.
La UI corretta resta da provare sul pannello.

Al secondo tentativo la registrazione e riuscita. Il log diagnostico PPP
ha mostrato chat conclusa con codice 0, apertura di ppp0 su ttyACM3,
130 byte trasmessi e 42 ricevuti, poi SIGHUP e modem hangup. Nessuna route
osservata dal servizio. Lo spegnimento ordinario ha completato usb-release.
L'utente conferma di aver inserito `apn.fastweb.it` sul display. Il valore
non viene registrato. A differenza del percorso diagnostico RAM, il servizio
integrato non verificava CGATT prima del dial. La candidata legge lo stato,
richiede attach solo con CGATT=0 e ne verifica il completamento. Riconosce
inoltre subito un pppd zombie durante la negoziazione. La causa del SIGHUP
resta da identificare con una traccia delle fasi PPP e il nuovo gate CGATT.

Terzo tentativo: attach confermato e LCP completato in entrambe le direzioni.
In IPCP il peer ha inviato ConfReq senza indirizzo e Linux ha risposto
ConfNak con 0.0.0.0. Il peer ha poi proposto lo stesso IPv4 per entrambi
gli estremi e due DNS. Hangup prima del ConfAck finale. La candidata ARM
aggiunge soltanto `noremoteip` alla chiamata pppd per accettare un peer
senza indirizzo. Dry-run sul pppd 2.5.2 della radio riuscito. Verificare
ConfAck alla richiesta vuota, IPCP aperto, route e traffico effettivo.
Estratto COM8 in `firmware/evidence/serial/lte-live-20261123-04/`.

Il collaudo successivo con `noremoteip` (cattura `lte-live-20261123-05`)
conferma attach, LCP e ConfAck alla richiesta IPCP vuota. Il peer rifiuta
VJ, offre IPv4 e DNS, poi chiude dopo la richiesta con i valori offerti.
Nessun ConfAck finale. Il prossimo confronto aggiunge solo `novj` per
eliminare il giro ConfRej. ELF ARM `lte-live-20261123-05/cellular-ppp-novj`
sotto `firmware/evidence/serial/`; traffico e stabilita ancora da provare.

Con `novj` il peer ha confermato la richiesta IPv4 finale; pppd ha riportato
IPv4 locale e due DNS. Durante la stessa negoziazione IPv6CP ha richiesto
una configurazione IPv6 al kernel privo di supporto e ha inviato TermReq
per errore di configurazione. E seguito modem hangup senza prova di traffico.
La variante successiva aggiunge `noipv6` al profilo PDP IPv4: dry-run sulla
radio e sette casi del launcher superati. ELF `cellular-ppp-ipv4` nella
stessa directory della cattura 05; effetto sul distacco da verificare.

### Prova IPv4 e DNS sulla nuova postazione

Con `noipv6`, la sessione ha mantenuto IPv4 e la route predefinita su ppp0.
Il servizio attendeva il resolver in /etc/ppp; il pppd 2.5.2 della radio
scrive invece `/run/ppp/resolv.conf`. Per osservare la connessione in corso
e stato creato un collegamento temporaneo in RAM. Dopo la prima risoluzione
DNS e lettura HTTP con verifica del contenuto, il servizio corretto e stato
montato in RAM e il collegamento temporaneo rimosso. I controlli periodici
hanno continuato a leggere il percorso nativo con lo stesso pppd.

Su COM8, sei campioni fra gli uptime 300,64 e 603,46 s: sei risoluzioni
DNS e sei letture HTTP di example.org con contenuto verificato. Unica
route predefinita su ppp0, stesso pppd PID 2194/start 23047, RX da 2455
a 11842 byte e TX da 1218 a 5195 byte. Al termine tainted=0 e sessione
attiva. Build ARM canonica riuscita e tre contratti host cellulari PASS.
Nella stessa sessione l'utente ha confermato l'ascolto della Web Radio su LTE.
Durante l'arresto con Web Radio attiva la UI del bundle ha dichiarato cleanup
rete incerto dopo 5,9 s; il servizio LTE ha confermato usb-release dopo 8,6 s.
Verificati PID UI terminato, assenza di ownership, modem spento, sola lo,
audio e GPIO sicuri. Conservato il lock residuo in RAM con altro nome,
ripetuta la procedura di arresto, smontaggi e halt. Da riprovare con la UI
della candidata prima della promozione.
Prova su una SIM e una sessione in RAM. Restano il boot a freddo con
il servizio DNS corretto fin dal lancio, la durata prolungata, la perdita
di copertura, il rientro Wi-Fi e la consegna persistente.

### Ripetizione del collaudo dopo un avvio a freddo

Dopo POR, prima attivazione con UI e tre componenti LTE della candidata
`cold-lte.tgz` in RAM (SHA-256 `fe2528c9...36c38182`). Modem spento
all'avvio, PIN accettato, registrazione e prima connessione riuscite.
Unica route su ppp0, DNS nativo in /run/ppp e lettura HTTP con contenuto
verificato tre volte in 61 s, stesso PID/start PPP. Al ritorno al Wi-Fi,
off e usb-release completati in 8,74 s, PWRMON spento, assenza di pppd,
ppp0 e ownership. wlan0 ha ottenuto la sola route predefinita e scaricato
la pagina di controllo con contenuto verificato. Cattura COM8 nella
sessione 05. Le osservazioni sul pannello richiedono conferma dell'utente.
Alla successiva accensione, dopo l'identita, il worker e passato direttamente
alla chiusura senza probe SIM o lancio PPP. Off completato in 6,75 s,
PWRMON spento, sola interfaccia lo, ownership rimossa e tainted=0.

Sessione chiusa il 23 novembre con modem spento, p4 e p10 smontate,
sync completato e `System halted` in `lte-live-20261123-04/readable.log`.
Plink chiuso e COM8 rilasciata. Alla nuova postazione verificare la porta
seriale e avviare la cattura a 115200 8N1 con stop autoboot armato prima
di alimentare. Riprendere dal boot temporaneo `p4-fac40b728d90e0a2`.
Sotto `firmware/` sono disponibili i tre artefatti da caricare in RAM:

- `ui-prototype/l01-l04-live-current-20261121/cellular-control-fix` (GPIO).
- `evidence/serial/lte-live-20261123-05/cellular-dns.sh.gz` (servizio con controllo CGATT e percorso DNS corretto).
- `evidence/serial/lte-live-20261123-05/cellular-ppp-ipv4` (launcher PPP solo IPv4,
  SHA-256 `b895de95205b8c8f3c2ea9f8f6ce997613baa63327fcd4271d32e8fd00593419`).

Ripristinare la traccia PPP in RAM prima di Attiva modem. Usare la stessa SIM
e APN `apn.fastweb.it`; verificare IPCP, route, DNS e traffico via ppp0.

## Collaudo seriale senza SIM del 23 novembre 2026

Con Wi-Fi attivo e senza aprire PPP, il servizio integrato e stato provato
da COM8 con il solo helper GPIO corretto in RAM (SHA-256 `e460cf9b...0249a1d`).
Accensione e identita Telit LE910 riuscite, USB `1bc7:0036`, sei ttyACM e
`wwan0`. Il probe si e fermato a `step=sim result=11` con slot vuoto.
Off ordinario riuscito fino a `usb-release`, PWRMON spento e `tainted=0`.
Cattura locale: `firmware/evidence/serial/lte-live-20261123-03/`.
Restano da provare il percorso UI, il bundle con fix integrato e,
con SIM inserita a radio disalimentata, registrazione, PPP e traffico reale.

## Collaudo live L03 del 21 novembre 2026

Sul boot temporaneo `p4-fac40b728d90e0a2`, il primo `radio4g-cellular on`
ha fallito prima dell'accensione. `cellular-control` confrontava il nome GPIO
completo con `/sys/kernel/debug/gpio`, che tronca i consumer a 20 caratteri:
`ram-cellular_usb_vbu` e `ram-cellular_hw_shut`. L'helper e stato corretto
nel sorgente con confronto del prefisso stampato; l'ELF ARM statico verificato
e stato caricato **solo in RAM**. Con `PATH` temporaneo, on/identita Telit
LE910/USB (sei ttyACM e `wwan0`) sono riusciti; probe SIM ha restituito 11
con SIM assente, coerente con la configurazione dichiarata dall'utente.
Off ordinario ha rimosso porte, ownership e alimentazione; GPIO tutti bassi,
PWRMON off, `tainted=0`. Il candidato installato resta FAIL per l'helper
originale. La prova SIM/PPP e bloccata perche manca l'adattatore SIM corretto;
non inserire la SIM a radio alimentata. La patch RAM non qualifica il bundle,
PPP o Internet; preparare
un successore riproducibile e ripetere il collaudo con SIM inserita a radio
spenta e APN noto.

## Osservabilita L03 offline del 6 novembre 2026

Il successore integrato dell'helper AT accetta soltanto righe terminali
complete, evitando CONNECT troncato o CONNECTIVITY interpretati come
successo. Test con peer PTY su host e ARM. La selezione porte integrata
rifiuta parent Telit multipli e interfacce ambigue, preservando il controllo
GPIO con readback. Harness RAM storico invariato. Un OK identico tardivo
resta indistinguibile senza ID transazione e non e dichiarato risolto.

Il controllo del bearer registra separatamente ownership PPP, route, IP
e configurazione DNS; non registra credenziali o risposte AT grezze.
L'esito finale e `internet-unverified`: resolver configurato non dimostra
risoluzione DNS o raggiungibilita esterna. La UI descrive questo limite.
I test shell e del vero helper PPP restano senza modem o rete reale.


## Contesto delle prove precedenti

Servizio e UI sono preparati offline; identita modem, SIM, PPP e traffico
Internet restano da qualificare live. L03/F04 richiedono percorso completo,
perdita/ripresa rete, cleanup e regressione audio; nessun modem avviato in questa fase.

La [roadmap](../../roadmap.md) e la
[matrice periferiche](../../qualification.md) distinguono obiettivi e prove.
Le procedure e gli artefatti sotto conservano il proprio perimetro storico;
non autorizzano nuove connessioni o promozioni hardware.

## Stato e obiettivo

Il Modulo 7 e progettato offline ma non ancora verificato live. La candidata
estende la baseline integrata senza avvio automatico del modem e deve provare:

```text
SIM J9 -> Telit LE910-EU V2 -> U19 downstream 3 -> USB host i.MX6
                                  |-> porta AT
                                  `-> porta dati -> PPP -> ppp0 -> Internet
```

La promozione richiede identita hardware, SIM pronta, registrazione EPS/LTE,
PPP con indirizzo e route, traffico IP, DNS, HTTP, spegnimento normale,
regressione proporzionata e `tainted=0`. DTB, porte tty o registrazione alla
rete da soli non bastano. Non esiste ancora un artefatto qualificato ne una
prova live del modem sotto Linux 6.18.

## Integrazione app v1 preparata offline

La candidata persistente integra ora i punti 1-4: servizio asincrono,
pagina **Impostazioni > Dati mobili**, selezione esclusiva Wi-Fi/LTE e cleanup
in standby/arresto. Non e una qualifica live: SIM, modello/firmware e mappa
porte della nuova radio devono ancora essere osservati. Batteria/energia
INA226/LTC2944 restano aperte, escluse da questo intervento.

- Modem spento al boot; `Attiva modem` ferma l'ascolto e chiude Wi-Fi prima
  di alimentare LTE. `Connetti dati` richiede APN e SIM pronta. `Usa Wi-Fi`
  chiude PPP/modem e rende nuovamente disponibili i controlli Wi-Fi; nessun
  failover o autoplay automatico. Route/DNS hanno un solo proprietario.
- APN valido fino alla chiusura dell'app, senza persistenza eMMC aggiuntiva;
  PIN mascherato e passato su pipe anonima, senza argv/env/log. Un solo invio
  PIN per boot Linux, anche dopo un riavvio dell'app; nessun PUK automatico.
- Stati distinti: avvio, PIN richiesto, SIM assente/bloccata, ricerca rete,
  registrato, connessione dati, connesso, chiusura, errore e cleanup incerto.
  Roaming sempre rifiutato; controllo periodico di PPP e registrazione.
  La dicitura connesso conferma bearer/IP/route/DNS disponibili, non prova
  automaticamente Internet: HTTP e ascolto Web sono gate live separati.
- Richieste AT e operazioni hanno scadenze. Annulla attende il completamento
  dell'operazione limitata in corso (incluso impulso ON_OFF), poi pulisce;
  non e uno spegnimento istantaneo. Nessun HW_SHUTDOWN automatico.
- PPP e identificato con PID, nome processo e tempo d'avvio. Il cleanup
  rifiuta PID estranei, conserva ownership e contesto PDP da ripristinare
  in caso di errore e blocca il passaggio a Wi-Fi/arresto confermato.
  Ripristina DNS, richiede PWRMON spento e scomparsa USB prima di concludere.
  Nella candidata `v1-fixes-r5`, `cellular-ppp` pubblica PID/tempo in un solo
  record atomico prima di autorizzare l'exec: se il lanciatore viene interrotto,
  la pipe chiusa impedisce un bearer senza ownership. Il test offline copre
  interruzioni prima/durante/dopo la pubblicazione, errore di scrittura,
  ownership preesistente ed exec fallito; il percorso connect/status/off usa
  rete simulata. `Spegni modem` conserva Wi-Fi se gia selezionato; la UI
  disabilita le azioni non applicabili prima di fermare l'ascolto.
- Kernel/DTB v15 invariati: ACM/option/NCM/PPP e pinmux cellulari gia presenti.
  `boardctl` ricompilato aggiunge i quattro controlli spenti; un helper
  verifica il livello GPIO osservato dopo ogni richiesta FIFO.
- Userspace PPP 2.5.2 e librerie derivati dagli artefatti ram14 verificati.
  La prova ARM ha scoperto che ram14 ometteva `ossl-modules/legacy.so`,
  necessario a PPP: incluso dal `libcrypto3` con SHA-256 fissato. Non
  considerare quindi la vecchia candidata ram14 gia pronta per i dati.

Sorgenti app: `platform/cellular_linux.c`, `persistent/cellular.sh` e
`persistent/cellular-control.c` sotto `app/`. La procedura
RAM sotto resta congelata: non eseguire contemporaneamente harness e UI.
Test sintetici coprono esclusione rete, APN/PIN, cancellazione, roaming,
perdita collegamento, ownership e fallimenti cleanup; test shell verificano
anche PIN non esposto e ripristino DNS. Runtime PPP e helper ARM eseguiti in
QEMU senza periferiche. Restano da provare transizioni e temporizzazioni reali.

Log diagnostici volatili: `/run/cellular/events.log` con una generazione
precedente e rotazione a 64 KiB; azione, fase, PID, tempo monotono e risultato,
senza PIN/APN o risposte AT/PPP grezze. `radio4g-debug` esporta una selezione
limitata su console, inclusi errori p4/Camera/Microfono. Acquisire prima del
POR: nessuna nuova persistenza eMMC dei log e nessun recupero dopo power loss.

Prova live sulla nuova unita: SIM J9 a radio disalimentata; prima PWRMON/USB,
poi AT/identita/SIM/registrazione. Dopo questi gate: APN, PPP e unica route
`ppp0`, DNS/HTTP e Web radio; Stop, Wi-Fi/LTE, annullamento, standby,
riavvio e regressione FM/BT/Camera/microSD. Nessun aggiornamento firmware
modem o composizione USB. [Bundle e recupero](application.md#candidata-integrata-v1-per-la-nuova-radio).

## Evidenza consolidata

| Aspetto | Progetto/popolazione | Android/firmware storico | Uso nella candidata |
| --- | --- | --- | --- |
| modulo | BOM: Telit `LE910EU2002T001`, LE910-EU V2 Cat 4 | RIL riconosce LE910 V2 | identita da `AT+CGMI`, `AT+CGMM` e `AT+CGMR`, senza assumere firmware/NV |
| USB | U26 verso USB2514B U19 porta 3 | `/dev/ttyACM0` controllo, `/dev/ttyACM3` PPP | selezione per parent USB Telit e ordine di interfaccia, non per numero tty globale |
| SIM | J9 sulla connector board; J46 main board non montato | `CPIN` nel RIL | `AT+CPIN?`; PIN inserito una sola volta senza eco, argv o file |
| dati | USB composito; antenne SMD ANT2/ANT4 | contesto PDP 3, `ATD*99***3#`, MTU/MRU 1280 | stesso percorso PPP noto, IPv4 iniziale |
| rail | `3V8_EN` su GPIO4_IO31 | `gsm_power` e script storici | spento al boot, stabilizzazione prima di ON_OFF |
| USB VBUS LTE | GPIO4_IO29 | `power-en` nel DT di produzione | abilitato solo dopo 3,8 V |
| ON/OFF | GPIO5_IO16 attraverso traslatore | impulso storico 10 s | impulso alto lato CPU, che porta basso ON_OFF* |
| HW shutdown | revisioni degli script discordanti | DT di produzione: GPIO1_IO04 | solo comando manuale di emergenza |
| stato | PWRMON/status attivo basso GPIO2_IO04 | `status-pin` attivo basso | gate per togliere il rail dopo shutdown |

Le varianti `telit_wakeup*` e `telit_shutdown*` recuperate descrivono revisioni
GPIO diverse. Non sono copiate. Per questa unita prevale il DT incorporato nel
backup Android funzionante, incrociato con schema e reti di alimentazione. Il
manuale Telit richiede ON_OFF* basso per almeno 5 s all'accensione, almeno 3 s
per lo spegnimento normale, controllo PWRMON e HW_SHUTDOWN* soltanto come uscita
di emergenza. L'impulso di 10 s mantiene il comportamento del DT/script finale
senza violare il minimo Telit.

## Scelta Linux

La candidata usa `pppd`/`chat`, non il RIL Android. E la scelta a minor rischio
per il primo test perche replica le due porte e il contesto 3 gia osservati,
resta piccola nell'initramfs e separa nettamente controllo AT e data port.

Il kernel aggiunge staticamente `CONFIG_USB_ACM`, `CONFIG_USB_SERIAL_OPTION`,
`CONFIG_USB_NET_CDC_NCM`, `CONFIG_PPP` e `CONFIG_PPP_ASYNC`. `cdc_acm` e il
percorso atteso dalle porte Android; `option` copre composizioni seriali Telit
alternative. CDC-NCM e incluso per enumerazione e diagnosi perche la
composizione LE910 V2 `1bc7:0036` lo puo esporre, ma il primo gate dati resta
PPP e nessuna composizione NV viene cambiata.
La guida USB Telit elenca i driver Linux per composizione e conferma `pppd` per
le connessioni su porta seriale. Il mainline contiene da anni gli ID LE910 nel
driver `option`.

Nelle distribuzioni complete, ModemManager con NetworkManager e la soluzione
piu manutenibile: gestisce modem, SIM e bearer e puo usare PPP, QMI, MBIM o una
netdev. OpenWrt offre sia PPP seriale sia ModemManager; Buildroot e Yocto
pacchettizzano gli stessi componenti. Non vengono portati ora in initramfs
perche aggiungerebbero D-Bus, GLib, policy e discovery automatica prima di
conoscere PID, composizione e firmware reali. Dopo la prima prova, una netdev
CDC-NCM/QMI osservata puo giustificare un secondo percorso piu veloce; non si
cambia `AT#USBCFG` o altra NV durante questo collaudo.

Riferimenti pubblici:

- [Telit Modules Linux USB Drivers User Guide rev.18](https://www.telit.com/wp-content/uploads/2024/09/TC_Modules_Linux_USB_Drivers_User_Guide_r18.pdf)
- [LE910 V2 Hardware User Guide depositata FCC](https://fccid.io/RI7LE910NAV2/User-Manual/User-Manual-3052885.pdf)
- [driver Linux `option.c`](https://github.com/torvalds/linux/blob/master/drivers/usb/serial/option.c)
- [integrazione upstream CDC-NCM per LE910 V2 `1bc7:0036`](https://lists.openwall.net/netdev/2016/03/31/70)
- [documentazione kernel CDC ACM](https://docs.kernel.org/usb/acm.html)
- [documentazione ModemManager](https://mobile-broadband.pages.freedesktop.org/docs/)
- [OpenWrt: PPP over modem](https://openwrt.org/docs/guide-user/network/wan/wan_interface_protocols)

## Contenuto della patch

- pinctrl esplicito per i cinque GPIO cellulari;
- `boardctl` conserva rail, VBUS e impulsi inattivi dal boot;
- `cellular-status` legge PWRMON tramite GPIO character device v2;
- `cellular-at` configura la tty, asserisce DTR e limita ogni transazione;
- discovery tty/netdev vincolata al parent USB vendor Telit `1bc7`;
- PIN e APN senza eco o argomento di processo; il PIN ha un solo tentativo;
- PPP 2.5.2 Alpine fissato con SHA-256, `chat`, MTU/MRU 1280 e contesto 3;
- prova isolata: rifiuta una default route Wi-Fi per dimostrare che i byte
  passino davvero da `ppp0`;
- cleanup prima PPP, ripristino del contesto 3 precedente, poi `AT#SHDN`,
  fallback ON_OFF, PWRMON e infine rail;
- HW_SHUTDOWN e separato e mai invocato automaticamente.

IMEI, IMSI e ICCID non sono necessari al gate e non vengono interrogati;
l'identita usa `CGMI`, `CGMM` e `CGMR`, non `ATI`. APN e
PIN non entrano in Git; l'APN vive in `/run/cellular/apn` con modo `0600` ed e
eliminato dal cleanup. `AT+CGDCONT=3` puo aggiornare il profilo PDP interno del
modem: lo script salva il contesto 3 precedente, scrive soltanto quello e tenta
di ripristinarlo prima dello spegnimento. Non tocca composizione USB o firmware.

## Build riproducibile

Da Linux/WSL, usando ram13h come configurazione di partenza e gli extras
effettivamente usati per ram13h:

```sh
export RADIONOVELLI_BUILD_ROOT=$HOME/radionovelli-6.18
export RADIONOVELLI_BASE_CONFIG=/mnt/c/Users/lucap/Documents/RadioNovelli/firmware/ram-test-6.18/artifacts-ram13h-bluetooth-final/kernel.config
tools/ram-test-6.18/common/build.sh

export RADIONOVELLI_BASE_EXTRAS_ROOT=$RADIONOVELLI_BUILD_ROOT/extras-bluetooth-final3
export RADIONOVELLI_CELLULAR_EXTRAS_ROOT=$RADIONOVELLI_BUILD_ROOT/extras-cellular-release4
tools/ram-test-6.18/cellular/build-cellular-tools.sh

python3 tools/ram-test-6.18/common/package.py \
  --rescue firmware/ram-test-6.18/artifacts-ram12-microsd-readonly/initramfs.cpio.gz \
  --build "$RADIONOVELLI_BUILD_ROOT/build" \
  --extras "$RADIONOVELLI_CELLULAR_EXTRAS_ROOT" \
  --output firmware/ram-test-6.18/artifacts-ram14-cellular-candidate
tools/ram-test-6.18/common/check-dt.sh
```

`extras-bluetooth-final3` e il tree locale che ha prodotto ram13h; se viene
rinominato, indicare esplicitamente il tree byte-identico invece di ricostruire
implicitamente una baseline diversa. Il builder rifiuta intenzionalmente un
tree extras gia esistente: per una nuova build scegliere un nuovo suffisso al
posto di `release4`.

La build offline del 25 settembre 2026 e in
`firmware/ram-test-6.18/artifacts-ram14-cellular-candidate/` (directory locale
esclusa da Git):

| Artefatto | Byte | Dimensione bootz | CRC32 U-Boot | SHA-256 |
| --- | ---: | --- | --- | --- |
| zImage | 4.880.776 | `0x004a7988` | `d0bf2e4f` | `d1ed601f2a945feedd090667c40174968a97a3211829122daf02c2f6d229a18e` |
| initramfs | 16.751.887 | `0x00ff9d0f` | `b9ee0293` | `51130b5a591f0fcee3f3e6d559f9a78e52145e0b7ff4c159f77e5b314544f063` |
| DTB | 38.167 | `0x00009517` | `a41ea6c8` | `3f4b4dc0c5a9a32bf48ccbded5ed7ec70626c6be525cd37b645870d480c87024` |
| kernel.config | 94.073 | `0x00016f79` | `7bc42fff` | `b4aef79df45f53bd8ac39d9e617b90e3acd563baac15b298294df39852413f1f` |

Controlli U-Boot dopo i trasferimenti:

```text
crc32 0x12000000 0x004a7988
crc32 0x12c00000 0x00ff9d0f
crc32 0x18000000 0x00009517
```

Risultati attesi nello stesso ordine: `d0bf2e4f`, `b9ee0293`, `a41ea6c8`.

Sono stati verificati offline: hash dei pacchetti, compilazione con warning
come errori dei tre helper C, sintassi `bash`/`dash`, dipendenze ELF di
`pppd`, opzioni kernel, pinmux nel DTB compilato e contenuto/mode del nuovo
initramfs; il packaging ripetuto ha prodotto gli stessi hash. Il comando
candidato, non ancora verificato live, e:

```text
setenv bootargs 'console=ttymxc3,115200n8 earlycon rdinit=/init'
bootz 0x12000000 0x12c00000:0x00ff9d0f 0x18000000
```

## Procedura live

Prerequisiti: SIM dati inserita in J9 a radio disalimentata, ANT2/ANT4 presenti,
APN corretto noto, cattura seriale avviata e interruzione automatica del
countdown U-Boot armata prima del POR. Non montare eMMC e non avviare Wi-Fi.
Trasferire zImage, initramfs e DTB, verificare i tre CRC e avviare con il
contratto RAM comune.

1. Confermare lo stato iniziale e accendere:

   ```sh
   cellular-power.sh status
   cellular-power.sh on
   cellular-probe.sh enumerate
   cellular-probe.sh identity
   cellular-probe.sh sim
   ```

2. Solo se compare `+CPIN: SIM PIN`, eseguire `cellular-pin.sh`. Il PIN viene
   letto dalla console senza eco e non va incollato in comandi o log. Un errore
   termina senza retry per non consumare altri tentativi.

3. Attendere la registrazione e raccogliere radio/operatore:

   ```sh
   cellular-probe.sh wait-register
   cellular-probe.sh network
   ```

   `CEREG` valido e `1` (home) o `5` (roaming). Lo script distingue i due casi
   e `cellular-connect.sh` rifiuta il roaming per default. `CSQ=99` o
   `CESQ=255` indica misura non disponibile, non automaticamente un guasto
   antenna.

4. Inserire l'APN senza credenziali nel transcript e collegare:

   ```sh
   cellular-apn.sh
   cellular-connect.sh all
   ```

   Se e stata osservata registrazione roaming e il traffico e stato
   esplicitamente autorizzato, il solo comando di collegamento diventa
   `CELLULAR_ALLOW_ROAMING=1 cellular-connect.sh all`. L'autorizzazione non
   viene memorizzata.

   Il successo richiede `ppp0`, un indirizzo negoziato, unica default route su
   `ppp0`, ping vincolato all'interfaccia, DNS e download HTTP con contenuto
   atteso. Il test HTTP e piccolo ma consuma traffico SIM.

5. Chiudere sempre:

   ```sh
   cellular-cleanup.sh
   ```

   Atteso: `ppp_processes=0`, `ppp_interfaces=0`, `telit_ports=0`,
   `telit_netdevs=0`, `modem_powered=0`, `tainted=0`. Se lo spegnimento normale
   fallisce, lo script lascia il rail acceso per non corrompere il modem.
   Registrare PWRMON, porte e log PPP; soltanto dopo usare consapevolmente
   `cellular-power.sh emergency-off`.

## Gate e diagnostica discriminante

| Fallimento | Prima verifica | Interpretazione successiva |
| --- | --- | --- |
| PWRMON non attivo | `3V8_4G` a TP53 e sequenza GPIO | rail/power sequence prima di USB |
| PWRMON attivo, nessun `1bc7:*` | U19 presente, GPIO4_IO29, ramo downstream 3 | VUSB/hub/composizione prima di PPP |
| porte presenti, niente `OK` | DTR, prima e quarta interfaccia, `dmesg` | mappa porte/driver; non cambiare USB config |
| `SIM PIN` | `cellular-pin.sh` una volta | PIN richiesto, non guasto SIM |
| `SIM not inserted` | sede J9 e SIM a radio spenta | percorso SIM/presenza |
| `CEREG` 2/3/4 | `COPS`, `CSQ/CESQ`, bande/operatore | rete/RF/SIM, non PPP |
| dial senza `CONNECT` | contesto 3, APN, `CGATT` | APN/bearer/porta dati |
| `ppp0` senza Internet | IP, route unica, DNS separati | distingue bearer, routing e DNS |

Il primo test discriminante resta PWRMON piu enumerazione USB. Non ha senso
debuggare APN o PPP finche questi due gate non sono entrambi osservati.

## Regressioni dopo il successo LTE

Con modem spento e cleanup completato: smoke console, Wi-Fi connect/cleanup,
FM breve con T4B volume 2 e speaker raw 16/16, display/touch/controlli e almeno
enumerazione storage senza mount eMMC. La coesistenza Wi-Fi/LTE e il failover
applicativo appartengono alla fase successiva; il gate Modulo 7 dimostra prima
un solo uplink cellulare inequivocabile.
