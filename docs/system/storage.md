# Disco e recupero

## Mappa di riferimento

Il profilo `proposed-2p5gib` usa l'area utente eMMC da 15.269.888 settori
di 512 byte (7.456 MiB). LBA iniziali inclusi, estremi finali esclusi.
La mappa ricostruisce il contratto di build. Prima di ogni intervento
confrontarla con la lettura della singola [unità](../updates/releases.md).
Un nome di slot come `p4-…` non identifica la partizione fisica.

| Area | LBA o intervallo | Funzione, vincolo e controllo richiesto |
|---|---|---|
| boot0, boot1 | Fuori dall'area utente | Regioni hardware separate. Mantenere force_ro su entrambe, identificare la sorgente di avvio e la posizione di U-Boot e ambiente prima di ogni proposta. Verificare anche la presenza di RPMB, esclusa dal budget. |
| MBR | 0 | Tabella DOS, quattro voci primarie. Conservare firma e codice. |
| p1, p2 e aree grezze iniziali | Prima di 81920 da censire | Leggere le due voci, verificare occupazione, firme, riferimenti di boot e intervalli riservati. Limiti e funzioni non attestati dai pianificatori disponibili. |
| p3 | [81920, 8523776) | Contenitore esteso di p5–p10 e relativi EBR. Non sommare la sua capacità alle logiche. |
| p5 | EBR 81920 | Rilevare offset dati, lunghezza, tipo, contenuto e uso dal sistema originale. |
| p6 | EBR 2181120, dati [2183168, 3231744) | 512 MiB. Prima candidata per riusare la recovery esistente. Rescue Linux storico assente sulla nuova unità. Contenuto residuo e avviabilità da identificare. |
| p7 | EBR 3231744 | Ruolo da identificare, preservare dati e riferimenti di boot. |
| p8 | EBR 3250176 | Ruolo da identificare, preservare dati e riferimenti di boot. |
| p9 | EBR 3264512 | Ruolo dei dati da identificare. La seconda voce EBR collega p10. |
| p10 | EBR 3270656, dati [3272704, 8515584) | 2.560 MiB ext4. Avvio Linux (U-Boot `mmc 1:a`), slot, runtime, app e stato persistente sotto `/persist`. Rootfs caricata in RAM. Misurare spazio effettivo, versioni trattenute e picco durante l'aggiornamento. |
| Intervallo interno a p3 | [8515584, 8523776) | 4 MiB di separazione da preservare. |
| p4 | [8523776, 14880768) | 3.104 MiB ext4. Dati utente, foto e registrazioni. Escludere dal budget di recupero. |
| Coda | [14880768, 15269888) | 190 MiB oltre p4. Verificare riferimenti e contenuti grezzi. Nessuno spazio qui è dichiarato riutilizzabile. |

Un LBA di EBR localizza la tabella della partizione logica. L'inizio dati
dipende dall'offset della prima voce. L'intervallo fino al prossimo EBR
non misura la dimensione del filesystem. Gli offset mancanti richiedono
i settori originali. Non assegnare ruoli in base alla numerazione.

## Provenienza e varianti

| Profilo | p10 da LBA 3272704 | Inizio p4 | Dimensione p4 |
|---|---:|---:|---:|
| Originale | 350 MiB | 3997696 | 5314 MiB |
| Intermedio | 2048 MiB | 7475200 | 3616 MiB |
| Pilota | 2560 MiB | 8523776 | 3104 MiB |

Confrontare [tabella originale e intermedia](../../app/packaging/persistent/releases/table_plan.py),
[passaggio al profilo pilota](../../tools/ram-test-6.18/system-contract/storage25_delivery.py),
[controlli di manutenzione](../../tools/ram-test-6.18/system-contract/storage25-maintenance.sh),
[identificazione del 19 dicembre](../research/linux-6.18/application.md#prima-identificazione-dellunità-di-sviluppo-del-19-dicembre-2026)
e [prove eMMC](../research/linux-6.18/emmc.md). Il resize storico non è una procedura ordinaria.

## FW-01 · Verifica prima di scegliere la recovery

1. Per ogni unità acquisire, in sessione autorizzata di sola lettura con storage smontato, geometria, CID, UUID, MBR e sei EBR con hash, configurazione di boot e ambiente precedente. Confrontare con le catture disponibili. Annotare per ogni area limiti, firme, filesystem, utilizzo, riferimenti nel boot e nel software originale. Spiegare sovrapposizioni e spazi non assegnati.
2. Verificare quale partizione ospita la recovery originale, cosa avvia e come preservarla. Valutare prima il riuso senza modifiche, poi la fattibilità di una recovery minima indipendente da p10 su p6. Salvaguardare bootloader, dati e rescue RAM via seriale. L'assenza del vecchio Linux non dimostra che p6 sia libera.
3. Confrontare il budget reale di recovery, immagine locale firmata ripristinabile, file temporanei, metadati, runtime e margine di aggiornamento con quello di due sistemi A/B completi. Una recovery che dipende dalla rete o dall'unica copia su p10 guasta non soddisfa il requisito.
4. Specificare dove conservare il conteggio persistente dei tentativi, come confermare il boot sano e come accedere al recupero se il kernel non parte. Simulare interruzioni anche durante il ripristino. Dimostrare poi il ritorno offline a un OS valido con dati integri e senza console.

Fino alla verifica di questi punti nessuna area è destinata a nuove scritture.
Nessuna modifica di U-Boot, p6, partizioni o dimensioni è implicita.
