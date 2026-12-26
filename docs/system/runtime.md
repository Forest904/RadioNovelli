# Runtime video e multimediale

Oggi il browser diretto richiede l'immagine di banco e il runtime mpv
ordinario. La [guida app](../../app/README.md#video-e-banco-wayland)
descrive builder, permessi, hash e test host. Il [registro](../updates/releases.md)
distingue l'app distribuita dall'immagine di prova.

## RT-01 · Confronto YouTube JPEG e Wayland

1. Offline verificare l'abbinamento fra ELF e SquashFS del banco tramite
   [dimensioni e SHA-256](../research/linux-6.18/application.md#video-core-1--candidata-offline).
   Ripetere il test host diretto e i casi immagine assente o rifiutata.
2. Al banco autorizzato identificare unità, slot, build e runtime. Mantenere
   eMMC senza scritture. Confrontare avvii separati della stessa app senza
   immagine e con immagine fidata in RAM a `/run/radio4g-youtube.squashfs`.
   Verificare dai log JPEG nel primo caso e Chromium Ozone su Weston nel
   secondo. Controllare che il percorso diretto eviti lo screencast.
3. Ripetere almeno tre coppie alternando l'ordine, a parità di video,
   durata, risoluzione effettiva, rete, stato della cache e volume.
   Registrare per prova tempo da Play al primo fotogramma, pause di rete,
   frame presentati/persi se osservabili, fluidità, sincronismo audio/video,
   CPU, memoria e risposta al touch. Segnalare misure mancanti e ripetere
   confronti falsati da buffering o qualità adattiva.
4. Da FM entrare in ricerca, Play, Back, nuovo Play, Stop, ritorno a LVGL,
   ripresa FM volontaria. Controllare display, touch, audio, processi e
   memoria dopo ogni ciclo. Con blocco del display o uscita 125 raccogliere
   evidenze e interrompere. Nessuna commutazione a caldo dopo errore KMS.
5. Confrontare valori mediani e casi peggiori dei due percorsi. Promuovere
   solo se la riproduzione è fluida e sincronizzata, il vantaggio è ripetibile
   e non emergono regressioni di controllo o rilascio. Se i risultati sono
   incerti mantenere JPEG e identificare il collo di bottiglia per RT-02.
   Registrare prove e limiti qui e aggiornare la [qualifica](../qualification.md).

## Obiettivo di distribuzione

Versionare separatamente Browser Runtime (Chromium, Weston e helper) e
Media Runtime (mpv, decoder e codec). Inventariare dipendenze, ABI, licenze,
librerie condivise e occupazione di picco. Verificare per ciascuno manifesto
firmato, sostituzione atomica, compatibilità, interruzione e rollback senza
aggiornare inutilmente l'altro componente o l'OS.
