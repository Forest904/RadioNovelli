# Roadmap del prodotto Radio4G

## Direzione e stato corrente

Obiettivo: un prodotto mantenibile su hardware originale, con sistema Linux
6.18, app C/LVGL composta da backend locale e frontend, e server Python nella
stessa repository. I confini sono logici e testabili: nessun obbligo di processi
separati o API remota fra backend e frontend. La radio conserva le funzioni
locali senza server e senza account. Il bring-up e patrimonio acquisito, mentre
LTE, difetti residui e qualifica integrata restano aperti.

La sequenza concordata e: refactoring -> completamento Linux/hardware ->
funzioni app -> server insieme all'app -> qualifica di produzione. Nessuna
scadenza prefissata; priorita basate su dipendenze, affidabilita e valore d'uso.
Gli identificativi R/F/U/V2 esistenti restano riferimenti; v1/v2 nei resoconti
storici non definiscono piu da soli il perimetro commerciale.

**Priorita concordata: una fase estesa interamente offline di refactoring
prima di tornare alla radio.** Obiettivo: moduli altamente coesi, dipendenze
esplicite e disaccoppiate, lifecycle verificabili e codice comprensibile.
Non e un rifacimento da zero: migrare un percorso alla volta preservando
comportamenti, protocolli e sequenze hardware gia validati.

Nuova unita: CID `150100384753443452137d1358903400`, p10 2 GiB/p4 3616 MiB.
Installato scroll7 `p4-e26bcf787feff28d`; candidato offline consolidamento9
`p4-ddc9b18f10b98f34`. Ultimo stato documentato, non riconfermato: System
halted, p4/p10 smontate, audio sicuro, `tainted=0`. Nessun backup esterno
p4/p10; rollback scroll7, ponte compatibile e rescue RAM indipendente da p10
vanno preservati. P6 non contiene il rescue precedente.
[Artefatti, fix ed evidenze](linux-6.18/application.md#consolidamento9-offline).

U26/U28a e U27 sono risultati acquisiti nei percorsi documentati, non
milestone da ripetere come installazione iniziale. La [matrice periferiche](peripheral-status.md)
distingue vecchia radio, nuova radio e copertura delle singole release.
Questa roadmap pianifica lavoro: non promuove feature e non autorizza
connessioni, POR, scritture eMMC, modifiche U-Boot o hardware.

## Metodo e ordine delle milestone

R01-R07 sono chiuse come contratti offline; R07 non aggiunge una qualifica live.
R01-R07 costituiscono il percorso obbligatorio offline;
i test di R06 accompagnano ogni migrazione, non arrivano solo alla fine.
Le feature F01-F06 si preparano offline sui nuovi contratti; U29 e la parte
hardware di U30 vengono dopo il gate R07 e una successiva fase live concordata.
I contratti di aggiornamento e catalogo si definiscono nel percorso R05/S01;
R06 copre solo diagnostica locale. Il contratto remoto della telemetria e
rinviato a S01/S03;
il server si implementa dopo la fase app. L01-L04 chiudono la base Linux prima
del suo congelamento; L05 e opzionale. Le F esistenti restano percorsi funzionali,
F07-F10 ampliano il prodotto. U29 qualifica gli incrementi integrati; P01 chiude
la release commerciale, senza promuovere automaticamente tutto il backlog.

Ogni incremento deve dichiarare responsabilita e dipendenze del modulo,
invarianti preservate, difetto o accoppiamento rimosso, regressioni e limiti.
Separare cambi strutturali da nuove funzioni; evitare framework generici
senza un secondo uso concreto. Conservare API/versioni e rollback dei dati.
Misurare dipendenze, blocchi sul thread UI, risorse e transizioni coperte:
numero di file o test verdi da soli non dimostrano qualita architetturale.
Log, fixture derivate e manifesti restano in `firmware/`; aggiornare i
soli documenti canonici di modulo e la matrice, senza diari paralleli.

## Refactoring offline prima della radio

### R01 - Contratti, confini e baseline riproducibile

**R01 chiusa offline il 20 ottobre 2026:** controllo snapshot/confini e procedura
versionata in `tools/prototype-ui/r01/`; contratti e inventario nel documento
[sistema/UI](linux-6.18/application.md#r01-contratti-confini-e-baseline-offline).
61/61 test host, 12/12 transazioni, tre prove ARM/QEMU e doppia build/payload
superati. La UI ARM coincide con consolidamento9; il nuovo payload differisce
solo per lo snapshot dei sorgenti R01 e il manifesto. Nessuna nuova qualifica
live deriva dai test host/QEMU.

FM/speaker, CD, Web, acquisizione VGA e WAV hanno percorsi reali gia riusciti;
i difetti recenti emergono soprattutto nel coordinamento e nel recupero.
Prima di spostare codice occorre fissare cosa ciascun modulo deve preservare.

**Lavoro:** mappa delle dipendenze fra UI, dominio, coordinamento, servizi e
adattatori hardware; contratti di avvio/Stop/cancel/error e inventario delle
risorse. Registrare profili audio, formati persistenti e copertura per unita.
**Chiusura offline:** build baseline riprodotta, test di caratterizzazione
eseguibili, direzione delle dipendenze esplicita e nessuna dipendenza da LVGL
nel dominio. La golden baseline resta requisito, non materiale da riscrivere.

### R02 - Proprieta delle risorse e coordinamento dei servizi

**R02 chiusa offline il 20 ottobre 2026:** autorita comune per player,
scanner, Camera/Microfono, rete e accessi storage applicativi; lease,
generation, conflitti e rilascio incerto verificati con test host e ARM/QEMU.
I lock tra processi restano attivi. Nessuna installazione o qualifica live.

Il percorso antenna -> T4B -> MAX98089 -> amplificatore -> speaker e valido;
cache, scanner e player devono coordinarne l'uso senza confondere RF e lock.
I fix FM/CD che attendevano diversamente lo scanner mostrano il limite attuale.

**Lavoro:** autorita comune per risorse condivise, acquisizioni identificabili,
ordine di rilascio e conflitti espliciti; distinguere tuner/UART, audio,
Camera/Microfono, rete e storage. La cache non acquisisce il tuner.
**Chiusura offline:** nessun doppio proprietario nelle transizioni simulate,
richieste obsolete rifiutate, Stop prioritario e rilascio idempotente; ogni
servizio usa lo stesso contratto senza ricopiare esclusioni nella UI.

### R03 - Applicazione separata dalla UI e stato osservabile

**Chiusa solo offline:** coordinatore con ID/generation, code limitate,
snapshot per valore, Stop/Cancel prioritari e gate R02 per ogni risorsa. Il
passo applicativo Linux/simulatore riceve intenzioni di player, controlli,
CD/microSD, scansione, Bluetooth, rete, Camera e Microfono. Le viste non
eseguono I/O hardware/storage o join; l'ordine di cleanup e in un runner
separato dal loop LVGL. CD/microSD passano da porte di intenzione e snapshot
copiate; la consultazione microSD usa tentativi non bloccanti. Camera pubblica
stato e pixel prima dell'ACK; Browser mantiene il frame fino al refresh LVGL.
`CAM_DELETE` trattiene il lease fino all'esito del commit; uno stato
incerto impedisce la conferma di shutdown. Il writer p10 fallito resta
incerto. Test senza display, worker trattenuti, Stop ripetuti, touch/encoder,
feedback di salvataggio, suite host 74/74, build ARM, ARM/QEMU e schermate
1024x600 superati. Nessuna prova R03 live o con Chromium reale; nessuna
release. I tempi e i blocchi di ioctl/join target appartengono a R04.

### R04 - Lifecycle, errori e arresto ordinato

U24 ha verificato arresto durante FM; scroll7 ha concluso con audio sicuro,
sync, smontaggio e halt. Queste prove non coprono ogni servizio o ioctl bloccato,
e halt non dimostra lo spegnimento elettrico.

**R04 chiusa come contratto offline:** contratto lifecycle con deadline monotona ed
esiti separati per rilascio/commit, runner di shutdown che continua le fasi
indipendenti e trattiene storage/display quando le dipendenze restano incerte.
Join dei worker principali e reaping di Wi-Fi/BlueALSA hanno attese limitate;
un timeout conserva l'ownership. Il commit finale preferenze puo acquisire p10
senza riaprire globalmente l'arbitro. La chiusura rete Linux ora usa un worker
supervisionato. Anche gli adattatori servizi, audio, la quiescenza Camera e il
commit storage sono ora osservati con worker: un fault audio trattenuto lascia
procedere Camera, preserva il lease incerto e blocca rete, storage, display e
marker di successo. Display attende anche storage, che legge vista e controlli.
Stop/snapshot Browser e `player_poll()` sono eseguiti in worker supervisionati;
il teardown LVGL locale precede retire/reset Browser nel worker servizi.
Scanner e Microfono chiudono nel worker audio e i lease sono confermati solo
dopo il reaping. Una chiamata trattenuta lascia procedere Camera e blocca
storage, display e marker finale; il timeout non interrompe la syscall.
La fase display ora controlla anche l'esito della distruzione di vista/Browser,
Camera, touch e framebuffer: un errore sopprime il marker di cleanup confermato.
Se il worker Browser termina ma il figlio resta attivo, la sessione rimane
raggiungibile e Stop ripetuto non libera il suo contesto. Il ripristino dei pixel
del framebuffer rimane un tentativo osservato dalle syscall, non una verifica
fisica del pannello.

Verifica offline: 80/80 CTest host, confini architetturali, 12/12 regressioni
transazionali, build ARM statica con CID/UUID della nuova radio e contratti
lifecycle/shutdown su QEMU Cortex-A9. Il simulatore conferma Stop, standby,
wake senza autoplay e feedback di cleanup incompleto. Chromium host reale
155.0.8059.84 ha superato chiusura/riapertura del bridge e SIGKILL del
processo con errore CDP, cleanup e riapertura. Questi esiti non qualificano
syscall kernel, prestazioni o arresto fisico sulla radio; il prossimo test
discriminante e una chiamata/ioctl trattenuta sul target in diagnostica RAM,
con osservazione seriale dei lease e dello stato sicuro.

**Lavoro:** esiti distinti per successo, errore con rilascio, rilascio incerto
e commit incerto; deadline, cancellazione, join/reaping e dipendenze di
shutdown comuni. Valutare isolamento in processi per operazioni non interrompibili.
**Chiusura offline:** fault/timeout in ogni fase, avvii parziali e Stop ripetuti
non lasciano proprietari software; nessun successo dichiarato dopo cleanup
incerto. Documentare le attese kernel non limitabili, senza inventare timeout efficaci.

### R05 - Persistenza e release con contratti comuni

**Chiusa solo offline (21 ottobre 2026):** p10 verifica anche UUID/spazio e trattiene il lock
fra processi dopo sync o ritorno RO incerto; p4 trattiene il lock dopo rilascio
incerto. I writer preferenze, cache, Wi-Fi e bond distinguono il risultato del
worker dal commit/rilascio. Le letture U27 espongono assente, corrotto, futuro,
estraneo, errore I/O e fallback alla copia precedente; le scritture Wi-Fi non
rimpiazzano un file illeggibile. Il manager host prova compatibilita dati e
predecessore in manifesti v2. Il packager triage8 emette il descrittore v2
con hash e dimensioni dei componenti reali; Camera e Microfono ARM sono
ricompilati e il comando `radio4g-recover discard` elimina soltanto residui
indicati esplicitamente dopo i controlli di identita e lock. Stage, switch e
launcher sono generati da template espliciti con valori del manifesto e del
profilo identificato; l'ordine operativo e invariato. Suite host 81/81,
manager 15/15, script reali 16/16,
ARM/QEMU e due build/payload identici verificati offline. Il digest del
manifesto v2 e fissato negli script: modifiche a schema, predecessore o
compatibilita dati sono rifiutate prima di remount e scritture anche con
`SHA256SUMS` rigenerato.

U27 ha provato preferenze/reti/bond; sulla nuova unita foto e WAV scroll7
sono stati riletti dopo POR. I fix cache, worker preferenze e trap sync/RO
sono una base, non una dimostrazione di resistenza a guasti eMMC.

**Limite della chiusura:** fault simulati, QEMU e payload identici non provano
durabilita eMMC o comportamento fisico della radio. Il release manager rimane
host; nessuna migrazione dati, modifica geometrica o connessione alla radio.

### R06 - Test delle transizioni e osservabilita

**Completata solo offline:** banco UART pseudo-terminale esteso a NAK, risposta
tardiva dopo cancel, riapertura e perdita peer; scanner e player reali nello
stesso PTY con FM→DAB, Stop e rilascio confermati; il mock integrato FM/DAB ora
invalida il trasporto dopo cancel di comandi inviati. Il contratto diagnostico
interno registra ID/generation, lease e fase in coordinatore/arbitro in un buffer limitato;
esportazione locale esplicita. Una matrice player/arbitro esercita 360 cambi
direzionali con seed 606 e Stop ripetuti. `r06/verify.py` inventaria i test
esistenti e conserva log e misure fuori Git. La suite host completa passa 84/84;
37 contratti isolati, tre prove Chromium su pagine locali, il simulatore
Browser con Chromium host e quattro ARM/QEMU passano nei budget
dell'harness. Due build ARM e due payload sono byte-identici e il bundle supera
la verifica triage8. I budget specifici dell'app e le combinazioni reali
sono verificati nei contratti sotto; non qualificano l'hardware.
Una sequenza del runtime attraversa tutte le sei sorgenti e i due servizi di
acquisizione con Scanner, blocco DAB legacy, cleanup incerto e sblocco. Il
simulatore 1024x600 misura ora latenza del passo UI, accettazione, Stop,
rilascio, CPU, RSS e zero scritture dirette del processo; le soglie derivano da
dieci baseline WSL e sono versionate. Un audit `strace -ff` separa ora le
scritture dei processi/worker Camera, Microfono, Web e Chromium: due baseline per
servizio fissano i budget del test in `r06/budgets.json`, con percorsi di
fixture ammessi e nessuna scrittura osservata in `/persist`. CD→Web→CD e
SD→Web→SD attraversano i rispettivi adattatori nello stesso player, con
worker e decoder Web reali su un server HTTP locale. Il test SD continua con
registrazione Microfono e acquisizione Camera reali, passando dallo stesso
arbitro prima di riprendere SD. Lo stesso ciclo attraversa poi
Browser→Web→Browser con client Chromium, audio/FIFO e trasporto Web reali.
E un ciclo host che compone player, arbitro e adattatori di produzione; la UI
1024×600 e il binario target hanno verifiche separate.
Il verificatore R06 controlla budget, scritture e cleanup dello stesso ciclo;
i fault Camera/Microfono sono coperti dai contratti transazionali separati.
Il ciclo integrato conferma zero descrittori, thread, figli diretti e lease
residui dopo il recupero; il crash Chromium rilascia FIFO e audio.
Una suite host ha esposto una race nella fixture Microfono fra snapshot
completato e thread joinable; la ripetizione del test dopo la correzione della
fixture passa 20/20. La matrice per funzione, le evidenze e i limiti sono in
[sistema/UI](linux-6.18/application.md#r06-transizioni-e-diagnostica-completata-solo-offline).

Il vecchio mock UART non riproduceva l'invalidazione dopo cancel; poteva
passare mentre il trasporto reale impediva Stop. I 60 test host e 12 test
transazionali del consolidamento sono una baseline, non copertura completa.

**Gate offline superato:** matrice FM/DAB/CD/Web/SD/Camera/Microfono/Browser con
avvio, cambio, cancel, errore e shutdown, usando i livelli di modello,
adattatore e integrazione dichiarati in sistema/UI. Nei casi recuperabili il
test integrato verifica l'assenza di thread, figli diretti, descrittori e lease
residui; i fault transazionali non confermano cleanup incerto. Budget host/QEMU,
latenze UI e scritture dei servizi figli passano; ASan/UBSan passano sui percorsi
compatibili. TSan in WSL fallisce prima dell'avvio dei test per `unexpected
memory mapping`, quindi non fornisce evidenza sui thread. R06 non qualifica
prestazioni ARM/hardware o durabilita eMMC. Il gate R07 successivo e chiuso
solo offline; non comporta un ritorno automatico alla radio.

### R07 - Revisione architetturale e gate di uscita offline

Scroll7 resta la baseline installata; consolidamento9 e il riferimento storico
offline.
Le prove della vecchia radio e il successo di singoli servizi non certificano
una release integrata ricostruita dopo il refactoring.

**Chiusa solo offline il 23 ottobre 2026:** la revisione ha separato gli snapshot CD/SD e del
catalogo dalle strutture pthread, collocato i runner in `platform/`, e spostato
il reaping Browser fuori dal teardown della vista. L'ingresso
`tools/prototype-ui/r07/verify.py` conserva sorgenti, ambiente, comandi,
hash ed esiti; un passo mancante o fallito lascia il gate aperto. La scansione
transitiva degli include e accompagnata dalla revisione dei percorsi dinamici.
Il report finale `r07-gate-20261023-03` e `PASS`: 84/84 host, R06 completo
con 56 risultati senza failure, manager 15/15, script 16/16, quattro ARM/QEMU,
ASan/UBSan e due build/payload identici. Candidata
`p4-3f959fb2970a4564`, payload SHA-256
`548ef094a4d7e83634e9bc894aaacd3d8dda3d92b667ea720e68b632287aa336`.
Fonte per snapshot, limiti e piano live minimo non eseguito:
[sistema/UI](linux-6.18/application.md#r07-revisione-architetturale-e-candidata-chiusa-solo-offline).

**Lavoro:** revisione completa dei confini R01-R06, dipendenze residue,
contratti e documentazione corrente; packaging riproducibile e recupero.
**Chiusura offline:** UI disaccoppiata, ownership unica, esiti coerenti,
regressioni delle baseline e transazioni superate, matrice delle feature con
limiti espliciti e candidato distinto. Nessun difetto critico di ownership,
corruzione dati o falsa conferma di cleanup noto e lasciato senza trattamento.
Solo dopo questo gate si prepara il piano live minimo, non un ritorno automatico alla radio.

## Completamento del sistema Linux

Questa fase segue R07 e comprende preparazione offline e prove target concordate.
Non spostare indiscriminatamente logica applicativa nel kernel: per ogni limite
registrare livello responsabile, comportamento atteso, prova minima e regressioni.
L'obiettivo e il controllo hardware completo ottenibile a cablaggio invariato;
una capacita non dimostrata resta aperta, anche se attesa dal progetto.

### L01 - Alimentazione, standby, display e batteria

**Lavoro:** completare driver/DTB e servizi per poweroff elettrico, standby/wake,
backlight realmente spento e livelli utili; INA226/LTC2944 con scaling,
calibrazione e validita. Distinguere policy applicativa da meccanismi Linux.
**Chiusura:** misure di tensione/corrente e consumi nei diversi stati, cicli
ripetuti di wake e spegnimento, cleanup audio/storage e comportamento a batteria
bassa. Halt e PWM zero non bastano. Eventuali limiti del cablaggio vanno
esplicitati e risolti nel perimetro di prodotto prima del freeze. F05 usa queste
misure per la presentazione e le policy, senza inventare percentuali.

### L02 - RTC, Camera e percorsi audio

**Lavoro:** retention RTC a radio realmente spenta e recupero ora invalida;
Runtime PM/CSI e preview Camera ripetibile; routing, bias microfoni, mute,
uscite e PCM T4B per valutare FM/DAB verso Bluetooth.
**Chiusura:** cicli cold boot/acquisizione/Stop, foto e WAV verificabili,
transizioni FM/DAB/Microfono senza correzioni manuali, regressione golden audio;
RTC verificato dopo perdita alimentazione. Risoluzione Camera superiore e
percorsi audio aggiuntivi richiedono prove proprie; vedere F02/F03/F09.

### L03 - LTE e connettivita affidabile

**Lavoro:** completare il percorso LE910-EU V2 da alimentazione/USB/AT a SIM,
registrazione e PPP/IP/DNS; gestione uplink, disconnessione e cancel con F04.
**Chiusura:** dati effettivamente instradati su LTE, perdita e ripresa rete,
cleanup modem, nessun segreto nei log e regressione Wi-Fi/audio. Le sole UI,
risposte AT o inclusione degli helper non qualificano il 4G.

### L04 - Contratto e congelamento del sistema

**Lavoro:** inventario riproducibile di kernel/config/patch, DTB, firmware,
runtime/librerie e servizi; separare manifesti sistema e app, ABI e profili
hardware supportati. Verificare prima del freeze i prerequisiti di tutte le
feature pianificate: Bluetooth Sink, Camera oltre VGA, DVD e Browser compresi.
Definire quali dipendenze userspace possono appartenere al bundle app senza
cambiare l'OS. Nessun cambio di distribuzione implicito.
**Chiusura:** L01-L03 qualificati, limiti residui espliciti e compatibili con il
perimetro concordato, recupero verificato, app ricostruibile contro il runtime
fissato e aggiornabile separatamente. Un requisito irrealizzabile non si chiude
come superato: richiede una decisione sul prodotto. Gli aggiornamenti ordinari
non aggiornano kernel/DTB/OS; futuri difetti di sistema richiedono una decisione
di manutenzione dedicata, non un payload app che li modifichi di nascosto.

### L05 - Bluetooth ricevente opzionale

Da affrontare a fine fase Linux se sostenibile, senza ritardare i problemi
fondamentali L01-L03. Obiettivo A2DP Sink: telefono o altro trasmettitore invia
musica alla radio, riprodotta dagli speaker.
**Lavoro:** verificare supporto stack/runtime, discovery/pairing, routing PCM,
volume, esclusione con altre sorgenti e ruoli Source/Sink.
**Chiusura:** ascolto target, Stop, perdita/reconnect, coesistenza Wi-Fi e
cleanup ripetibili. Nessuna ricezione automatica o supporto dedotto dalle prove
A2DP Source. Se rinviato, registrare prerequisiti nel freeze L04 e stato aperto.

## Funzioni dell'app e completamento del prodotto

### F01 - Cataloghi FM/DAB, ricezione e avvio prevedibile

FM scroll7 e udibile; RDS ha una baseline same-tune distinta dai nomi UI.
DAB Radio1 e stato ascoltato sulla vecchia radio, mentre sulla nuova Play
ha ricevuto NAK fe dopo startup riuscito; il TSV ereditato non identifica i servizi.

**Lavoro/offline:** catalogo separato dalla ricezione, cache FM e ultimo completo,
rescan esplicito, freschezza ignota; decidere la policy di scansione iniziale
senza monopolizzare il tuner. DAB: identita/metadati, enumerazione e invalidazione
DB, senza ClearDB o scansioni distruttive implicite; Play legacy resta bloccato.
**Chiusura:** fixture verificano identita, cambi DB, cache vuota/corrotta e cancel;
poi live reload/cache, cambi FM-DAB e servizio corretto. Totale DB non prova
identita; strength non e SNR e non giustifica soglie RF inventate.
[Riferimenti](linux-6.18/application.md#fm-e-rds).

### F02 - Audio coerente, media e uscite

FM analogico, CD S16 stereo 44,1 kHz, Web decodificato e microSD hanno ascolti
validati nei percorsi della matrice; Web/CD verso Beats hanno prove dedicate.
Guadagni e conversioni differenti non vanno uniformati senza misure.

**Lavoro/offline:** contratti PCM/backpressure/underrun, routing/volume/mute e
cleanup; test WAV/MP3, seek/rimozione, CD/eject e perdita BT. Identificare
`item=3` microSD prima di attribuirne il fallimento al decoder; stato Bluetooth
UI e autorita del volume devono riflettere il backend.
**Chiusura:** test transizioni e segnali noti; poi misure/ascolti di clipping,
livelli e latenza, CD speaker->BT e reconnect. FM/DAB->BT richiede prima PCM
T4B riconoscibile; jack automatico subordinato a segnale fisico dimostrato,
attualmente non attestato dal cablaggio. Nessuna nuova uscita abilitata per sola simmetria.
[Audio](linux-6.18/audio.md), [media](linux-6.18/storage.md),
[Bluetooth](linux-6.18/bluetooth.md).

### F03 - Camera, galleria e Microfono

Sulla nuova radio foto VGA e WAV stereo 10 s sono stati salvati e riaperti
dopo POR. Una successiva preview ha fallito Runtime PM/CSI: persistenza dei
file e ripetibilita del sensore sono risultati distinti.

**Lavoro/offline:** lifecycle senza rebind indiscriminati, quote e fault archivio;
galleria a schermo intero, swipe, zoom, rotazione ed Elimina con conferma,
preservando RAW/metadati. Separare consultazione da acquisizione esclusiva.
**Chiusura:** contratti servizio/archivio e UI testati; poi preview ripetibile,
scatto e WAV integri, bias dopo FM/DAB senza correzione manuale, associazione
J18/J19 ai lati fisici. Nessuna qualifica automatica autofocus/5 MP.
[Camera](linux-6.18/camera.md), [Microfono](linux-6.18/microphone.md#microfono).

### F04 - Rete Wi-Fi/LTE e ora

WPA2, DHCP/DNS e NTP hanno prove live; profili Wi-Fi estesi e servizio LTE
sono inclusi offline. La retention RTC a radio realmente spenta resta aperta:
ora che avanza mentre la radio e accesa a batteria non la dimostra.

**Lavoro/offline:** lifecycle rete e scelta uplink separati dai player;
SAE/PMF, OWE, EAP/certificati e legacy espliciti, reconnect/persistenza;
SIM/APN/PPP e cancellazione senza segreti nei log, policy ora attendibile.
**Chiusura:** parser/worker/fault testati; poi WPA2 prima dei metodi estesi,
LTE PWRMON/USB/AT prima di SIM/PPP/DNS/Web, regressione audio e cleanup;
retention e recupero dopo perdita alimentazione con prova dedicata.
[Wi-Fi](linux-6.18/wifi-network.md), [LTE](linux-6.18/cellular.md).

### F05 - Batteria, energia e stati di alimentazione

INA226 ha fornito letture di tensione; LTC2944 e documentato ma scaling e
letture utili non sono qualificati. Luminosita/standby hanno prove, mentre
backlight zero non significa pannello spento e halt non significa poweroff.

**Lavoro/offline:** modello telemetria con unita/calibrazione/validita, parametri
da schema e stati UI per dato assente; separare misura, stima di carica e policy.
**Chiusura:** conversioni/limiti testati; successivamente confronto INA226 con
multimetro, sense resistor/LTC2944 e consumi nei diversi stati. Percentuali,
autonomia e arresto per batteria non si deducono da sole tensioni nominali.
[Stato hardware](peripheral-status.md#ora-alimentazione-e-periferiche-residue).

### F06 - Browser/YouTube isolato e sperimentale

Pipe/local e scroll della pagina consenso sono riusciti; chiusure con
ProtocolError e nessun video qualificato impediscono di considerarlo maturo.
Il suo errore deve restare confinato, senza compromettere il sistema radio.

**Lavoro/offline:** adattamento ai contratti R02-R04, limiti processi/memoria,
crash/timeout/Back e cleanup audio/rete; nessun rifacimento Browser nel core.
**Chiusura dell'isolamento:** guasti isolati e ritorno UI sicuro nei test.
La qualifica Browser resta separata: clip locale, navigazione/risultati/scroll,
poi YouTube 144/240p, audio/AV sync e risorse misurate sul target.
[Gate](linux-6.18/application.md#youtube6-con-barra-laterale-scroll7-offline).

### F07 - Uso quotidiano e cataloghi

Prima priorita delle nuove funzioni: preferiti/preset FM/DAB/Web, coda musicale
modificabile ed editor del catalogo Web. Modelli e persistenza nel backend,
interazioni nel frontend; separare dati personali locali e catalogo distribuito.
**Chiusura:** ordine/duplicati, sorgenti non disponibili, riavvio, migrazione e
rollback dei dati verificati; aggiornamento catalogo non cancella preferiti o
URL locali e mantiene l'ultima copia valida senza rete. Il trasporto remoto
si completa con S01/S02.

### F08 - Sveglie, multilingua e temi

Seconda priorita: sveglie affidabili, localizzazione e temi coerenti.
**Chiusura:** policy esplicite su ora invalida, fuso/cambio ora, sorgente assente,
volume, snooze e Stop; nessuna promessa di accensione da spento senza supporto
qualificato L01/L02. Test delle traduzioni, layout 1024x600, focus/contrasto e
persistenza. Lingue e temi iniziali saranno scelti prima dell'implementazione.

### F09 - Estensioni audio, Camera e DVD

Terza priorita, dopo le funzioni quotidiane: FM/DAB verso Bluetooth e Camera
oltre VGA; DVD dati/video dopo aver verificato lettore, decoder e risorse.
Galleria avanzata resta in F03. Bluetooth ricevente segue L05.
**Chiusura:** PCM T4B identificabile prima dell'invio BT; risoluzioni/formati
Camera realmente acquisiti e ripetibili, autofocus solo se dimostrato; DVD con
media controllati, lettura/playback, eject/cancel, audio/video e carico misurati.
Funzioni desiderate, non compatibilita gia attestata. Masterizzazione non e
implicita nella richiesta DVD e resta da definire separatamente.

### F10 - Completamento multimediale e priorita di rilascio

Browser/YouTube F06 viene dopo stabilita e funzioni locali, per dipendenze
esterne e budget di risorse. Tutte le funzioni F07-F09 e Browser/YouTube sono
obiettivi di prodotto; non sono escluse dal backlog come nella vecchia v1.
Non sono pero tutte automaticamente bloccanti per la prima release commerciale:
il perimetro effettivo si fissa con evidenze di fattibilita e qualifica in P01.
Nessuna feature incompleta viene mostrata come funzionante per aumentare il
numero delle funzioni. Le dipendenze OS si verificano prima di L04, anche quando
l'interfaccia applicativa viene realizzata dopo.

### U30 - Design e interazione coerenti

Home e touch scroll7 sono confermati; tema e componenti LVGL dell'app,
verificati nel simulatore 1024x600, sono il riferimento visivo mantenuto. Le pagine Camera/Microfono e i nuovi stati di errore
richiedono la stessa cura, senza introdurre logica hardware nelle viste.

**Lavoro/offline:** componenti coesi, navigazione e feedback uniformi,
confronto schermata per schermata a 1024x600, nessun testo troncato o controllo
inaccessibile. Conservare focus distinto da ascolto e assenza di autoplay.
**Chiusura:** simulatore e confronto visivo, poi RGB565/touch reali e approvazione
visiva dell'utente; non basta compilare. [Criteri](linux-6.18/application.md#u30-polishing-ui-del-prototipo-v1).

### U29 - Qualifica integrata dopo il refactoring

U26/U28a/U27 e gli ascolti precedenti dimostrano che i percorsi sono possibili;
non certificano tutte le combinazioni nella nuova release. La qualifica
integrata deve usare la stessa variante e identificare sempre l'unita.

**Prerequisiti:** R07 chiuso; parti offline delle funzioni incluse e U30 pronte,
profilo sistema identificato e copertura dichiarata. U29 puo qualificare un
incremento intermedio; non sostituisce L04 o P01 e non esclude piu batteria,
energia e servizi remoti dal percorso di prodotto.
**Chiusura live futura:** preflight/recupero, boot, transizioni ripetute,
errori/Stop, persistenza, update/rollback e arresto con hash, mount e cleanup
osservabili. Bug Camera, DAB e microSD restano gate espliciti; una funzione
bloccata non va conteggiata come completata. Nessuna nuova connessione in questa fase.

## Server e app: servizi connessi

### V2.1 - SSH e trasferimento sulla LAN

L'aggiornamento seriale con verifica hash e rollback ha gia funzionato;
SSH serve a ridurre il costo operativo del trasferimento, preservando la
seriale e il rescue come percorsi indipendenti. Feature pianificata, non implementata.

**Lavoro:** server ARM verificabile, autenticazione con chiavi, identita host
persistente, IP visibile e privilegi/revoca definiti; preparazione offline
dopo R05/R07. **Chiusura:** test autenticazione e trasferimento interrotto,
poi misura LAN senza installazione implicita; accesso esterno solo tramite VPN.

### V2.2 - Aggiornamenti di rete verificati e recuperabili

Il launcher corrente offre staging/scambio/rollback; il gestore release host
non e qualificato nel boot ARM. Il trasporto remoto non deve aggirare
identita, spazio, compatibilita dati o recupero.

**Lavoro:** aggiornamento della sola app; disponibilita/versione visibile in
Impostazioni e installazione scelta dall'utente. Download HTTPS, manifesto
firmato, compatibilita con OS fisso e dati, controllo spazio, staging separato
dall'attivazione e recupero da interruzione. Nessun aggiornamento OS ordinario.
**Chiusura:** fault injection, installazione interrotta, rifiuto payload errato,
rollback manuale alla versione compatibile precedente e qualifica target.
Conservare recupero indipendente e rollback scroll7/ponte dove applicabile,
non v15 originale sulla geometria nuova. Il rollback automatico per errori
funzionali non e un requisito concordato; evitare comunque installazioni parziali.

### S01 - Contratti remoti e server minimo

Definire i contratti remoti in S01/S03, dopo la diagnostica locale R06;
implementare il server dopo la fase app. Python
per server, Cloudflare per DNS/dominio, Hetzner per VPS e DB, GitHub Actions
per CI/CD. Framework, motore DB e provisioning restano da scegliere.
**Lavoro:** API versionate per manifesti app, cataloghi/dati e telemetria;
compatibilita client, limiti richieste, autenticazione del dispositivo dove
necessaria senza account utente, gestione chiavi e separazione staging/produzione.
**Chiusura:** contratti provati con client simulato e app, timeout/errori senza
bloccare la UI; server assente non compromette le funzioni locali. Niente
account, associazione personale, controllo da app esterna o pannello flotta
come requisiti impliciti.

### S02 - Distribuzione e dati durante l'uso

**Lavoro:** pipeline riproducibile, test in staging, promozione di artefatti
identificati e distribuzione graduale dopo i test. Cataloghi/dati aggiornati
durante normale uso connesso senza richiedere un update app; cache, versioni,
validazione e sostituzione atomica separati da preferenze e contenuti locali.
**Chiusura:** server indisponibile, download troncato, schema incompatibile e
ritorno alla copia valida; nessuna perdita di personalizzazioni. Pubblicazione
sospendibile su errori segnalati, rollback app manuale e dati retrocompatibili.

### S03 - Salute, crash, prestazioni e poche statistiche

**Lavoro:** diagnostica obbligatoria di prodotto, eventi crash/errori e misure
prestazionali; poche statistiche aggregate sulle funzioni usate. Definire schema,
identita tecnica minima, impostazioni di invio, retention e budget prima di
abilitare la raccolta. Nessuna profilazione personale richiesta.
**Chiusura:** code e retry limitati, invio differito e perdita rete senza impatto
sulla radio, log privi di segreti e contenuti privati, test di rotazione e limiti
storage/banda. Non raccogliere foto, registrazioni o cronologie dettagliate di
ascolto/navigazione. La telemetria non rende il server necessario all'uso locale.

## Qualifica di produzione

### P01 - Release del prodotto

**Prerequisiti:** R07 e L04 chiusi, U29/U30 superati per il perimetro dichiarato,
V2.2 e S01-S03 qualificati. L05 ed estensioni multimediali possono restare aperte
solo con una decisione esplicita sul perimetro di rilascio, non con una falsa
promozione. I risultati delle vecchie unita non certificano la nuova release.
**Chiusura:** stessa release identificata nelle prove di avvio, uso prolungato,
transizioni, perdita rete, spazio esaurito, interruzione alimentazione e update,
rollback manuale, recupero e arresto. Budget di latenza, memoria, CPU, scritture,
consumi e stabilita ricavati da misure target, poi usati come soglie di regressione.
Nessuna scadenza arbitraria o numero di test sostituisce queste evidenze.

## Perimetro e limiti

Golden baseline: CONFIG_COMPAT_32BIT_TIME, UART5 PIO 115200 8N1, TinyALSA
SYNC_PTR, Reset/Ready/versione con attese reali, FM Search Forward, T4B 2,
speaker raw 16/16 per nuovi ascolti, INB1/INB2 e power/fault/unmute con cleanup
inverso. Cambiare architettura non autorizza a reinterpretarla.

Preferiti/preset, sveglie, coda, editor/catalogo aggiornabile, multilingua,
temi, galleria avanzata, Bluetooth ricevente, FM/DAB verso Bluetooth, Camera
oltre VGA, DVD e Browser/YouTube sono obiettivi ordinati nelle milestone sopra.
Capacita non dimostrate restano condizionate alla fattibilita. Ethernet fisica
assente e jack sense non dimostrato non diventano feature tramite refactoring.
Hardware invariato; eventuali impossibilita richiedono una decisione esplicita.

Stato operativo, hash e procedure restano in [sistema/UI](linux-6.18/application.md);
questa roadmap conserva priorita e criteri, non duplica la cronologia dei bundle.
