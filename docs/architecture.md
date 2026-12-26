# Architettura della piattaforma

## Percorso locale

Il bootloader originale avvia Linux 6.18 con kernel, DTB e initramfs abbinati.
Il launcher seleziona l'app C/LVGL. Il backend locale coordina le risorse
anche senza rete. Vedere [avvio](research/linux-6.18/README.md#avvio-e-recupero), [disco](system/storage.md)
e [moduli Linux](research/linux-6.18/README.md).

La UI invia intenzioni e riceve snapshot. Il coordinamento gestisce
proprietà, generazioni e cancellazione. Servizi e adattatori eseguono
protocolli, I/O e rilascio. Distinguere accettazione, completamento,
commit e rilascio. Un timeout lascia aperta la verifica del worker.
I [confini dell'app](../app/ARCHITECTURE.md) restano validi durante il
ridisegno della UI.

La catena radio di riferimento è antenna → Keystone T4B → MAX98089 →
TPA3116D2 → speaker. Proteggere le [invarianti](../AGENTS.md) e verificare
separatamente i percorsi PCM e Bluetooth. Per il video, il controllo
LVGL e la presentazione del player hanno cicli di vita coordinati.
[Selezione dei runtime](system/runtime.md).

## Percorso connesso

Il client dialoga con il [pilota Django e PostgreSQL](../server/README.md)
per cataloghi, riconoscimento e aggiornamenti. I cataloghi distribuiti e
i dati personali hanno cicli di vita separati. In caso di indisponibilità
mantenere l'ultima copia valida e le funzioni locali.

Oggi il canale firmato distribuisce l'app. Il [contratto futuro](updates/README.md)
estende la manutenzione a sistema, firmware supportati e runtime.
La UI presenta l'offerta e raccoglie la scelta. Il servizio di sistema dovrà
poter riparare l'app anche se questa non parte.
