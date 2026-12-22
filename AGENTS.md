# Radio4G: istruzioni operative

## Obiettivo e priorita

- Prodotto su hardware originale invariato: Linux 6.18, app C/LVGL (backend locale e frontend), server pilota Python/Django nella stessa repo.
- Funzioni locali indipendenti da server/account. Aggiornamenti ordinari della sola app scelti dall'utente, rollback manuale; cataloghi aggiornati durante l'uso connesso.
- Fase attuale: consolidamento della release pilota e qualifica per funzione. R01–R07 conclusi offline. Riutilizzare i gate di regressione sulle modifiche. App, Linux e servizi connessi hanno prove integrate parziali.
- Seguire [roadmap](docs/research/prototype-roadmap.md) per priorita, gate, stack server e requisiti; non riproporre installazione iniziale o bring-up gia riusciti.

## Fonti da consultare

- Partire da [README](README.md), [indice ricerca](docs/research/README.md) e [matrice periferiche](docs/research/peripheral-status.md).
- Per identita, geometria, installato/candidato e recupero: [sistema/UI](docs/research/linux-6.18/application.md); non dedurli dal nome del bundle.
- Per sviluppo: [app e comandi](app/README.md); per hardware: [indice Linux](docs/research/linux-6.18/README.md) e documento del modulo.
- `hardware/` e invariato; `firmware/` contiene firmware, dipendenze, build, identificativi e catture fuori Git. Non alterarlo senza uno scopo esplicito.
- Per il [server](server/README.md) usare stato e credenziali di test separati. Verificare compatibilità con i client installati, risposte vuote, errori e indisponibilità. Non includere segreti, token o registrazioni personali nelle evidenze.

## Architettura e metodo

- Linux: `tools/ram-test-6.18/` e integrazione persistente; app: `app/`; server: `server/`. Il codice applicativo vive solo in `app/`. Generare i comandi storici tramite `python3 app/verification/legacy_commands.py --write` e verificare con `python3 app/verification/check-layout.py`.
- In `app/src/`: `core/` dominio, `application/` coordinamento, `services/` protocolli, `platform/` adattatori/runner, `ui/` viste. Separazione logica, senza obbligo di processi distinti o API di rete.
- UI: intenzioni e snapshot, niente I/O hardware/storage o join. Dominio/coordinamento indipendenti da LVGL/piattaforma; `linux_main.c` compone senza accentrare policy.
- Ownership, generation, Stop/cancel e cleanup comuni; distinguere accettazione, completamento, commit e rilascio. Timeout non significa worker terminato.
- Seguire [architettura e migrazione](app/ARCHITECTURE.md). Migrare un percorso alla volta, separando refactoring e feature; attribuire i difetti al livello corretto e preservare i comportamenti validati.
- Usare Ubuntu 24.04, builder canonici e `RADIONOVELLI_BUILD_ROOT`; per il checkout nativo seguire [la guida di trasferimento](docs/trasferimento-windows-ubuntu.md). Test pertinenti, confini, host/ARM/QEMU e fault transazionali secondo il rischio.
- UI 1024x600: Home silenziosa, focus distinto dall'ascolto, Stop prioritario, wake senza autoplay. Test offline/probe/bundle non qualificano hardware o durabilita.

## Radio e invarianti

- Fase offline: nessuna connessione, POR, flash, `saveenv` o scrittura eMMC senza richiesta esplicita; nessuna estensione implicita a partizioni o ridimensionamenti.
- Per prove autorizzate verificare unita, layout e recupero; preferire diagnostica RAM con cattura seriale e storage non montato. Le baseline RAM restano senza scritture eMMC.
- Persistenza: identita, lock, spazio, commit, sync, ritorno RO e arresto sicuro; registrare U-Boot precedente. Preservare bootloader, p6, dati e rescue indipendente da p10.
- Sulla nuova unita p6 non contiene il vecchio rescue; v15 originale non e rollback presunto compatibile. Il blocco p4 Camera/Microfono iniziale e superato: consultare le prove scroll7.
- Golden audio: `CONFIG_COMPAT_32BIT_TIME=y`, UART5 PIO 115200 8N1 senza DMA, TinyALSA SYNC_PTR, T4B Reset/Ready/versione con attese reali e FM `STREAM_Search Forward`.
- T4B volume 2, speaker raw 16/16 per nuovi ascolti, INB1/INB2, power/fault/unmute e cleanup inverso; stato sicuro e `tainted=0`. Non reinterpretare senza nuove prove contrarie.
- Mai DAB ClearDB automatico; un limite DAB non annulla FM/audio. Hardware atteso, probe, conferma utente e misura live sono evidenze distinte: non inventare supporto.

## Documentazione e chiusura

- Aggiornare prima le prove nel modulo, poi la [matrice di qualifica](docs/research/peripheral-status.md#qualifica-del-prodotto). Per OTA registrare unità, slot, hash, versione precedente e risultato del riavvio se osservato. Separare candidata, pubblicazione, installazione e prova funzionale.
- Conservare versioni e identificativi in application.md. Aggiornare roadmap e indici quando cambiano priorità o fase, AGENTS.md quando cambiano metodo o invarianti. Usare riepiloghi sintetici, niente diari/handoff paralleli. Preservare il contesto delle prove storiche.
- Riesaminare diff e link, verificare in proporzione al rischio; dichiarare risultati offline/live, incognite, contraddizioni e prossimo test discriminante.
