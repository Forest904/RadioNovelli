# Radio4G: ricerca e documentazione

Il [bundle app-only di osservabilita FM/DAB](linux-6.18/application.md#app-only-osservabilita-tuner-installata-e-provata)
`76f8c59d...` e installato e provato live: scan DAB zero servizi,
tracce scanner senza drop, FM udibile e Stop riusciti. Ricezione DAB
e causa dello zero restano aperte. L01-L04 e stato staged e avviato
temporaneamente; il collaudo ha trovato un FAIL nell'helper LTE installato.
SIM/PPP non provati per adattatore SIM mancante; boot salvato R07 invariato.

Linux 6.18, app C/LVGL locale, futuro server Python. R01-R07 sono chiuse
offline; seguono Linux, funzioni app e servizi secondo la roadmap.
**DAB: app-only verificata e provata**; scansione completa 0 servizi,
Cancel sicuro e FM udibile, ricezione/audio DAB non qualificati.
[Payload e risultati](linux-6.18/application.md#aggiornamento-app-only-dab-del-4-novembre-2026).
Nella precedente indagine offline, dopo l'isolamento sessioni, corretto un
timeout mascherato da Cancel e due guard dei test ClearDB; causa live
ancora indimostrata, diagnosi future
solo interne. [Prove e limiti](linux-6.18/dab.md).
Il candidato del 4 novembre e stato provato con boot temporanei; il boot
salvato resta R07. Stato per unita, hash e recupero sono nel documento sistema.

Leggere la matrice per i risultati correnti, il documento del modulo per
procedure e prove, la roadmap per il lavoro futuro. Le evidenze storiche
mantengono unita, variante e limiti: un successo isolato non qualifica una
release integrata. Nessuna operazione hardware e autorizzata dai documenti.

| Documento | Contenuto |
| --- | --- |
| [Stato periferiche](peripheral-status.md) | Risultati verificati e limiti per funzione |
| [Roadmap](prototype-roadmap.md) | Fasi, priorita e gate verso la produzione |
| [Sistema e UI](linux-6.18/application.md) | Funzioni, persistenza, aggiornamento e recupero |
| [Hardware](hardware-baseline.md) | Collegamenti, componenti e divergenze fra fonti |
| [Boot Linux](linux-bringup.md) | Avvio persistente, console e rescue RAM |
| [Moduli Linux 6.18](linux-6.18/README.md) | Baseline, procedure ripetibili ed evidenze |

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

Si conservano le prove dei percorsi qualificati, del recupero e dei difetti ancora rilevanti. Una selezione di 44 sessioni diagnostiche e stata copiata e compressa in
`firmware/evidence/archive/serial-history.zip`, con inventario e SHA-256 per
file; non si sceglie una prova soltanto perche e la piu recente. La documentazione
precedente alla potatura e recuperabile da Git e da
`firmware/evidence/archive/documentation-before-pruning.zip`.
L'archivio locale resta fuori Git; non sostituisce i documenti correnti.
Le 44 sessioni superate sono raccolte anche in
`firmware/evidence/archive/serial-history/`: spostamento reversibile, nessuna
cattura eliminata. Nello snapshot di quella selezione restavano 91 sessioni
in `serial/`; non e un conteggio aggiornato delle catture. `archive/selection.json`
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

La revisione di leggibilita del 4 novembre conserva anche lo snapshot integrale
precedente, comprese le modifiche non committate, con manifesti e verifica in
`firmware/evidence/archive/documentation-debloat-20261104-01/`.
E una copia di sicurezza locale, non un secondo documento operativo.
