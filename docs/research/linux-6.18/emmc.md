# eMMC

## Hardware e identita

Dispositivo nativo USDHC3, osservato `/dev/mmcblk2`, modello `8GSD4R`, circa
7,28 GiB; non confondere con microSD USB. Nuova unita CID
`150100384753443452137d1358903400`: p10 ext4 2 GiB, p4 ext4 3616 MiB.
Identita/UUID/hash e geometria da riconfermare con il
[record operativo](application.md#spazio-p10-e-gestore-delle-release-preparazione-offline).
Non assumere device node o UUID da un'altra radio.

## Percorsi live qualificati

Vecchia unita U26/U28a: boot Linux/app p10, update seriale e rollback;
U27: preferenze/reti/bond dopo POR. Nuova unita: boot ponte e scroll7,
p4/p10 RO fuori transazione, dati di prova invariati dopo POR; foto/WAV
riaperti dopo POR. Il resize ha preservato hash delle aree non coinvolte,
ma i dati p4 precedenti sono stati sacrificati con autorizzazione, senza
backup esterno. Non e una procedura da ripetere per un bug applicativo.
Rescue RAM indipendente da p10 provato dopo resize, eMMC non montata,
`e2fsck -fn` p4/p10 puliti. P6 non contiene il vecchio rescue Linux.

## Percorso di regressione e recupero

Prima cattura, identita/layout, mount e hash; distinguere app, archivio dati
e boot. Riutilizzare manifesti e comandi esatti del record operativo, senza
copiarli in un secondo runbook divergente. Il rollback deve essere compatibile
con geometria e dati: v15 originale non lo e automaticamente.
Le procedure RAM non montano eMMC; persistenza richiede lock, spazio, commit,
sync, ritorno RO. Errori/quote/fault e durabilita completa restano aperti.
Nessuna scrittura, fsck correttivo, resize o modifica U-Boot implicita.

## Sorgenti e prove

`tools/prototype-ui/persistent/`; [sistema e recupero](application.md#sistema-persistente-e-recupero),
[U27](application.md#persistenza-e-connessioni-u27),
[scroll7](application.md#youtube6-con-barra-laterale-scroll7-offline).
Questi record conservano comandi, SHA, catture e transazioni specifiche;
il gestore release host e le modifiche R05 non sono qualificati dal solo test PC.
