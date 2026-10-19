# Stato delle periferiche

Risultati delle prove gia svolte, non una nuova verifica della radio.
**Verificato** vale per il percorso indicato; test PC, probe e inclusione
in un bundle non promuovono una funzione. I dettagli tecnici e le catture
sono nei documenti di modulo collegati sotto.

Il simulatore PC e accessibile da Windows tramite Task VS Code/WSL:
[avvio e test](../../tools/prototype-ui/README.md#comandi-principali).
La disponibilita del launcher non aggiunge qualifiche live alla matrice.
L'ambiente editor WSL dispone di profili C/C++ host/ARM; anche questi sono
strumenti offline e non cambiano i risultati delle periferiche.

**Unita corrente dal 15 ottobre 2026:** CID eMMC
`150100384753443452137d1358903400`. Linux 6.18/v15 e Home avviano
automaticamente da p10; l'utente ha confermato il display. Anteprima Camera
funziona, ma scatto e registrazione Microfono sono bloccati dalla verifica
dell'archivio p4: nessun nuovo file osservato. I risultati v14/v15 di foto
e WAV nelle tabelle seguenti appartengono alla radio precedente. Identita,
stato e prossimo test della nuova unita sono in
[sistema/UI](ram-test-6.18/prototype_ui.md#nuova-radio-in-uso-dal-15-ottobre-2026).

**Bundle finale `p4-dfda89df0e10fa3c` sulla nuova radio, 18 ottobre:**
trasferito, verificato e installato transazionalmente su p10; boot temporaneo
e Home riusciti. FM, Web radio, microSD e Web->Bluetooth udibili secondo
l'utente. Browser si chiude dopo `Caricamento interrotto` (timeout CDP,
nessun OOM/PID limit); DAB mostra errore; CD audio non legge TOC ed eject
fallisce. Dopo microSD, salvataggio preferenze fallisce e ritenta ogni 2 s
con remount p10 RW/RO: bundle non qualificato, UI fermata e radio arrestata
in stato sicuro. Fix del limite `music_tab` preparato solo offline. Camera e
Microfono non provati su p4; rollback v15 effettivo osservato nel POR del
19 ottobre.
[Comandi, misure e limiti](ram-test-6.18/prototype_ui.md#bundle-integrato-finale-offline).

Candidata integrata r7 `p4-f18f3d3cd80c5b95` (`v1-wifi-r7`),
continuazione offline della r6 con sicurezza Wi-Fi estesa; nomi Bluetooth/Wi-Fi leggibili e NTP
automatico su uplink Wi-Fi/LTE, con retry e rinnovo. R5 conservata.
Include i fix gia verificati offline:
identita p4 coerente, stato Bluetooth, bias FM/DAB e cleanup aggiornati.
Non installata; nessun nuovo risultato live. [Verifiche e gate](ram-test-6.18/prototype_ui.md#candidata-integrata-v1-per-la-nuova-radio).
Include fix Microfono da temporanei residui, selezione Wi-Fi a modem spento,
avvio PPP con ownership atomica e diagnostica volatile senza segreti.
52/52 CTest, configurazioni Wi-Fi/importatore ARM e riproduzione del bundle verificati;
nessuna nuova qualifica live. Le precedenti r4/r5/r6 restano conservate.

**Repair5, solo offline:** fix preferenze microSD, attesa scanner per DAB,
riapertura CD per Eject e diagnostica Browser/CD. Nessuna nuova qualifica
hardware. Il precedente bundle resta installato; v15 resta il boot salvato.
Rollback/POR e capacita p10 sono i primi gate; [piano revisionabile](ram-test-6.18/prototype_ui.md#bundle-integrato-repair5-offline).

**YouTube6/scroll7, solo offline:** successore di repair5 con runtime/kernel invariati,
frame adattivi, recupero timeout e barra laterale al posto di Su/Giu. Test PC e bundle riprodotto; YouTube 144/240p
resta da collaudare sulla radio. [Hash e gate](ram-test-6.18/prototype_ui.md#youtube6-con-barra-laterale-scroll7-offline).

## Sistema, display e controlli

**Storage/release, 19 ottobre:** la nuova radio ha ora p10 ext4 da 2 GiB
e p4 ext4 ricreata da 3616 MiB, con UUID conservati. Dopo due POR il boot
ponte `p4-497eb99b5e6c3249` ha montato entrambi i volumi RO e avviato
UI/Camera; i file di prova su p10/p4 conservano gli SHA dopo spegnimento.
P10 ha 1605487 KiB liberi, p4 3369400 KiB; `tainted=0`. Boot areas, p6
e partizioni non coinvolte hanno SHA invariati. I contenuti p4 precedenti
sono stati sacrificati con l'autorizzazione dell'utente, senza backup esterni;
l'inversa puo ricreare la geometria ma non i dati non esportati. Il rescue
RAM indipendente da p10 e stato provato anche dopo il resize: boot senza
mount eMMC, CID/geometria/UUID corretti, `e2fsck -fn` p4/p10 puliti.
Qualifica funzionale Camera/Microfono ancora aperta. Gestore release con
14 test host, non integrato nel boot ARM.
[Piano e limiti](ram-test-6.18/prototype_ui.md#spazio-p10-e-gestore-delle-release-preparazione-offline).

SSH e aggiornamenti remoti sono una [feature pianificata per v2](prototype-roadmap.md#prototipo-v2-manutenzione-e-aggiornamenti-remoti):
non implementata, nessuna prova live e nessuna modifica al bundle v1 corrente.

| Periferica | Risultato live | Limite residuo |
| --- | --- | --- |
| Console J62/UART4 | U-Boot/Linux, `ttymxc3`, 115200 8N1 | Nessuno nel percorso provato |
| Boot RAM | YMODEM, CRC, Linux/initramfs/DTB senza mount eMMC | Conservare il contratto RAM |
| eMMC U26/U28a | Vecchia radio: update/rollback app; nuova radio: p10 2 GiB, p4 3616 MiB, boot ponte e dati di prova riletti dopo POR; recupero RAM provato dopo resize | P6 non contiene rescue Linux; v15 originale richiede geometria precedente |
| Dati U27 | Preferenze/reti/bond integri dopo POR; Wi-Fi IP/DNS e reconnect Beats, Home silenziosa; dati assenti/corrotti e rollback U25 | Password errata, Dimentica e fault eMMC non indotti live; Italia fissa v1 |
| Display LVDS | 1024x600 RGB565 e barre stabili da POR | Altri profili non qualificati |
| Backlight/U23 | Quattro livelli percepibili; timeout conserva FM, standby sicuro, primo touch consumato e wake senza autoplay | Zero resta acceso al minimo; Web/CD/BT non riascoltati su U23 |
| Touch | `edt_ft5x06`, I2C3 0x38, bordi/cinque punti, LVGL bersagli/liste/scroll | Carico integrato rete/audio da qualificare |
| Manopole | Due rotary-encoder nei due versi; volume speaker FM/CD verificato | Copertura completa di tutte le pagine/sorgenti |
| Power/mute | KEY_POWER/KEY_MUTE, press/release; volume/mute FM dalla UI | Arresto in tutte le combinazioni sorgente/servizi |
| LED | PCA9685 I2C3 0x60, canale 0 ed entrambi gli anelli, ripristino OE/registri | Altri canali/colori |
| Arresto U24 | Pressione lunga durante FM, cleanup, sync, p10 smontata e halt; autoboot persistente | Poweroff elettrico non disponibile secondo kernel; Web/CD/BT e fault aperti; un POR con errore PMIC |

Riferimenti: [sistema/UI e recupero](ram-test-6.18/prototype_ui.md),
[display e controlli](ram-test-6.18/display-touch-controls-validated.md),
[baseline RAM](ram-test-6.18/README.md).

## Audio e sorgenti

| Periferica/funzione | Risultato live | Limite residuo |
| --- | --- | --- |
| MAX98089 | ALSA playback/capture 48 kHz, mixer speaker e cuffie | Solo route provate; cleanup bias microfono dopo FM/DAB aperto |
| TPA3116D2 | Power/fault/unmute, ascolto e cleanup inverso | Potenza/distorsione strumentale |
| Speaker interni | Toni e FM, CD/Web/DAB nei rispettivi gate | Separazione stereo con sorgente adatta |
| Speaker esterni | RL2/J34 sinistro e RL1/J33 destro separati | Coppie UI non automaticamente qualificate |
| Cuffie cablate | Scale L/R e T4B INB1/INB2 udibile | Jack automatico bloccato: JACK_SENSE_OLD separato dal codec; transizione da verificare sulla nuova unita |
| Microfoni | J18/EXTMIC, J19/MIC2 e duale nella UI RAM r4; v15 p4: WAV precedente riaperto dopo POR, nuovo WAV con sidecar SHA-256 e playback confermato | Lati fisici ignoti; bias dopo FM/DAB da ricontrollare; nuovo WAV non riaperto dopo POR, quote limite e fault volume/identita aperti |
| FM U10-U12 | Sintonia, Search nei due versi U11, catalogo ordinato, volume/mute/Stop e POR U12 | Retry RDS e strength raw implementati offline; SNR non disponibile; Search non riesercitata dopo U11 |
| RDS | Baseline same-tune 87,6 MHz; fallback UI U12 alla frequenza senza nomi inventati | Nessun nome positivo UI nelle 46 misure U12; seconda stazione e freschezza buffer aperte |
| DAB | Sulla radio precedente: Radio1 udibile e 57 servizi ricevuti; sulla nuova con bundle finale: `Errore DAB` | Nessun ascolto DAB qualificato sulla nuova; niente ClearDB; isolare startup/servizio prima di una nuova release |
| Catalogo Web U14 | 1617 voci Italia/2 Roma, selezione, scroll e stati assente/vuoto/invalido | Roma non esaustiva; elenco non garantisce stream funzionanti |
| Web U15 | Speaker: MP3 HTTP/HTTPS, AAC-LC, HE-AAC v1/v2, HLS; volume/mute/Stop, errori URL/TLS e perdita rete | HE-AAC con campioni finiti; singolo HLS intermittente; in taglio rete cleanup Wi-Fi non confermato, audio sicuro |
| Browser r8 | Nuova radio: Home e google.com visibili, YouTube fallito senza video/audio qualificati; timeout CDP e cleanup senza orfani nel bundle p4-dfda89df0e10fa3c | YouTube6 successore offline: nessuna qualifica YouTube ARM. Prima completare resize e build compatibile, poi pipe/local e clip controllata in una sessione successiva. [Piano](ram-test-6.18/prototype_ui.md#youtube6-con-barra-laterale-scroll7-offline) |
| CD U16/U17 | Percorso precedente collaudato; sulla nuova radio con CD audio inserito: nessun TOC ed eject fallito | `CD_STATE state=7`, `CD_EJECT ok=0 errno=0`; prova discriminante dal prossimo boot |
| Web/CD->BT U22 | Beats Fit Pro: ascolto, volume/mute/Stop, perdita senza fallback e ripresa; Web anche con link durante Play | Switch CD speaker->BT durante Play non osservato; latenza/errori persistenti aperti; FM->BT richiede PCM T4B |

Riferimenti: [audio/FM/microfoni](ram-test-6.18/audio-fm-validated.md),
[DAB](ram-test-6.18/dab-status.md), [matrice audio UI](ram-test-6.18/prototype_ui.md#matrice-audio).
Le riprese FM e CD da 180 s con manopola destra sono verificate separatamente;
la candidata integrata `ram11l-video-knob` attende ancora il proprio cold boot.

## Rete, storage e camera

**Bluetooth:** segnalazione di intermittenze audio chiusa il 15 ottobre 2026
sulla conferma dell'utente: ultimo ascolto fluido. Resta aperto il testo di
stato nelle Impostazioni non aggiornato con cuffie connesse.
[Dettagli e verifica](ram-test-6.18/bluetooth-status.md#bug-attuali-segnalati).
Nessuna nuova misura in questa sessione; la conferma non estende la qualifica
alle coppie FM/DAB->BT, il cui routing resta da verificare.

| Periferica | Risultato live | Limite residuo |
| --- | --- | --- |
| Wi-Fi WL1837 | SDIO/wl18xx, WPA2/DHCP/DNS/IP/HTTP; UI U13; salvataggio e autoconnect U27 | R7 Personal/Enterprise/Open/OWE/legacy costruita e verificata offline; nuovi metodi, RF/throughput e POR da collaudare. Captive portal esclusi. [Bundle e gate](ram-test-6.18/wifi-network-validated.md#candidata-r7-costruita-offline) |
| Bluetooth/BLE | UART3 PIO RTS/CTS 3 Mbit/s, HCI BR/EDR+LE; ram13q A2DP stereo, reconnect, Wi-Fi simultaneo e regressione FM | Solo A2DP Source/Beats Fit Pro; altri profili e RF non qualificati |
| Pairing UI U21 | Discovery, pairing, link, disconnessione/reconnect, perdita, Dimentica e nuova associazione | Cancel/rifiuto durante Pair, secondo bond e helper indisponibile; POR/bond qualificati separatamente in U27 |
| microSD J7 | Nuova radio/bundle finale: exFAT RO, 54 file indicizzati, WAV PCM 48 kHz udibile, Stop con cleanup sicuro | `music_tab=4` fa fallire il salvataggio preferenze e ripete remount p10; fix offline preparato, bundle non qualificato |
| Indice/WAV/MP3 U18-U20 | Nessun gate live chiuso; implementazione PC/ARM-QEMU e codice incluso nelle app successive | Prima enumerare reader nel persistente, poi mount RO, indice, ascolto WAV/MP3, controlli e rimozione |
| Lettore J8 | Initio 13fd:1140, MATSHITA UJ-85JS FWR7, `/dev/sr0`; CD-DA, eject/reinserimento, WAV PC e speaker | DVD dati/video e masterizzazione non qualificati |
| Camera OV5640 | HREF CSI corretto; v15 da POR: anteprima, tre nuovi record p4 (27/28 scena, 29 barre), hash e apertura galleria; un solo bind e finish sicuro | Audit `CSI_SENS_CONF` assente, valore finale dopo `set_dest` non attestato; scansione 29 record dopo POR, apertura visiva nuova foto ancora aperta |
| p4 dati | Identita/ext4 clean, 26 foto originali conservate su p10 e copiate su p4; v15 attivata, 29 foto valide e due WAV p4, sidecar corretti | Nuovo WAV e nuova foto da riaprire visivamente dopo POR; quote, errori volume/identita e rollback v15->v14 non provati |

Riferimenti: [Wi-Fi](ram-test-6.18/wifi-network-validated.md),
[Bluetooth](ram-test-6.18/bluetooth-status.md), [storage/media](ram-test-6.18/storage-media-status.md),
[Camera](ram-test-6.18/camera-status.md).

## Ora, alimentazione e periferiche residue

| Periferica | Risultato | Limite residuo |
| --- | --- | --- |
| RTC PCF85063 | I2C0 0x51, hctosys valido e rifiuto power-loss; RTC/Linux concordi a radio accesa su batteria | Retention a radio davvero spenta non verificata; fallisce POR/WDOG senza batteria |
| Ora/diagnostica U25 | Salva e rilettura, Italia/UTC coerenti, NTP richiesto dall'utente, HTTPS/Web e FM | SNTP non autenticato; titolo finale non rivisto live; recupero dopo esaurimento batteria da qualificare |
| INA226 | Letture 3,2825 V e 5,0125 V | Accuratezza da confrontare con multimetro |
| LTC2944 | Progetto/bus/indirizzo documentati | Scaling, sense resistor e letture live; integrazione batteria rinviata esplicitamente |
| Telit LE910-EU V2 | Servizio/UI v1 SIM/APN/PPP, esclusione Wi-Fi/LTE e cleanup implementati offline | Identita/power/SIM, rete e dati instradati su ppp0, cleanup e regressioni ancora da provare |
| Ethernet | MAC presente, porta/MagJack assenti | Eventuale adattatore USB non qualificato |

Riferimenti: [ora e arresto](ram-test-6.18/prototype_ui.md#display-standby-ora-e-arresto),
[LTE](ram-test-6.18/cellular-status.md), [hardware](hardware-baseline.md).
Il prossimo lavoro e nella [roadmap](prototype-roadmap.md); U26/U28a non e
piu una milestone futura. Nessun nuovo risultato hardware e attribuito
alla sola riorganizzazione documentale.
