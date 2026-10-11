# Radio4G ricerca operativa

## Stato corrente

La radio puo avviare Linux 6.18 interamente in RAM. Sono verificati live
console, timer, GPIO di board, audio/FM, Wi-Fi/rete, il Modulo 3
display/touch/controlli, i percorsi fondamentali del Modulo 4 e il percorso
Bluetooth A2DP Source del Modulo 5, collaudato con ram13q.

Per il Modulo 6, la camera J56 e stata identificata live come OV5640 e il graph
DVP/CSI0 ha prodotto completamenti DMA. Ram19 da POR ha esportato con hash
corretto e aperto sul PC sia la scena sia le barre colore interne OV5640, ma
entrambi i frame sono uniformi grigi: scena 125..129, pattern soltanto 128.
Ram20 da POR ha confermato `503d=84` durante il pattern, ma il raw resta
tutto 128; la scena ha tutti i quartetti UYVY identici. Ram21 ha provato live
il passthrough CSI: graph e DMA funzionano, ma le barre restano uniformi e U
e sempre zero. Ram22 ha completato sei catture nello stesso bind: PCLK invertito
non cambia il raw, tre opzioni di ordine DVP cambiano solo il byte uniforme
(`80`, `20` o `00`), senza produrre barre. Ram24 da nuovo POR ha mostrato
una scena riconoscibile e barre corrette con HREF invertito solo al CSI;
normale e ripristinato restano grigi. Sei raw e hash target/host sono integri;
cleanup con rail senza consumer, eMMC non montata e `tainted=0`. La candidata
fissa C1/C2 r8 ha poi prodotto foto valide; r12 ha verificato anteprima e
portato l'archivio persistente a 26 foto. R13 ha trovato Camera bloccata e
Bluetooth disponibile solo dopo start manuale. R15 ha qualificato BlueALSA
in autoboot e identificato il timeout durante il setup Camera; r16 da POR
ha prodotto tre primi frame, anteprima e verso confermati, galleria intatta
e cleanup sicuro. Gli scatti sono rifiutati dalla quota quasi piena;
restano da velocizzare anteprima e scatto, ampliare i comandi galleria e
rivedere in seguito lo spazio allocato, preservando le foto;
[stato e prove](ram-test-6.18/camera-status.md#r15-live-e-correzione-r16).
Il fan-out del die resta ignoto; ram23 con testgen CSI non e stata avviata.

La baseline da proteggere e:

```text
antenna -> Keystone T4B -> MAX98089 -> TPA3116D2 -> speaker L/R
```

La ricerca FM ha prodotto 78 risultati unici fra 87,6 e 107,4 MHz; RDS e stato verificato sulla stessa sintonia a 87,6 MHz. Il DAB ha ricevuto tre servizi freschi nella prova precedente, con ascolto speaker dell'indice 0 confermato dall'utente. Nel nuovo luogo la r9 ha trovato 57 servizi freschi e letto nomi/multiplex; ascolto Radio1, volume, mute/unmute e Stop dalla UI, oltre a FM 98,7 MHz, confermati con alimentatore. La app persistente e stata aggiornata: Radio1 DAB e FM 94,2 MHz sono state ascoltate dopo installazione, con cleanup e stop/start verificati. 4 RADIO non ha audio riconoscibile; le frequenze per servizio non sono affidabili e il POR dopo installazione resta da provare. [Dettagli](ram-test-6.18/dab-status.md).

Il 29 settembre 2026 sono stati registrati 180 s di CD audio e 180 s di FM
a 87,9 MHz dagli speaker interni. La manopola destra ha regolato il volume
nei due versi durante entrambe le sorgenti. La candidata RAM integrata attende
un proprio cold boot; dettagli e limiti sono nei documenti dei moduli.

## Base persistente e prossimo lavoro

**U26 -> U28a completate**: Linux 6.18 e UI si avviano automaticamente
da eMMC p10; app aggiornabile separatamente via seriale con hash e rollback.
Bootloader e p6 rescue sono conservati. [Layout e recupero](ram-test-6.18/prototype_ui.md#prossima-milestone-linux-su-emmc-e-aggiornamento-separato-dellapp).
U10 FM/audio e U11 FM v1 sono collaudate dalla UI; U13 Wi-Fi dalla UI e
chiusa per v1 dopo connessione WPA2/IP/DNS e cold boot da POR. RDS UI resta
limitato, e la persistenza delle reti appartiene a U27.
Le evidenze RAM restano invariate. U21 pairing e U22 Web/CD verso Beats Fit Pro
sono state collaudate dalla UI, con i limiti di errore e delle coppie audio
registrati nel piano operativo. **U23 e conclusa live**: slider luminosita a
quattro livelli effettivi, timeout che conserva l'ascolto FM, standby sicuro
e wake in Home senza autoplay. **U24** ha verificato su FM la pressione
lunga, cleanup, sync, smontaggio p10 e halt Linux; il kernel riferisce
`Power off not available: System halted instead`, senza prova di spegnimento
elettrico. Il boot U24 e persistente da POR, con app r4
`0767e48e23e8e1682a0c73ec0a059d8b77cfc415f12af32a56f9ae03fc8d5ac3`,
Home senza autoplay, p10 `ro` e `tainted=0`. Web/CD/BT durante pressione
lunga, fault live e retention RTC a radio spenta restano aperti; U27
persistenza preferenze resta separata.

U16/U17 CD sono concluse per v1. Il **bundle separato U18-U20 resta non
collaudato sulla radio**. Il binario U24 installato ne incorpora le funzioni,
senza promuoverne i gate: indice microSD, player WAV e decoder MP3 mantengono
tre gate live aperti. Il primo controllo alla ripresa e l'enumerazione del
reader USB2244 nel sistema persistente; seguono prove funzionali e
regressioni. [Artefatto, limiti e collaudo](ram-test-6.18/prototype_ui.md#u18-u19-e-u20-bundle-microsd-candidata-offline).

## Percorso di lettura

1. [Baseline hardware](hardware-baseline.md): schemi, BOM, connessioni e contraddizioni.
2. [Bring-up Linux](linux-bringup.md): boot, firmware, DTB e metodo RAM.
3. [Stato periferiche](peripheral-status.md): unica matrice di avanzamento.
4. [Roadmap prototipo](prototype-roadmap.md): ordine delle prossime integrazioni.
5. [Linux 6.18 RAM](ram-test-6.18/README.md): indice e contratto comune delle baseline.

Documenti operativi per modulo:

- [Audio, FM e speaker](ram-test-6.18/audio-fm-validated.md)
- [Wi-Fi e rete](ram-test-6.18/wifi-network-validated.md)
- [Display, touch e controlli](ram-test-6.18/display-touch-controls-validated.md)
- [Storage e media](ram-test-6.18/storage-media-status.md)
- [Bluetooth](ram-test-6.18/bluetooth-status.md)
- [Camera](ram-test-6.18/camera-status.md)
- [Cellulare LTE](ram-test-6.18/cellular-status.md)
- [DAB](ram-test-6.18/dab-status.md)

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
- Usare una modifica circoscritta per periferiche isolate; per moduli interdipendenti preparare offline una patch integrata con stati sicuri e diagnostica separabile.
- Preferire boot RAM e azioni reversibili; niente flash, `saveenv` o scrittura eMMC senza richiesta esplicita.
- Aggiornare la matrice, la roadmap e il documento del modulo; non creare diari o handoff datati.
- Conservare log, build, firmware e materiale riservato sotto `firmware/`, escluso da Git.
- Promuovere una funzione a verificata soltanto dopo test live ripetibile e cleanup controllato.

## Provenienza

Il materiale originale deriva dall'archivio `Radio 4G-20260901T132304Z-1-003.zip`, SHA-256 `B2370C3910B7B5C4B27746710F6878568230D27BA168E2400EBD235634133B06`. Il catalogo storico dei checksum resta in `docs/original-dvd-checksum.pdf`.
