# Radio4G: risultati e documentazione

La Radio4G avvia automaticamente Linux 6.18 e la UI LVGL dalla eMMC,
mantenendo l'hardware originale. FM, DAB Radio1, Web radio, CD audio,
Wi-Fi e Bluetooth A2DP Source hanno prove funzionali live. Camera VGA e
microfoni hanno percorsi validati dedicati, con integrazione finale ancora aperta.
Il prototipo v1 non e ancora qualificato nel suo insieme.
Dal 15 ottobre 2026 il target e una nuova radio: autoboot Linux/UI da p10
verificato; scatto Camera e registrazione Microfono bloccati dalla verifica
p4. [Identita e ripresa](ram-test-6.18/prototype_ui.md#nuova-radio-in-uso-dal-15-ottobre-2026).
La candidata corrente [YouTube6/scroll7](ram-test-6.18/prototype_ui.md#youtube6-con-barra-laterale-scroll7-offline)
e verificata solo offline: recupero timeout, frame adattivi e barra laterale.
Conserva runtime/kernel di repair5; YouTube 144/240p e touch sulla nuova radio
restano da qualificare. Prima di installare: rollback v15 e capacita reale p10.

| Documento | Contenuto |
| --- | --- |
| [Stato periferiche](peripheral-status.md) | Risultati verificati e limiti per funzione |
| [Roadmap](prototype-roadmap.md) | Lavoro ancora necessario per v1 |
| [Sistema e UI](ram-test-6.18/prototype_ui.md) | Funzioni, persistenza, aggiornamento e recupero |
| [Hardware](hardware-baseline.md) | Collegamenti, componenti e divergenze fra fonti |
| [Boot Linux](linux-bringup.md) | Avvio persistente, console e rescue RAM |
| [Moduli Linux 6.18](ram-test-6.18/README.md) | Baseline, procedure ripetibili ed evidenze |

La baseline da proteggere e `antenna -> Keystone T4B -> MAX98089 ->
TPA3116D2 -> speaker L/R`. Un limite DAB o di un altro modulo non annulla
questa qualifica. Una nuova release non eredita automaticamente il collaudo
di tutte le combinazioni sorgente/uscita.

## Fonti ed evidenze

- `hardware/`: progetto elettrico, BOM e meccanica originali, invariati.
- `firmware/`: firmware, build e prove locali; escluso da Git.
- `firmware/evidence/serial/`: catture selezionate, con manifesto SHA-256.
- `tools/`: sorgenti e strumenti riproducibili.

Schema, popolazione prevista, unita osservata, descrizione firmware e funzione
live sono evidenze diverse. Le conferme di ascolto dell'utente restano distinte
dai log; un probe o un test PC non dimostra il funzionamento sulla radio.

Si conservano in chiaro le prove dei percorsi qualificati, del recupero e dei
difetti ancora rilevanti. Una selezione di 44 sessioni diagnostiche e stata copiata e compressa in
`firmware/evidence/archive/serial-history.zip`, con inventario e SHA-256 per
file; non si sceglie una prova soltanto perche e la piu recente. La documentazione
precedente alla potatura e recuperabile da Git e da
`firmware/evidence/archive/documentation-before-pruning.zip`.
L'archivio locale resta fuori Git; non sostituisce i documenti correnti.
Le 44 sessioni superate sono raccolte anche in
`firmware/evidence/archive/serial-history/`: spostamento reversibile, nessuna
cattura eliminata. In `serial/` restano 91 sessioni. `archive/selection.json`
registra la selezione; ZIP e file spostati sono verificati tramite SHA-256.
Il manifesto radice seriale descrive lo snapshot attuale; il precedente
resta nello ZIP. Non certifica retroattivamente le catture.

Nel controllo dei manifesti preesistenti, 561 voci su 564 coincidono:
in `u17-hit-test/MANIFEST.sha256` divergono `commands.jsonl`, `readable.log`
e `rx.bin`. Sessione e manifesto originale sono conservati senza correzioni;
dettagli in `firmware/evidence/archive/manifest-audit.json`.
I manifesti delle singole sessioni restano invariati.

Provenienza del materiale originale: archivio
`Radio 4G-20260901T132304Z-1-003.zip`, SHA-256
`B2370C3910B7B5C4B27746710F6878568230D27BA168E2400EBD235634133B06`.
Il catalogo dei checksum originali resta in `docs/original-dvd-checksum.pdf`.
