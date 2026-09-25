# Roadmap verso il prototipo

## Obiettivo

Portare la Radio4G a un prototipo Linux completo, riusando i percorsi gia verificati e mantenendo invariato l'hardware. Ogni nuovo modulo deve partire dall'ultima baseline RAM valida, lasciare gli altri percorsi funzionanti e concludersi con cleanup e `tainted=0`.

## Metodo

1. Consolidare offline schema, DT, kernel e strumenti.
2. Costruire un artefatto RAM riproducibile con stati iniziali sicuri.
3. Avviare da POR con cattura seriale; non flashare, non usare `saveenv`, non montare eMMC.
4. Verificare identita, driver, funzione osservabile, cleanup e regressioni proporzionate.
5. Aggiornare [stato periferiche](peripheral-status.md) e il documento del modulo.

## Moduli chiusi

| Modulo | Stato | Percorso qualificato |
| --- | --- | --- |
| 1. Audio/FM | verificato, salvo microfoni | T4B UART5 PIO -> FM -> MAX98089 -> amplificatore/cuffie/speaker; [procedura](ram-test-6.18/audio-fm-validated.md) |
| 2. Wi-Fi/rete | verificato | WL1837 SDIO -> `wl18xx` -> WPA2/DHCP/DNS/IP/HTTP; [procedura](ram-test-6.18/wifi-network-validated.md) |
| 3. Display/touch/controlli | verificato | LVDS 1024x600, backlight regolabile, touch a cinque punti, encoder, power/mute e anelli LED; [procedura](ram-test-6.18/display-touch-controls-validated.md) |
| 4. Storage e media | verificato nei percorsi fondamentali | J7/USB2244 -> `/dev/sdN` -> lettura microSD exFAT realmente `ro`, doppio hash e copia seriale; J8/Initio/MATSHITA -> CD-DA -> MAX98089 -> TPA3116D2 -> speaker; cleanup storage/audio/USB `tainted=0`; [procedura](ram-test-6.18/storage-media-status.md) |

Limiti accettati del Modulo 3: il backlight resta al minimo finche la radio e alimentata; orientamento UI e canali/colori LED aggiuntivi appartengono all'integrazione applicativa.

## Prossimi moduli

Le estensioni DVD dati, masterizzazione e DVD-Video non fanno parte del
collaudo fondamentale del Modulo 4 e restano non qualificate. L'eMMC resta
fuori dal percorso finche non viene approvata una fase persistente.

### 5. Bluetooth

- UART/reset/enable e HCI;
- scan e pairing;
- uscita audio verso un endpoint noto.

Criterio: identita, link e traffico/profilo osservabili senza regressione audio o Wi-Fi. Endpoint di collaudo: `Beats Fit Pro`; [ricerca e piano RAM](ram-test-6.18/bluetooth-status.md).

### 6. Camera, RTC e batteria

- identificare il sensore camera prima di alimentarlo e acquisire un frame;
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

Passare dal boot RAM a un'immagine persistente soltanto quando console, audio/FM, rete, display/touch/controlli e storage esterno sono ripetibili. La scelta di distribuzione e UI segue questa evidenza, non la precede.

Il primo prototipo utile deve:

- avviarsi senza dipendere da Android;
- mostrare una UI e ricevere touch/controlli;
- riprodurre FM e audio locale;
- avere rete funzionante;
- leggere un supporto esterno;
- spegnere e ripristinare radio e amplificatore in sicurezza;
- dichiarare esplicitamente le funzioni ancora aperte.
