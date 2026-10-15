# Radio4G Agent Instructions

## Obiettivo

Portare rapidamente la Radio4G a un prototipo Linux con tutte le periferiche utili funzionanti, mantenendo invariato l'hardware. Il lavoro deve partire dalle prove gia riuscite e aggiungere una periferica alla volta senza regredire i percorsi validati.

La baseline RAM Linux 6.18 per antenna FM, Keystone T4B, MAX98089, amplificatore e speaker e patrimonio operativo, non un tentativo storico. Leggere prima:

1. `README.md`;
2. `docs/research/README.md`;
3. `docs/research/peripheral-status.md`;
4. `docs/research/prototype-roadmap.md`;
5. l'indice `docs/research/ram-test-6.18/README.md` e il documento del modulo interessato.

## Base persistente e priorita

Sulla radio precedente U26/U28a sono completate: Linux 6.18/UI si avviano da eMMC p10,
con app aggiornabile via seriale e rollback; U27 e collaudata per v1.
Non riproporre l'installazione iniziale come prossimo lavoro. Seguire
`docs/research/prototype-roadmap.md` e i limiti del modulo interessato.
Identita p10, layout e recupero sono in
`docs/research/ram-test-6.18/prototype_ui.md`.

Dal 15 ottobre 2026 il target e una nuova radio, CID eMMC
`150100384753443452137d1358903400`: Linux v15/Home avviano in autoboot
da p10, ma scatto Camera e registrazione Microfono sono bloccati dalla
verifica d'identita p4. L'initramfs installato conserva l'UUID binario p4
della radio precedente in UI, Camera e Microfono. Preparare e verificare il
fix coerente offline prima della prossima connessione; dettagli e stato
sicuro in `docs/research/ram-test-6.18/prototype_ui.md`. I collaudi U27 e
v15 di foto/WAV appartengono alla radio precedente, salvo indicazione
esplicita. Sulla nuova unita p6 non contiene il rescue Linux precedente.

Le autorizzazioni della fase persistente riguardano solo la partizione app
identificata e modifiche mirate all'ambiente U-Boot, con configurazione
precedente registrata. Conservare bootloader, p6 e altre aree;
nessun ridimensionamento o cancellazione estesa impliciti. Le procedure
RAM congelate restano senza mount/scritture eMMC; il sistema persistente
richiede transazioni, sync e arresto sicuro. Non promuovere nuove funzioni
per il solo fatto che siano incluse in un bundle installato.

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
