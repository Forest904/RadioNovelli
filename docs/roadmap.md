# Roadmap Radio4G 1.0

## Prossimo lavoro

**RT-01 · YouTube su Wayland in pausa fino alla disponibilità di dev-03.**
Alla ripresa controllare lo [stato del banco](system/runtime.md#rt-01--shell-swfix4-e-collaudo-sospeso) e ripartire dalla
[scheda di confronto](system/runtime.md#rt-01--confronto-youtube-jpeg-e-wayland).
L'app è distribuita, il runtime diretto resta al banco. Il primo risultato
atteso è una decisione misurata sul percorso video.

Ordine di esecuzione, salvo impedimenti registrati nella [qualifica](qualification.md):

1. RT-01, poi RT-02 in base alle misure.
2. APP-01, OTA-01 e APP-02 per semplificare l'uso e unificare le release.
3. FW-01, HW e OS per stabilizzare boot, energia e sistema.
4. FW-02, RT-03 e OTA-02/03 per la manutenzione indipendente.
5. Completamento APP, SRV e SEC, poi verifica integrata del backend.
6. Ridisegno UX, beta e qualifica finale QA.

## Lavoro residuo per area

Ogni riga indica il risultato richiesto per chiuderla. **Da fare** indica
lavoro residuo anche su funzioni già presenti. **In corso** indica lavoro
attivo, **da collaudare** un'implementazione in attesa di prova, **bloccata**
richiede causa e condizione di sblocco. A completamento registrare l'esito
nel modulo e nella matrice, poi togliere la riga e aggiornare l'ordine.
Valgono il [perimetro 1.0](product.md) e i [criteri di prova](testing.md).

| Area e attività | Stato | Risultato verificabile e dipendenze |
|---|---|---|
| HW-01 · Energia | Da collaudare | Misurare tensione e corrente, calibrare INA226/LTC2944, verificare backlight spento, batteria bassa, alimentazione esterna, consumi e temperatura su più unità. |
| HW-02 · Periferiche | Da fare | Verificare retention RTC da spento, routing PCM T4B, uscite e bias microfoni, Camera oltre VGA, differenze di popolamento e limiti fisici. |
| FW-01 · Disco e avvio | Da fare | Completare il [censimento del disco](system/storage.md), dimostrare la fattibilità del riuso della recovery e confrontare il budget A/B. |
| FW-02 · Ripristino | Da fare | Dopo FW-01 verificare boot di prova, contatore persistente, recupero offline autonomo e ripetibile, anche dopo perdita di alimentazione. |
| OS-01 · Energia e ora | Da fare | Con HW-01/02 completare driver, DTB e servizi. Ripetere standby, wake, poweroff elettrico, RTC invalido e recupero NTP. |
| OS-02 · Periferiche e rete | Da fare | Qualificare Camera CSI, audio, Bluetooth e LTE con traffico reale, perdita e ripresa Wi-Fi/LTE, DNS, annullamento e rilascio modem. |
| OS-03 · Baseline Linux | Da fare | Dopo OS-01/02 e inventario RT, ricostruire kernel, DTB, initramfs e servizi da versioni fissate. Verificare ABI, avvio, watchdog, filesystem RO e app aggiornabile separatamente. |
| RT-01 · YouTube diretto | Barra comandi e riproduzione Wayland | swfix3 raggiunge il player senza SIGABRT ma il pannello resta nero. swfix4 avviata in RAM, correzione della vista verificata solo su host. Verificare su dev-03 barra, audio e video, Play, Back, nuovo Play, Stop, LVGL e FM volontaria prima delle tre coppie JPEG/Wayland. |
| RT-02 · Prestazioni video | Da fare | Sulla base di RT-01 isolare limiti di rete, decoding e rendering. Ripetere le misure e scegliere il percorso stabile. |
| RT-03 · Runtime separati | Da fare | Con OS-03 e FW-01 verificare [Browser e Media Runtime](system/runtime.md) aggiornabili e ripristinabili separatamente. |
| APP-01 · EQ globale | Da fare | Applicare la [curva unica](product.md#equalizzatore-globale), migrare dati e provare persistenza, bypass, livelli e rollback su tutte le uscite. |
| APP-02 · Continuità audio | Da fare | Correggere pause Web, reconnect Bluetooth e riconoscimento CD/DAB. Distinguere PCM, assenza di risultati ed errori server. Ripetere cambi sorgente e Stop senza risorse residue. |
| APP-03 · Radio e cataloghi | Da fare | FM/RDS e DAB con scansione, Cancel, ritorno FM, elenco vuoto e cache obsoleta. Verificare preferiti, duplicati, ordine, editor Web e coda dopo riavvio e rollback. |
| APP-04 · Media | Da fare | CD, DVD dati/video e microSD con Play, seek, Stop, rimozione ed espulsione. Riprodurre o delimitare il caso microSD zero-frame. Verificare browser, navigazione e YouTube dopo RT-02. |
| APP-05 · Acquisizione | Da fare | Con OS-02 verificare preview, risoluzioni, scatto, galleria avanzata, WAV e riascolto, spazio esaurito, riapertura dopo riavvio e ritorno al tuner. |
| APP-06 · Bluetooth | Da fare | Con HW-02 e OS-02 verificare ricezione da telefono e invio a cuffie anche da FM/DAB, pairing, riconnessione, Stop e cambio uscita. |
| APP-07 · Uso quotidiano | Da fare | Con OS-01/02 verificare captive portal, reti assenti, batteria e avvisi coerenti con le misure, ora, risveglio e arresto sicuro. |
| OTA-01 · App universale | Da fare | Unificare build e offerte secondo il [contratto OTA](updates/README.md). Provare entrambi i rami installati, interruzione, dati e rollback manuale. |
| OTA-02 · Gestore indipendente | Da fare | Dopo FW-02 e RT-03 aggiornare app, runtime e OS anche con app guasta. Verificare tutte le fasi fino a conferma o recupero. |
| OTA-03 · Firmware | Da fare | Inventariare firmware delle periferiche e vincoli. Per ciascuno supportato verificare compatibilità, aggiornamento e recupero. Documentare esclusioni motivate. |
| SRV-01 · Servizi | Da fare | Verificare portale, cataloghi, cache atomica, riconoscimento e API con client installati, dati incompatibili, troncati e indisponibilità. |
| SRV-02 · Parco radio | Da fare | Con OTA e SEC qualificare [assistenza per 300 radio](updates/README.md), staging, sospensione release, monitoraggio, backup e ripristino. |
| SEC-01 · Protezioni | Da fare | Provare firme e rotazione chiavi, rifiuto artefatti alterati, isolamento browser, privilegi, accessi tecnici e SSH di produzione. Inventariare dipendenze, licenze e gestione vulnerabilità. |
| SEC-02 · Dati | Da fare | Verificare limiti diagnostica, log senza segreti, protezione credenziali e contenuti, cancellazione e ripristino di fabbrica. |
| UX-01 · UI definitiva | Da fare | Dopo backend stabile riprogettare schermate, prima configurazione, navigazione, controlli fisici, focus, contrasto, errori, diagnostica e centro aggiornamenti. Provare su 1024×600. |
| QA-01 · Beta integrata | Da fare | Misurare i budget sul target e superare la [qualifica](testing.md) su più radio con identica combinazione di release. |
| QA-02 · Produzione | Da fare | Dopo QA-01 ripetere preparazione immagine, provisioning, collaudo unitario tracciato e recupero. Completare manuali utente e assistenza, verifica licenze e conformità per il mercato previsto. |
