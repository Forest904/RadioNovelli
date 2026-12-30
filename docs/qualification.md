# Qualifica del prodotto

Stato del 26 dicembre 2026. **Produzione aperta per tutte le righe.**
Le prove citate riguardano la versione indicata. C2 e C3 sono consolidation-2
e consolidation-3, precedenti alle [installazioni correnti](updates/releases.md).
Pilota indica uso nel solo scenario descritto. n.d. indica evidenza mancante.
I risultati generali della suite non si estendono alle singole funzioni.
Per le prove specificare host, ARM/QEMU, conferma utente o misura sul target.

| Funzione | Implementazione | Test automatici documentati | Radio o servizio reale | Durata osservata | Distribuzione e prossima prova |
| --- | --- | --- | --- | --- | --- |
| [Avvio e comandi](research/peripheral-status.md#sistema-display-e-controlli) | UI locale | n.d. | C3 UI pronta, controlli provati in sessioni precedenti | n.d. | Pilota · ripetere standby, wake e Stop |
| [FM e RDS](research/linux-6.18/fm.md) | Scansione e nomi | Protocollo PS ARM/QEMU | C2 nome visibile, C3 ascolto con riconoscimento | n.d. | Pilota · ripetere scansione e Cancel |
| [DAB](research/linux-6.18/dab.md) | Scan e Play | Replay e fault del worker | Scansione e ascolto C2 | n.d. | Pilota · verificare ritorno FM e Cancel |
| [Web Radio](research/peripheral-status.md#diagnosi-pre-ota-del-20-dicembre-2026) | Prebuffer adattivo | Avvio lento, blocchi simulati e [stima staff sperimentale](../server/README.md#stabilità-streaming-per-lo-staff) | C3 interruzioni su 70 80 90, voce ritirata | Interruzioni | Aperta · misurare pause su rete degradata |
| [CD audio](research/linux-6.18/optical.md) | Riarmo Pioneer | n.d. | C3 lettura e comandi | n.d. | Pilota · ripetere inserimento ed espulsione |
| [DVD](research/linux-6.18/optical.md) | Player locale | n.d. | C3 da provare | n.d. | Aperta · Play, seek, Stop ed espulsione |
| [microSD](research/linux-6.18/microsd.md) | Audio e video | n.d. | Audio e rimozione in prove precedenti | n.d. | Aperta · ripetere audio e video con rimozione |
| [EQ](research/linux-6.18/audio.md#equalizzatore-del-pilota) | Preset di fabbrica e profili per uscita | Compatibilità v1 e risposta host | Funzionamento confermato dall’utente, unità e build non precisate | n.d. | APP-01 · curva globale, livelli e bypass |
| [Riconoscimento](research/peripheral-status.md#collaudo-audio-della-release-pilota) | PCM CD corretto in candidata | AudD simulato e fallback locale | C3 FM riuscito, CD 503, DAB da provare | n.d. | Aperta · brano noto e caso senza risultato |
| [YouTube e browser](research/peripheral-status.md#youtube-con-ricerca-nativa) | Ricerca e player | n.d. per C3 | C3 video atteso da FM | n.d. | Pilota · verificare ritorno e rilascio audio |
| [Bluetooth](research/linux-6.18/bluetooth.md) | Uscita audio | n.d. | C3 più sorgenti, errore alla riconnessione | n.d. | Pilota · ripetere riavvio con cuffie associate |
| [Wi-Fi e LTE](research/peripheral-status.md#rete-storage-e-camera) | Client di rete | n.d. per perdita rete | Wi-Fi e LTE in sessioni precedenti | n.d. | Aperta · perdita rete e autonomia locale |
| [Camera e microfono](research/peripheral-status.md#rete-storage-e-camera) | Foto e WAV | Fault p4 e transizioni | File riaperti dopo POR su altra unità | n.d. | Aperta · verificare salvataggio e spazio insufficiente |
| [Preferenze e preferiti](research/peripheral-status.md#preferiti-radio-e-preset-equalizzatore) | Dati locali | Fault transazionali | Persistenza su build precedenti | n.d. | Aperta · rilettura dopo aggiornamento |
| [OTA](research/linux-6.18/application.md#installazione-pilota-dal-canale-ufficiale) | Firma e rollback manuale | Selezione coorte e doppia build | C2 → C3 con ritorno RO, poi installazioni confermate su dev-02 e dev-03 | n.d. | Pilota · verificare rollback e conservazione dati |
| [Cataloghi e portale](../server/README.md#cataloghi-sync-e-release) | Django e client ARM | Django, storico Speed Test, manutenzione sequenziale e [percorsi staff in Chromium](../server/README.md#collaudo-dei-percorsi-staff) e QEMU | Catalogo ufficiale aggiornato, migrazione portale da confermare | n.d. | Aperta · confrontare catalogo pubblicato e pannello |
| [Alimentazione](research/peripheral-status.md#ora-alimentazione-e-periferiche-residue) | Halt e policy batteria parziale | n.d. per soglie reali | Halt storico, poweroff da qualificare | n.d. | Aperta · distinguere arresto e assorbimento residuo |
| [YouTube Wayland](system/runtime.md) | Percorso diretto di banco | swfix4 ARM/QEMU, callback nativo Weston 13 headless 3/3 dopo correzione della vista. Test Chromium bloccato da font mancante | dev-03 · swfix3 con rete riusa la finestra, iframe pronto, pannello nero senza comandi. TERM, KMS ripristinato, eMMC 0/0. swfix4 avviata in RAM, Play e rilascio finale non verificati. JPEG a scatti | n.d. | RT-01 sospeso · verificare stato del banco, barra, ciclo funzionale e tre coppie |
| Bluetooth ricevente e FM/DAB verso cuffie BT | Fattibilità aperta | n.d. | Uscita da altre sorgenti insufficiente | n.d. | HW-02 e APP-06 |
| Coda ed editor Web | Da completare | n.d. | n.d. | n.d. | APP-03 · riavvio e migrazione |
| [Recovery autonoma](system/storage.md) e aggiornamenti OS, firmware e runtime | Da progettare | Pianificatori di geometria | Rescue RAM assistito storico | n.d. | FW-01 · censire disco e boot |
| [Gestione 300 radio](updates/README.md) e sicurezza | Pilota parziale | n.d. per il carico richiesto | n.d. | n.d. | SRV-02 e SEC · carico, ripristino e protezioni |
| [Ora e RTC](research/linux-6.18/rtc.md) | Diagnostica e NTP | Simulazione RTC host e ARM | Letture coerenti a radio accesa | n.d. | HW-02 · retention da spento |
| [Batteria](research/linux-6.18/battery.md) | Letture grezze | n.d. per calibrazione | Misura esterna su R19 | n.d. | HW-01 · confrontare tensione e corrente |
| [Cuffie cablate](research/linux-6.18/headphones.md) | Routing analogico | n.d. | Inversione L/R osservata | n.d. | HW-02 · ripetere canali e cambio uscita |
| UI definitiva e produzione | Da realizzare | n.d. | UI pilota | n.d. | UX-01 e QA · beta integrata |

[Prove storiche per funzione](research/peripheral-status.md) · [Criteri di accettazione](testing.md) · [Attività residue](roadmap.md)
