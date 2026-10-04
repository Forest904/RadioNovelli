# Roadmap verso il prototipo

## Obiettivo

Portare la Radio4G a un prototipo Linux completo, riusando i percorsi gia verificati e mantenendo invariato l'hardware. Ogni nuovo modulo deve partire dall'ultima baseline RAM valida, lasciare gli altri percorsi funzionanti e concludersi con cleanup e `tainted=0`.

## Metodo

1. Consolidare offline schema, DT, kernel e strumenti.
2. Costruire un artefatto RAM riproducibile con stati iniziali sicuri.
3. Avviare da POR con cattura seriale; non flashare, non usare `saveenv`, non montare eMMC.
4. Verificare identita, driver, funzione osservabile, cleanup e regressioni proporzionate.
5. Aggiornare [stato periferiche](peripheral-status.md) e il documento del modulo.

## Moduli collaudati

| Modulo | Stato | Percorso qualificato |
| --- | --- | --- |
| 1. Audio/FM | verificato, salvo microfoni | T4B UART5 PIO -> FM -> MAX98089 -> amplificatore/cuffie/speaker; [procedura](ram-test-6.18/audio-fm-validated.md) |
| 2. Wi-Fi/rete | verificato | WL1837 SDIO -> `wl18xx` -> WPA2/DHCP/DNS/IP/HTTP; [procedura](ram-test-6.18/wifi-network-validated.md) |
| 3. Display/touch/controlli | verificato | LVDS 1024x600, backlight regolabile, touch a cinque punti, encoder, power/mute e anelli LED; [procedura](ram-test-6.18/display-touch-controls-validated.md) |
| 4. Storage e media | verificato nei percorsi fondamentali | J7/USB2244 -> `/dev/sdN` -> lettura microSD exFAT realmente `ro`, doppio hash e copia seriale; J8/Initio/MATSHITA -> CD-DA -> MAX98089 -> TPA3116D2 -> speaker; cleanup storage/audio/USB `tainted=0`; [procedura](ram-test-6.18/storage-media-status.md) |
| 5. Bluetooth | verificato | WL1837 UART3 PIO/RTS-CTS 3 Mbit/s -> HCI BR/EDR+LE -> BlueZ/BlueALSA A2DP Source -> Beats Fit Pro; bond, audio stereo, reconnect, coesistenza Wi-Fi, regressione FM e cleanup; [procedura](ram-test-6.18/bluetooth-status.md) |

Limiti accettati del Modulo 3: il backlight resta al minimo finche la radio e alimentata; orientamento UI e canali/colori LED aggiuntivi appartengono all'integrazione applicativa.

Il volume speaker FM/CD controllato dalla manopola destra e verificato live
su entrambi i versi. Resta il cold boot della candidata integrata
`ram11l-video-knob`; procedure nei documenti [FM](ram-test-6.18/audio-fm-validated.md)
e [CD](ram-test-6.18/storage-media-status.md).

## Prossimi moduli

Le estensioni DVD dati, masterizzazione e DVD-Video non fanno parte del
collaudo fondamentale del Modulo 4 e restano non qualificate. La fase eMMC
e ora autorizzata e pianificata separatamente nel piano UI; non e collaudata.

### 6. Camera, RTC e batteria

- camera: ram16 su GPIO_5/CLKO1 ha ottenuto ACK e identificato OV5640; ram17 ha
  completato graph e DMA. Ram19 da POR ha acquisito nello stesso bind scena e
  barre colore interne OV5640, verificato entrambi gli export e aperto i PNG;
  scena 125..129 e pattern uniforme 128 localizzano il residuo nel
  percorso/configurazione sensore/DVP/CSI. Il cleanup e riuscito con
  rail senza consumer, eMMC non montata e `tainted=0`. Ram20 da POR ha confermato pattern 503d=84 ma esportato ancora barre uniformi
  128 e scena con tutti i quartetti UYVY identici; cleanup sicuro. Ram21 ha
  negoziato il passthrough e acquisito i frame, ma il pattern resta uniforme
  con U sempre zero. Ram22 ha completato sei varianti PCLK/ordine DVP nello
  stesso bind: tutti i raw sono uniformi (`80`, `20` o `00`), ma `4745` cambia
  il valore. Senza strumenti per J56, ram23 e pronta offline con testgen CSI
  come controllo a valle. La mappatura interna flat/die resta da dimostrare. Non
  ripetere il bind nello stesso boot: ram17 ha causato un
  Oops V4L2 in questa condizione;
  [procedura](ram-test-6.18/camera-status.md);
- verificare RTC e retention;
- validare LTC2944 e INA226 con parametri da schema e confronto strumentale.

Criterio: dati coerenti e ripetibili, distinguendo driver-bound da funzione verificata.

### 7. Cellulare

- power sequence sicura del Telit;
- identita USB/UART e SIM detect;
- registrazione rete e dati con SIM di test.

Candidata ram14 progettata offline: GPIO da DT Android di produzione, USB
CDC-ACM/option, AT, PIN senza persistenza, PPP sul contesto 3 e cleanup
fail-closed. Criterio: modem identificato, collegato con IP/DNS/HTTP realmente
instradati su `ppp0` e riportato in stato sicuro; [ricerca e procedura](ram-test-6.18/cellular-status.md).

### 8. DAB

Riprendere solo con ricevitore, antenna o sorgente Band III nota. Non ripetere scansioni identiche e non eseguire automaticamente ClearDB. Vedere [stato DAB](ram-test-6.18/dab-status.md).

## Gate prima della persistenza

Il piano [UI LVGL](ram-test-6.18/prototype_ui.md) definisce requisiti v1/v2,
pagine e milestone applicative. Il 30 settembre 2026 l'utente ha autorizzato
le scritture eMMC: la fase persistente puo essere preparata senza nuova
autorizzazione, con identificazione, backup e recupero prima delle modifiche.
Non e ancora una prova live di storage o boot persistente; le procedure RAM
congelate mantengono il proprio contratto.

Passare dal boot RAM a un'immagine persistente soltanto quando console, audio/FM, rete, display/touch/controlli e storage esterno sono ripetibili. La scelta di distribuzione e UI segue questa evidenza, non la precede.

Il primo prototipo utile deve:

- avviarsi senza dipendere da Android;
- mostrare una UI e ricevere touch/controlli;
- riprodurre FM e audio locale;
- avere rete funzionante;
- leggere un supporto esterno;
- spegnere e ripristinare radio e amplificatore in sicurezza;
- dichiarare esplicitamente le funzioni ancora aperte.
