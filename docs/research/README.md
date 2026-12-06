# Radio4G: ricerca e documentazione

Stato del 6 dicembre: nello slot `p4-aa3e6c84d2ac3793` è
installata via OTA l'app `openssl-pthread-2` dopo R07 PASS e collaudo live di
salvataggio preferenze, FM e Stop. `openssl-pthread-1` resta come rollback. Il
boot salvato U-Boot punta allo slot compatibile con p10 da 2,5 GiB; il
POR successivo ha confermato versione, Wi-Fi/NTP/HTTPS, p4/p10 RO e `tainted=0`.
[Identità, prove e recupero](linux-6.18/application.md#stato-corrente-della-radio-di-sviluppo-6-dicembre-2026).

Il [bundle app-only di osservabilita FM/DAB](linux-6.18/application.md#app-only-osservabilita-tuner-installata-e-provata)
`76f8c59d...` è stato installato e provato live: scan DAB zero servizi,
tracce scanner senza drop, FM udibile e Stop riusciti. Ricezione DAB
e causa dello zero restano aperte. L01-L04 e stato staged e avviato
temporaneamente; il collaudo ha trovato un FAIL nell'helper LTE installato.
SIM/PPP non provati in quella sessione; il boot salvato allora era invariato.

Linux 6.18, app C/LVGL locale e servizi Python nella stessa repository. R01-R07 sono chiuse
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

Inventario dei file originali conservati localmente fuori da Git:

| File | Byte | SHA-256 |
| --- | ---: | --- |
| `firmware/UBOOT.zip` | 902271901 | `9F8F6A19D4FF6F3BC37C95A4F16852805FD61804EB4084D5F0B799D1128F538E` |
| `firmware/production/5.1 lnks00_0.0_force.tgz` | 366807104 | `14D9CE45B1588054BA5E272E1AD0EC39AAC740DBD41932B6B71732060731FF57` |
| `firmware/production/5.2 oceanus` | 12373420 | `BD1AA9BF7A6DBBEF2CD4BA6EBA59BF537F5EA84E3BF97205E628D7FC9B352C51` |
| `firmware/production/5.3 OceanusConfig.txt` | 324 | `F0776E638DE922FDF17EBC16FB39BACE9396CEF56EEB60AC16FE0F63E306DE52` |
| `firmware/release/sw/kernel/imx6dl-lnk001.dtb_LNK001_v1.0` | 39330 | `FCC7DD5F19291C3718010C75C79E48DFFFE9F532C945ED000B5B36578973EDC9` |
| `firmware/release/sw/kernel/imx6dl-lnk001.dtb_LNK001-dev-poc_bec1457` | 39366 | `24BBC3AAFBC4EC576CA45C8D2351E00243FB60B23158ACB618017C2EAA57F7C2` |
| `firmware/release/sw/kernel/imx6q-lnk001.dtb_LNK001-LLAQ0041-dev-poc_ca89c8b` | 40611 | `712A8D03A42318DBFA88FEA055933CD1358AE4BA5FE9FC723A3EF6EDF449A474` |
| `firmware/release/sw/kernel/uImage_LNK001-dev-poc_bec1457` | 8493568 | `0CE7D78FB5A6DA00214A911D76667EAD03EC1CF93BF6E670155A7158576591B7` |
| `firmware/release/sw/kernel/uImage_LNK001-LLAQ0041-dev-poc_ca89c8b` | 8493472 | `1C4186CEFEE435798DC09BD589DACCB0465FB51F2D9160C0AC5223D87335AC3D` |

Le tre copie scaricate di `link_m601` in formato XZ non superano la verifica
integrale: due riportano un errore dati e una termina prima del previsto.
Restano, con i relativi download `Radio_Digitale`, sotto
`Downloads/Radio4G-recovery-needed` fuori dalla repository, in attesa di una
copia valida.

La revisione di leggibilita del 4 novembre conserva anche lo snapshot integrale
precedente, comprese le modifiche non committate, con manifesti e verifica in
`firmware/evidence/archive/documentation-debloat-20261104-01/`.
E una copia di sicurezza locale, non un secondo documento operativo.
