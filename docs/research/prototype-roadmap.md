# Verso il prototipo v1

## Direzione e stato corrente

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
[Artefatti, fix ed evidenze](ram-test-6.18/prototype_ui.md#consolidamento9-offline).

U26/U28a e U27 sono risultati acquisiti nei percorsi documentati, non
milestone da ripetere come installazione iniziale. La [matrice periferiche](peripheral-status.md)
distingue vecchia radio, nuova radio e copertura delle singole release.
Questa roadmap pianifica lavoro: non promuove feature e non autorizza
connessioni, POR, scritture eMMC, modifiche U-Boot o hardware.

## Metodo e ordine delle milestone

Tutte le milestone sotto sono **aperte/pianificate**, salvo le baseline
citate come contesto. R01-R07 costituiscono il percorso obbligatorio offline;
i test di R06 accompagnano ogni migrazione, non arrivano solo alla fine.
Le feature F01-F06 si preparano offline sui nuovi contratti; U29 e la parte
hardware di U30 vengono dopo il gate R07 e una successiva fase live concordata.
V2 ed esplorazioni restano successive e non bloccano il refactoring v1.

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
[sistema/UI](ram-test-6.18/prototype_ui.md#r01-contratti-confini-e-baseline-offline).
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

**In corso solo offline:** introdotto il contratto iniziale del coordinatore
(`application/coordinator.[ch]`) con code limitate, generation, snapshot per
valore e priorita Stop/cancel/shutdown. Un passo applicativo condiviso
da Linux e simulatore gestisce polling player, controlli e sospensione
dell'arbitro. Il runner asincrono usa gia la coda per luminosita e ora Linux;
la porta audio Linux serializza i backend su worker e consegna eventi al player;
Browser isola processo/socket e conserva l'ACK dopo il refresh LVGL; rete
Wi-Fi/LTE usa un runner seriale e pubblica snapshot copiati. Camera espone
status/pixel copiati e callback di intenzione, senza client nella vista;
la pagina Display mostra lo stato reale del salvataggio preferenze.
Suite host e build ARM superate; policy player/scanner, Microfono, writer e
parte del coordinamento Camera/Browser/rete restano distribuite. CD/microSD,
Microfono e Bluetooth espongono ancora porte o stato operativo alla UI.
I gate di chiusura R03 sotto restano aperti.

Home/touch, encoder, volume, standby e risveglio senza autoplay sono gia
stati provati. Il loro comportamento va conservato mentre si alleggerisce
`linux_main.c`, oggi responsabile anche di molte decisioni di sistema.

**Lavoro:** estrarre coordinamento e policy dal loop LVGL; comandi/eventi e
snapshot immutabili con generation, code limitate e stato desiderato distinto
da quello osservato. La UI presenta lo stato e invia intenzioni.
**Chiusura offline:** nessun I/O hardware/storage o join nel loop interattivo,
test del coordinamento senza display, controlli touch/encoder equivalenti,
stati di errore e salvataggio comprensibili senza consultare i log.

### R04 - Lifecycle, errori e arresto ordinato

U24 ha verificato arresto durante FM; scroll7 ha concluso con audio sicuro,
sync, smontaggio e halt. Queste prove non coprono ogni servizio o ioctl bloccato,
e halt non dimostra lo spegnimento elettrico.

**Lavoro:** esiti distinti per successo, errore con rilascio, rilascio incerto
e commit incerto; deadline, cancellazione, join/reaping e dipendenze di
shutdown comuni. Valutare isolamento in processi per operazioni non interrompibili.
**Chiusura offline:** fault/timeout in ogni fase, avvii parziali e Stop ripetuti
non lasciano proprietari software; nessun successo dichiarato dopo cleanup
incerto. Documentare le attese kernel non limitabili, senza inventare timeout efficaci.

### R05 - Persistenza e release con contratti comuni

U27 ha provato preferenze/reti/bond; sulla nuova unita foto e WAV scroll7
sono stati riletti dopo POR. I fix cache, worker preferenze e trap sync/RO
sono una base, non una dimostrazione di resistenza a guasti eMMC.

**Lavoro:** primitive comuni per identita, lock, spazio, temporanei, commit,
ritorno RO e recupero esplicito; policy di retry limitate e gestione versioni
future. Descrizione dichiarativa della release con componenti/hash, profilo
dispositivo, compatibilita dati e predecessore, riducendo sostituzioni testuali.
**Chiusura offline:** staging/attivazione/rollback e fault intermedi verificati,
due build/payload identici, nessuna perdita silenziosa o riscrittura di formati
ignoti. Conservare il launcher qualificato: il release manager host non e
promosso nel boot ARM. Nessuna migrazione dati o geometria implicita.

### R06 - Test delle transizioni e osservabilita

Il vecchio mock UART non riproduceva l'invalidazione dopo cancel; poteva
passare mentre il trasporto reale impediva Stop. I 60 test host e 12 test
transazionali del consolidamento sono una baseline, non copertura completa.

**Lavoro:** esercitare codice reale con trasporti simulati fedeli, clock
controllabile, fault injection e sequenze ripetute; test di concorrenza,
generation, pressione sulle code e perdita dei processi. Telemetria limitata,
correlata alle operazioni, senza credenziali o contenuti privati.
**Chiusura offline:** matrice FM/DAB/CD/Web/SD/Camera/Microfono/Browser con
avvio, cambio, cancel, errore e shutdown; assenza di thread/processi/lease
residui nei casi testati. Misure host/QEMU di latenza, memoria, CPU e scritture
con budget motivati; sanitizzatori dove compatibili, limiti target dichiarati.

### R07 - Revisione architetturale e gate di uscita offline

Scroll7 resta la baseline installata; consolidamento9 e solo un candidato.
Le prove della vecchia radio e il successo di singoli servizi non certificano
una release integrata ricostruita dopo il refactoring.

**Lavoro:** revisione completa dei confini R01-R06, dipendenze residue,
contratti e documentazione corrente; packaging riproducibile e recupero.
**Chiusura offline:** UI disaccoppiata, ownership unica, esiti coerenti,
regressioni delle baseline e transazioni superate, matrice delle feature con
limiti espliciti e candidato distinto. Nessun difetto critico di ownership,
corruzione dati o falsa conferma di cleanup noto e lasciato senza trattamento.
Solo dopo questo gate si prepara il piano live minimo, non un ritorno automatico alla radio.

## Milestone funzionali e completamento v1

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
[Riferimenti](ram-test-6.18/prototype_ui.md#fm-e-rds).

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
[Audio](ram-test-6.18/audio-fm-validated.md), [media](ram-test-6.18/storage-media-status.md),
[Bluetooth](ram-test-6.18/bluetooth-status.md).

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
[Camera](ram-test-6.18/camera-status.md), [Microfono](ram-test-6.18/audio-fm-validated.md#microfono).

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
[Wi-Fi](ram-test-6.18/wifi-network-validated.md), [LTE](ram-test-6.18/cellular-status.md).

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
**Chiusura del requisito v1:** guasti isolati e ritorno UI sicuro nei test.
La qualifica Browser resta separata: clip locale, navigazione/risultati/scroll,
poi YouTube 144/240p, audio/AV sync e risorse misurate sul target.
[Gate](ram-test-6.18/prototype_ui.md#youtube6-con-barra-laterale-scroll7-offline).

### U30 - Design e interazione coerenti

Home e touch scroll7 sono confermati; i wireframe approvati restano il
riferimento visivo. Le pagine Camera/Microfono e i nuovi stati di errore
richiedono la stessa cura, senza introdurre logica hardware nelle viste.

**Lavoro/offline:** componenti coesi, navigazione e feedback uniformi,
confronto schermata per schermata a 1024x600, nessun testo troncato o controllo
inaccessibile. Conservare focus distinto da ascolto e assenza di autoplay.
**Chiusura:** simulatore e confronto visivo, poi RGB565/touch reali e approvazione
visiva dell'utente; non basta compilare. [Criteri](ram-test-6.18/prototype_ui.md#u30-polishing-ui-del-prototipo-v1).

### U29 - Qualifica integrata dopo il refactoring

U26/U28a/U27 e gli ascolti precedenti dimostrano che i percorsi sono possibili;
non certificano tutte le combinazioni nella nuova release. La qualifica
integrata deve usare la stessa variante e identificare sempre l'unita.

**Prerequisiti:** R07 chiuso; parti offline F01-F04/U30 pronte e copertura
v1 dichiarata, senza assorbire F05, qualifica YouTube o V2 nel gate di base.
**Chiusura live futura:** preflight/recupero, boot, transizioni ripetute,
errori/Stop, persistenza, update/rollback e arresto con hash, mount e cleanup
osservabili. Bug Camera, DAB e microSD restano gate espliciti; una funzione
bloccata non va conteggiata come completata. Nessuna nuova connessione in questa fase.

## Prototipo v2: manutenzione e aggiornamenti remoti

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

**Lavoro:** download HTTPS, manifesto firmato, componenti riusabili per hash,
staging separato dall'attivazione, gestione interruzioni e controllo del boot.
**Chiusura:** fault injection e riproducibilita offline, poi qualifica target
dell'aggiornamento e rollback automatico prima di abilitarli; conservare
rollback compatibile scroll7/ponte, non v15 originale sulla geometria nuova.

## Perimetro e limiti

Golden baseline: CONFIG_COMPAT_32BIT_TIME, UART5 PIO 115200 8N1, TinyALSA
SYNC_PTR, Reset/Ready/versione con attese reali, FM Search Forward, T4B 2,
speaker raw 16/16 per nuovi ascolti, INB1/INB2 e power/fault/unmute con cleanup
inverso. Cambiare architettura non autorizza a reinterpretarla.

DVD dati/video, masterizzazione, Bluetooth ricevente, autofocus/5 MP,
sveglie, multilingua/temi, preferiti/preset/coda ed editor catalogo Web restano
**backlog da definire**, non milestone v1 implicitamente approvate. I documenti
li citano come limiti o possibilita: servono requisiti e fattibilita separati
prima di assegnare implementazione e criteri di qualifica. Ethernet fisica
assente e jack sense non dimostrato non diventano feature tramite refactoring.

Stato operativo, hash e procedure restano in [sistema/UI](ram-test-6.18/prototype_ui.md);
questa roadmap conserva priorita e criteri, non duplica la cronologia dei bundle.
