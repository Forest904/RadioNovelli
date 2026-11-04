# Radio4G: risultati e documentazione

Audit DAB del 4 novembre: gate R07/R06 offline PASS e replay storico PASS,
ma nessuna causa del DB zero dimostrata. Nessun nuovo live o aggiornamento
installabile. [Confronto e ipotesi residue](linux-6.18/dab.md#indagine-offline-del-4-novembre-confronto-riproducibile-r5r8r9).

Correttivo Browser/MMC `p4-2437d4cf858088d6` staged su p10 e provato con
boot temporanei; selezione salvata R07 invariata. CD traccia 03 >=180 s e
comandi PASS mirato, dieci cicli Camera su due boot riusciti. Browser
funzionante nel perimetro corrente (Home, Back, pagine leggere); due chiusure
iniziali, falso timeout e fluidita UX restano da trattare in F06. Reconnect
Bluetooth non disponibile riproduce p10 busy in shutdown; dopo retry,
smontaggi e halt riescono. Microfono/Arresta ha raggiunto halt senza file
parziali, ma il writer pendente all'ACK non e provato. DAB RF e il prossimo
gate live. Causa iniziale Pioneer e causa storica Camera restano aperte.
POR finale tornato a R07, scatti nuovi riletti con SHA invariati. Lo shutdown
R07 ha atteso la fine dei retry Bluetooth che tenevano p10 busy; radio
lasciata in `System halted` con volumi smontati e GPIO sicuri.
[Consegna e piano live](linux-6.18/application.md#correttivo-browsermmc-del-3-novembre-2026-offline).

La Radio4G entra nella fase di costruzione del prodotto: sistema Linux 6.18,
backend locale e frontend C/LVGL, futuro server Python nella stessa repository.
R01-R07 sono chiuse come contratti offline; l'app R07 correttiva e installata
sulla nuova unita. Il collaudo Prototype 1 del 29 ottobre copre i percorsi
indicati nel documento applicazione. Seguono completamento Linux/hardware, funzioni app,
server integrato con l'app e qualifica di produzione, secondo la [roadmap](prototype-roadmap.md).

Molti percorsi periferici hanno prove live, ma LTE e difetti residui restano
aperti e il sistema integrato non e qualificato per produzione. Sulla nuova
radio scroll7 sono riusciti foto VGA e WAV, riletti dopo POR: il blocco iniziale
p4 e superato. La Camera ha ancora un difetto Runtime PM/CSI dopo POR;
ricezione DAB e video Browser avanzato hanno limiti distinti.
R07 ha confermato Home silenziosa, FM udibile, scansione e cache persistente
FM ricaricata, Stop e arresto app confermati nei percorsi provati. I nomi RDS
non sono ancora disponibili: il T4B ha risposto NAK al PS su due frequenze.
DAB ricezione/audio, CD e i casi non eseguiti restano aperti. Consolidamento9 e il riferimento
offline; scroll7 resta il rollback.
[Stato per funzione](peripheral-status.md) e [sistema/recupero](linux-6.18/application.md)
restano le autorita per evidenze, unita, artefatti e procedure.

Il prodotto conserva le funzioni locali senza server/account. Aggiornamenti
ordinari della sola app, scelti dall'utente in Impostazioni; cataloghi/dati
aggiornati durante l'uso connesso. Server e telemetria sono pianificati.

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
