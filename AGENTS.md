# Radio4G Agent Instructions

## Obiettivo

Portare rapidamente la Radio4G a un prototipo Linux con tutte le periferiche utili funzionanti, mantenendo invariato l'hardware. Il lavoro deve partire dalle prove gia riuscite e aggiungere una periferica alla volta senza regredire i percorsi validati.

La baseline RAM Linux 6.18 per antenna FM, Keystone T4B, MAX98089, amplificatore e speaker e patrimonio operativo, non un tentativo storico. Leggere prima:

1. `README.md`;
2. `docs/research/README.md`;
3. `docs/research/peripheral-status.md`;
4. `docs/research/prototype-roadmap.md`;
5. l'indice `docs/research/ram-test-6.18/README.md` e il documento del modulo interessato.

## Priorita alla ripresa: Linux su eMMC

La prossima implementazione richiesta e **U26 -> U28a**, prima di riprendere
U10 o nuove funzioni UI. Seguire `docs/research/ram-test-6.18/prototype_ui.md`:
identificazione del target e recupero, poi kernel/initramfs/DTB e userspace persistenti
con tutte le periferiche gia validate, app aggiornabile separatamente via
seriale e regressioni documentate. Le scritture eMMC sono esplicitamente
autorizzate per questa fase; non eseguirle durante la sola pianificazione.
Riutilizzare il Linux 6.18 gia sviluppato, con avvio automatico Linux/UI.
L'utente autorizza la sovrascrittura senza backup della sola partizione
attualmente dedicata all'app Linux, da identificare prima delle scritture;
non estendere la cancellazione ad altre aree. Le modifiche mirate alla
configurazione persistente U-Boot sono autorizzate; conservare il bootloader
e registrare la configurazione precedente per recupero. Le procedure
RAM congelate mantengono i propri vincoli; la fase persistente ha criteri
propri di mount, sync e arresto sicuro. Non promuovere U10 con l'installazione.

## Autorita delle fonti

- `hardware/`: schemi, BOM, fabbricazione e meccanica originali; non rinominare o modificare.
- `firmware/`: firmware originale, artefatti RAM, riferimenti vendor e catture live locali; escluso da Git e da non alterare senza uno scopo esplicito.
- `firmware/evidence/serial/`: sessioni selezionate con manifesto SHA-256.
- `docs/research/`: documenti canonici sintetici e procedure RAM separate per modulo.
- `tools/`: sorgenti riproducibili per build, diagnostica e cattura.

Separare sempre progetto, popolazione prevista, unita osservata, descrizione firmware e comportamento live. Se le fonti non rispondono, segnare l'incognita; non inventare compatibilita o fatti hardware.

## Golden baseline FM e speaker

Non modificare o reinterpretare senza una nuova prova contraria:

- `CONFIG_COMPAT_32BIT_TIME=y`;
- UART5 a 115200 8N1 in PIO, senza `dmas` e `dma-names`;
- patch TinyALSA SYNC_PTR;
- sequenza T4B Reset/Ready/versione con attese reali;
- FM tramite `STREAM_Search Forward`, non `DABAutoSearch`;
- T4B volume 2, speaker raw 16/16 per nuovi ascolti;
- routing T4B INB1/INB2 verso i mixer speaker;
- sequenza power/fault/unmute e cleanup inverso;
- stato sicuro e `tainted=0` a fine prova.

I risultati DAB negativi non svalutano il percorso FM/audio gia verificato.

## Metodo di bring-up

- Partire dall'ultima baseline che preserva i percorsi gia verificati. Usare modifiche circoscritte o, per moduli interdipendenti, una patch integrata preparata offline con stati sicuri.
- Preferire boot interamente in RAM, cattura seriale attiva e storage interno non montato.
- Verificare identita, driver, funzione minima, ripetibilita e cleanup.
- Promuovere una periferica soltanto dopo output osservabile live; DTB o probe non bastano.
- Non flashare, non usare `saveenv`, non scrivere eMMC e non cambiare hardware senza richiesta esplicita.
- Non eseguire automaticamente la sonda DAB ClearDB: modifica il database interno del tuner.
- Conservare firmware, log, build, identificativi e materiale riservato sotto `firmware/`, fuori Git.

## Disciplina documentale

I cinque Markdown al primo livello di `docs/research/` restano sintetici; `docs/research/ram-test-6.18/` contiene un indice e un documento operativo per modulo. Aggiornare il documento pertinente e la matrice periferiche; non creare diari, handoff, review datate o documenti paralleli.

Prima di concludere:

- riesaminare il diff completo;
- controllare link e riferimenti eliminati;
- eseguire verifiche proporzionate al rischio;
- dichiarare cosa e stato verificato live e cosa no;
- riportare contraddizioni, confidenza e prossimo test discriminante piu semplice.
