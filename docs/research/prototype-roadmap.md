# Roadmap verso il prototipo

## Obiettivo

Arrivare rapidamente a un prototipo Linux con tutte le periferiche utili funzionanti, riusando la baseline RAM verificata e mantenendo invariato l'hardware. La priorita e chiudere percorsi osservabili e ripetibili, non scegliere prematuramente distribuzione, UI o architettura applicativa finale.

## Metodo di ogni iterazione

1. Partire da ram6b e dalla golden baseline senza modificarne timer, UART5 PIO o audio.
2. Aggiungere una sola periferica o dipendenza.
3. Avviare da RAM, con cattura seriale e storage interno non montato.
4. Verificare identita, driver, funzione minima e cleanup.
5. Aggiornare [stato periferiche](peripheral-status.md) e uno dei documenti esistenti.
6. Conservare raw e artefatti sotto `firmware/`, non in Git.

## Ordine consigliato

### 1. Chiudere l'audio locale

- cuffie: playback L/R e percorso analogico T4B verificati; detect escluso dal gate per il cablaggio `JACK_SENSE_OLD`/`JACKSNS` documentato;
- microfono sinistro e destro: capture separata e livelli non clippanti;
- separazione L/R usando una sorgente nota;
- nessuna regressione su FM e speaker dopo ogni modifica.

Criterio: ogni endpoint produce o acquisisce il segnale atteso, torna in mute e lascia `tainted=0`.

Stato: uscita jack e speaker esterni L/R chiusi. MIC2/J19 e raggiungibile ma il campione live non contiene voce riconoscibile; il solo gate residuo del modulo e il microfono, sospeso finche non sara disponibile un microfono noto o un headset compatibile.

### 2. Wi-Fi e rete

- preservare power sequence SDIO e traslatore IRQ condiviso;
- identificare firmware/calibration originali senza pubblicare credenziali;
- enumerare, scansionare, associare a una rete di test e verificare traffico;
- usare USB-Ethernet come fallback, non tentare un collegamento diretto ai test point FEC.

Stato: criterio raggiunto in due POR con probe WL18xx, scansione, WPA2-PSK/CCMP, DHCP, DNS, ping Internet, HTTP e cleanup `tainted=0`. Le credenziali restano soltanto in `/run`; throughput, qualifica RF, rete enterprise e database regolatorio non fanno parte del collaudo concluso.

Criterio: link ripetibile e trasferimento dati dopo cold boot.

### 3. Display, touch e controlli

- cold boot LVDS dalla baseline RAM, senza affidarsi allo stato lasciato da Android;
- confermare 1024x600 o correggere solo con evidenza del pannello;
- test pattern, backlight controllato, eventi touch raw e cinque punti;
- manopole, pulsanti, mute e LED a duty iniziale basso.

Criterio: immagine stabile, input completo e controlli ripetibili.

### 4. Storage e media

- microSD e lettore CD/DVD: power, enumerazione e lettura di supporti di test;
- mantenere eMMC fuori dal percorso finche non serve una fase persistente approvata;
- nessun updater di produzione durante il bring-up.

### 5. Bluetooth

- mappare UART/reset/enable e ottenere HCI;
- scan, pairing e uscita audio verso cuffia/speaker esterno, coerente con il comportamento originale;
- non assumere profilo ingresso audio o microfono headset non osservati.

### 6. Camera, RTC e batteria

- identificare sensore camera prima di alimentarlo e ottenere un frame;
- verificare RTC e retention;
- validare LTC2944 e INA226 con parametri derivati dallo schema e confronto strumentale quando disponibile.

### 7. Cellulare

- identificazione Telit e controllo sicuro delle alimentazioni;
- enumerazione USB/UART e SIM detect;
- solo dopo, rete e dati con SIM di test.

### 8. DAB

Non ripetere scansioni identiche. Riprendere soltanto con il gate descritto in [Stato DAB](ram-test-6.18/dab-status.md): ricevitore, antenna o sorgente Band III nota. FM e audio restano il controllo positivo.

## Gate prima della persistenza

Passare da boot RAM a immagine persistente soltanto quando console, audio, FM, rete, display/touch, controlli e storage esterno sono ripetibili e la matrice distingue chiaramente ciò che resta aperto. La scelta di kernel/distribuzione deve seguire questa evidenza e una verifica di riproducibilita della build.

## Definizione del primo prototipo

Il primo prototipo utile deve almeno:

- avviarsi in modo ripetibile senza dipendere da Android;
- mostrare una UI minimale e ricevere touch/controlli;
- riprodurre FM e audio locale senza regressioni;
- avere rete funzionante;
- leggere un supporto esterno;
- spegnere e ripristinare in sicurezza radio e amplificatore;
- riportare esplicitamente DAB e altre funzioni ancora bloccate, senza simulare successo.
