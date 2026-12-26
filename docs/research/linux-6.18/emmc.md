# eMMC

Per l'unità del 19–20 dicembre usare [CID, UUID, slot e recupero](application.md#orientamento-e-identita-corrente).
L'OTA di dicembre ha aggiornato la sola app. Le misure di resize sotto appartengono all'unità precedente.

## Hardware e identita

Dispositivo nativo USDHC3, osservato `/dev/mmcblk2`, modello `8GSD4R`, circa
7,28 GiB; non confondere con microSD USB. Unità storica del 6 dicembre, CID
`150100384753443452137d1358903400`: p10 ext4 da 2,5 GiB
(5242880 settori), p4 ext4 da 3104 MiB nel [profilo di build](../../system/storage.md). Il resize di p10 è stato verificato
al boot dopo POR; p4/p10 sono tornate RO anche dopo l'OTA app-only.
Per UUID, hash, geometria e recupero usare il
[record operativo](application.md#stato-corrente-della-radio-di-sviluppo-6-dicembre-2026).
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
Il 6 dicembre lo slot salvato era `p4-aa3e6c84d2ac3793`. L’app
`openssl-pthread-2` e il predecessore `openssl-pthread-1` sono stati riletti
dopo POR. Il rollback app è distinto dal rollback del sistema.

## Consolidamento transazioni offline del 19 dicembre

La candidata `consolidation-1` usa lo stesso contratto di esito per p4 e
p10, con lock e controlli d'identità distinti. I lettori Camera/Microfono
acquisiscono un lock condiviso p4 per il tratto di lettura. Il writer
attende fino a circa un secondo per il lock file prima del remount;
il lettore rinuncia se p4 è occupata. Un marker volatile nel lock p4
precede il remount RW e si cancella dopo sync e verifica RO riuscite;
un writer interrotto o un esito incerto impedisce nuove scritture per
il boot corrente. La chiusura usa `syncfs` del volume interessato, con
`fsync` dei file e directory conservati. `MEDIA_END` registra durata,
sync, RO ed esito del commit.

p10 conserva `preferences.v1` ed `equalizer.v1` separati e compatibili
con le versioni precedenti. Il runner risparmia il commit del record
invariato e mantiene il debounce di due secondi; se cambiano entrambi,
i due commit hanno esiti distinti e il salvataggio complessivo è
confermato solo se tutti i record richiesti sono riusciti. I guasti
prima della pubblicazione, il rename con sync incerta, lo spazio
insufficiente e la contesa sono distinti nei risultati e nei log.

Fixture host con mount simulato: identità/lock, contesa temporanea,
spazio insufficiente, guasti di pubblicazione/sync/RO, rifiuto di
nuovi writer p4 anche dopo l'uscita del processo. Test di scrittura
dei record con ENOSPC e guasti di fsync prima/dopo rename, preservando
la generazione leggibile. R07/R06 PASS offline; le misure di sync e
durabilità reale su eMMC richiedono il successivo collaudo.
[Gate e prossimo test](application.md#consolidamento-offline-del-19-dicembre-2026).

## Percorso di regressione e recupero

Prima cattura, identita/layout, mount e hash; distinguere app, archivio dati
e boot. Riutilizzare manifesti e comandi esatti del record operativo, senza
copiarli in un secondo runbook divergente. Il rollback deve essere compatibile
con geometria e dati: v15 originale non lo e automaticamente.
Le procedure RAM non montano eMMC; persistenza richiede lock, spazio, commit,
sync, ritorno RO. Errori/quote/fault e durabilita completa restano aperti.
Nessuna scrittura, fsck correttivo, resize o modifica U-Boot implicita.

## Sorgenti e prove

`app/packaging/persistent/`; [sistema e recupero](application.md#sistema-persistente-e-recupero),
[U27](application.md#persistenza-e-connessioni-u27),
[scroll7](application.md#youtube6-con-barra-laterale-scroll7-offline).
Questi record conservano comandi, SHA, catture e transazioni specifiche;
il gestore release host e le modifiche R05 non sono qualificati dal solo test PC.
