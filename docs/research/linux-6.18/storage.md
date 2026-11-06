# Storage, microSD e CD

## Riesame item=3 offline, 6 novembre 2026

La cattura `2026-10-20-scroll7-2gib-boot/readable.log`, righe 3988-3994,
mostra 54 elementi, item=2 MP3 48 kHz/30 s riuscito e item=3 a zero frame.
Non contiene path, formato o hash dell'item=3; la ripetizione delle righe
4003-4008 non aggiunge identita. Non e possibile attribuire il difetto al
decoder o identificare i byte del file da questa cattura. Requisito aperto:
recuperare il file/index storico o mantenere esplicito il limite al freeze.


## Stato corrente e lavoro di prodotto

Il correttivo offline successivo al 3 novembre separa attesa media MMC,
TOC, CD-DA e PCM; non cambia formato audio o geometria/storage. La prova
traccia 03 >=180 s e riuscita sul candidato Browser/MMC. Diagnosi e risultati nel [documento ottico](optical.md#diagnosi-offline-dopo-il-live-del-3-novembre-2026).

Sulla nuova radio scroll7 sono riusciti CD/TOC/eject e microSD exFAT RO con
54 file, WAV e un MP3 udibili. R07 aggiunge seek, Stop e rimozione/reinserimento
riferiti dall'utente. Il vecchio zero-frame resta aperto: diagnosi prima del
freeze L04, eventuale correzione app/decoder in F02. DVD dati/video e F09.

Fase corrente offline: [roadmap](../prototype-roadmap.md) e
[matrice periferiche](../peripheral-status.md) distinguono obiettivi e prove.
Le procedure e gli artefatti sotto conservano il proprio perimetro storico;
non autorizzano nuove connessioni o promozioni hardware.

## Integrazione applicativa

Sistema eMMC e recupero sono nel [documento UI](application.md#sistema-persistente-e-recupero).
U16/U17 e le baseline RAM restano acquisiti. Sulla nuova radio scroll7 CD e
microSD hanno anche prove applicative: TOC 14 tracce, Play ed espulsione fisica;
54 file SD indicizzati, WAV e un MP3 di 30 s ascoltati. Non estendere il risultato
all'altro item fallito; i controlli R07 sopra hanno evidenza distinta. Nessuna scrittura SD.
[Limiti e gate applicativi](application.md#media-rete-e-bluetooth).
Le procedure RAM sotto conservano il vincolo eMMC non montata; identita e
percorsi device sono quelli delle rispettive sessioni, da riconfermare live.

## microSD

Identita, ram12 e procedura in [microSD](microsd.md).

## Lettore ottico

Identita, ram11l e procedura in [lettore ottico](optical.md).

## Sorgenti mantenuti

- `block-readonly.c`: impone e verifica il flag kernel read-only;
- `microsd-probe.sh`: identita, topologia e metadati senza mount;
- `microsd-read-test.sh`: mount restrittivo, doppio SHA-256 e smontaggio;
- `microsd-cleanup.sh`: cleanup storage/USB e verifica finale;
- `optical-control.c`: status, eject e close MMC;
- `optical-probe.sh`: identita e topologia read-only;
- `cd-audio-extract.c` e `cd-audio-export.sh`: WAV RAM e trasporto seriale;
- `cd-audio-approve.sh`: gate umano dopo ascolto PC;
- `cd-audio-pcm.c`: lettura CD-DA e scrittura TinyALSA diretta;
- `cd-audio-dry-run.sh`: route con amplificatore spento;
- `cd-audio-play.sh`: playback speaker fail-closed;
- `dvd-read-test.sh`: futura lettura DVD dati, read-only;
- `optical-cleanup.sh`: stato sicuro completo.

Il vecchio `cd-audio-read.c` e stato eliminato: duplicava l'estrazione raw ed e
stato sostituito dal WAV verificabile. Gli artefatti e le catture precedenti
restano sotto `firmware/` come evidenza, non come procedura corrente.

## Estensioni fuori dal collaudo fondamentale

I percorsi microSD e CD audio richiesti sono chiusi. Restano separati, fuori
dal vecchio gate e non qualificati (DVD ora pianificato in F09):

- lettura di un DVD dati ISO9660/UDF con `dvd-read-test.sh`;
- scrittura CD-R/RW o DVD registrabile;
- DVD-Video sul display, da tentare soltanto dopo la lettura DVD dati.

## Evidenze

- `firmware/evidence/serial/2026-09-23T-module4-ram11j-optical-1v8/`:
  enumerazione J8, inserimento/eject/reinserimento e lettura CD-DA;
- `firmware/evidence/serial/2026-09-24T-module4-ram11k-optical-direct-pcm-resume/`:
  byte-swap errato e statico forte, chiuso con power-cycle manuale;
- `firmware/evidence/serial/2026-09-24T-module4-ram11l-optical-safe-cdda-coldboot/`:
  cold boot, WAV, tre gate, playback su entrambi gli speaker e cleanup; include
  `MANIFEST.sha256` e il WAV verificato.
- `firmware/evidence/serial/2026-09-24T-module4-ram12-microsd-readonly-coldboot/`:
  cold boot RAM, reader assente/presente, lettura exFAT e doppio hash;
- `firmware/evidence/serial/2026-09-24T-module4-ram12-microsd-readonly/`:
  trasferimento seriale, WAV PC, cleanup e secondo POR interrotto in U-Boot;
  include `MANIFEST.sha256`.

## Nuova radio: CD e microSD nel bundle integrato

Il 18 ottobre microSD exFAT RO, 54 file e WAV 48 kHz sono stati osservati;
ascolto confermato dall'utente. Il salvataggio preferenze falliva per music_tab=4:
repair5 conserva il fix <=4 e verifica rilettura da processo nuovo e corruzione.
Persistenza dopo POR ancora aperta. CD inserito: stato 7 senza TOC; Eject
non apriva il fd chiuso dal refresh fallito, errno=0 non era un errore ioctl.
Repair5 riapre il drive per Eject senza dipendere dal TOC e registra la fase
precisa del fallimento TOC. Test host passato; causa TOC, eject fisico e
ascolto richiedono prova live. [Piano](application.md#bundle-integrato-repair5-offline).
