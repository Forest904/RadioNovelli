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
(`80`, `20` o `00`), senza produrre barre. La causa dei pixel invalidi resta ignota e manca
ancora una foto valida. Il cleanup ha lasciato modulo rimosso,
rail senza consumer, eMMC non montata e `tainted=0`.
Senza strumenti per i segnali J56, ram23 e pronta offline con un generatore
interno CSI a due colori per localizzare il guasto a monte o a valle del CSI.

La baseline da proteggere e:

```text
antenna -> Keystone T4B -> MAX98089 -> TPA3116D2 -> speaker L/R
```

La ricerca FM ha prodotto 78 risultati unici fra 87,6 e 107,4 MHz; RDS e stato verificato sulla stessa sintonia a 87,6 MHz. Il DAB e stato comandato e scansionato correttamente ma non ha ricevuto servizi freschi: ricezione e audio DAB restano non collaudati, senza ridurre la validita della catena FM/audio.

Il 29 settembre 2026 sono stati registrati 180 s di CD audio e 180 s di FM
a 87,9 MHz dagli speaker interni. La manopola destra ha regolato il volume
nei due versi durante entrambe le sorgenti. La candidata RAM integrata attende
un proprio cold boot; dettagli e limiti sono nei documenti dei moduli.

## Prossima implementazione

Prima di riprendere la UI: **U26 -> U28a**, identificazione del target e installazione
su eMMC di kernel, initramfs, DTB e userspace per le periferiche gia validate.
Linux e UI si avvieranno automaticamente. L'app deve essere persistente
e aggiornabile separatamente via seriale, senza ritrasmettere il sistema
a ogni sessione. La partizione app e sovrascrivibile senza backup su
richiesta; bootloader da conservare e configurazione di avvio modificabile. La fase non e ancora
eseguita; layout e recupero seguono il
[piano UI](ram-test-6.18/prototype_ui.md#prossima-milestone-linux-su-emmc-e-aggiornamento-separato-dellapp).
U10 resta aperta e riprende dopo questa base; le evidenze RAM restano invariate.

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
