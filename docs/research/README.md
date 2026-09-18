# Radio4G ricerca operativa

## Stato corrente

La radio puo avviare Linux 6.18 interamente in RAM. Console, timer, GPIO di board, codec MAX98089, amplificatore, speaker interni, percorso FM e Wi-Fi/rete sono stati verificati live e ripetuti da cold boot.

La baseline da proteggere e:

```text
antenna -> Keystone T4B -> MAX98089 -> TPA3116D2 -> speaker L/R
```

La ricerca FM ha prodotto 78 risultati unici fra 87,6 e 107,4 MHz; RDS e stato verificato sulla stessa sintonia a 87,6 MHz. Il DAB e stato comandato e scansionato correttamente ma non ha ricevuto servizi freschi: ricezione e audio DAB restano non collaudati, senza ridurre la validita della catena FM/audio.

## Percorso di lettura

1. [Baseline hardware](hardware-baseline.md): schemi, BOM, connessioni e contraddizioni.
2. [Bring-up Linux](linux-bringup.md): boot, firmware, DTB e metodo RAM.
3. [Stato periferiche](peripheral-status.md): unica matrice di avanzamento.
4. [Roadmap prototipo](prototype-roadmap.md): ordine delle prossime integrazioni.
5. [Linux 6.18 RAM](ram-test-6.18/README.md): riproduzione delle baseline FM/audio e Wi-Fi/rete.
6. [Golden baseline FM e speaker](ram-test-6.18/audio-fm-validated.md): procedura operativa completa.
7. [Stato DAB](ram-test-6.18/dab-status.md): limite corrente e gate di ripresa.

## Autorita delle fonti

In ordine di ruolo:

- `hardware/`: progetto elettrico, popolazione prevista, fabbricazione e meccanica;
- `firmware/`: software originale, immagini, DTB, artefatti RAM e prove locali escluse da Git;
- `firmware/evidence/serial/`: sessioni live selezionate e manifesto SHA-256;
- questi documenti: sintesi corrente, con fatti, limiti e contraddizioni;
- osservazioni dell'utente: comportamento reale, mantenuto distinto dai transcript mancanti;
- sorgenti pubbliche/vendor: protocollo o comportamento del componente, non identita della radio.

Uno schema prova il progetto, una BOM la popolazione prevista, una fotografia l'unita osservata, un DTB una descrizione software e una cattura live soltanto il percorso realmente esercitato. Le divergenze restano esplicite.

## Regole di lavoro

- Partire dai risultati gia dimostrati e non ripetere troubleshooting superato.
- Usare ram6b come baseline di prova, non come scelta automatica dello stack finale.
- Una modifica circoscritta e una periferica per volta.
- Preferire boot RAM e azioni reversibili; niente flash, `saveenv` o scrittura eMMC senza richiesta esplicita.
- Aggiornare questi cinque documenti e i tre documenti RAM; non creare nuovi diari o handoff datati.
- Conservare log, build, firmware e materiale riservato sotto `firmware/`, escluso da Git.
- Promuovere una funzione a verificata soltanto dopo test live ripetibile e cleanup controllato.

## Provenienza

Il materiale originale deriva dall'archivio `Radio 4G-20260901T132304Z-1-003.zip`, SHA-256 `B2370C3910B7B5C4B27746710F6878568230D27BA168E2400EBD235634133B06`. Il catalogo storico dei checksum resta in `docs/original-dvd-checksum.pdf`.
