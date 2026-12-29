# Registro delle release

## Installazioni al 26 dicembre 2026

| Unità | Passaggio confermato | Ultimo slot di boot documentato | Evidenza e limiti |
|---|---|---|---|
| dev-03 | consolidation-3 → video-core-1 | `p4-c83dc08d2a0bc106` | Slot e SHA-256 ELF confermati via seriale dopo OTA al [banco RT-01](../system/runtime.md#dev-03--primo-avvio-di-banco). |
| dev-02 | connected-15 riferita → video-core-1-dev02 | `p4-aa3e6c84d2ac3793` | Download e installazione confermati dall'utente. Riavvio, slot e prove funzionali dopo OTA da verificare. |

Distribuzione della sola app. Nessuna installazione del kit Wayland deducibile
da questi passaggi. Gli hash sotto identificano gli artefatti pubblicati.

| App | SHA-256 ELF | Verifica |
|---|---|---|
| video-core-1 | `c3f604e62122a0adf7416f504a2f232d9f860082756f14e97b5243e1f021ff79` | 117/117 host, robustezza, verifica completa offline e doppia build ARM |
| video-core-1-dev02 | `11e05f002b23787dcb01942911a2fcbbc734d3b8b3fcbdab908699ebf7b94400` | Doppia build ARM e verifica mirata QEMU. Suite completa non ripetuta. |

[Artefatti e offerte del 23 dicembre](../research/linux-6.18/application.md#offerta-ota-pilota-del-23-dicembre-2026)
· [Variante dev-02](../research/linux-6.18/application.md#ota-dev-02-da-connected-15-del-23-dicembre-2026)
· [Identità e UUID dev-03](../research/linux-6.18/application.md#identita-dev-03)
· [Disco](../system/storage.md)
· [Recupero tecnico](../research/linux-6.18/application.md#sistema-persistente-e-recupero).

Per ogni nuova release distinguere candidata, pubblicazione, installazione,
riavvio osservato, collaudo e rollback. Registrare unità, slot, origine,
destinazione, hash e risultato effettivo. Conservare nel dossier tecnico
le prove datate e aggiornare qui la vista delle installazioni.
