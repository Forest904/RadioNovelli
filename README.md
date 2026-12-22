# Radio4G

Radio4G è il progetto software per una radio costruita sull'hardware
originale. La radio usa Linux 6.18 e un'applicazione C con LVGL: FM, audio,
controlli e dati locali funzionano anche senza account o server. La stessa
repository contiene i servizi Python per cataloghi e aggiornamenti quando
è disponibile una connessione.

Qui convivono codice, strumenti di build e prove su hardware. Per sapere
cosa funziona davvero sulla radio, distinguiamo i test sul PC dalle misure
sul dispositivo e dalle conferme d'ascolto.

## Dove siamo

Il progetto è in fase di consolidamento della **release pilota**. Il
refactoring R01–R07 è chiuso offline. L'app e il server hanno già gestito
un aggiornamento firmato dal pannello. La qualifica per la distribuzione
resta aperta.

- [Ultima installazione documentata e recupero](docs/research/linux-6.18/application.md#orientamento-e-identita-corrente) per distinguere l'app in uso dalle modifiche successive.
- [Qualifica del prodotto](docs/research/peripheral-status.md#qualifica-del-prodotto) per verificare cosa funziona, su quale versione e quale prova manca.
- [Priorità di sviluppo](docs/research/prototype-roadmap.md#priorita-del-pilota) per scegliere il prossimo intervento.

## Come è organizzata la repository

| Percorso | Cosa contiene |
| --- | --- |
| [`tools/prototype-ui/`](tools/prototype-ui/README.md) | Applicazione, test, builder e strumenti per gli aggiornamenti della sola app |
| [`tools/ram-test-6.18/`](tools/ram-test-6.18/README.md) | Kernel, initramfs e prove Linux in RAM |
| `tools/serial/` | Cattura della console e trasferimento degli artefatti |
| [`server/`](server/README.md) | Servizi Python per cataloghi, pubblicazioni e funzioni connesse |
| [`docs/research/`](docs/research/README.md) | Stato verificato, roadmap, procedure e limiti per modulo |
| `hardware/` | Disegni e documenti dell'hardware originale, mantenuti invariati |
| `firmware/` | Firmware originale, dipendenze, build e catture locali, fuori da Git |

## Da dove iniziare

- Per orientarti nel progetto, leggi l'[indice della ricerca](docs/research/README.md) e la [roadmap](docs/research/prototype-roadmap.md).
- Per vedere quali periferiche sono state provate, consulta la [matrice dello stato](docs/research/peripheral-status.md). Ogni modulo rimanda alle proprie prove.
- Per lavorare sull'app, parti dalla [guida di sviluppo](tools/prototype-ui/README.md); per Linux e hardware dall'[indice dei moduli](docs/research/linux-6.18/README.md).
- Prima di intervenire sulla radio, leggi [identità, installazione e recupero](docs/research/linux-6.18/application.md). I test offline non sostituiscono il collaudo sul pannello.

Le build si fanno su Ubuntu 24.04 con i builder del progetto e
`RADIONOVELLI_BUILD_ROOT` per gli artefatti fuori dalla repository. La
[guida di trasferimento](docs/trasferimento-windows-ubuntu.md) descrive il
checkout nativo. Le modifiche all'app seguono i confini tra dominio,
coordinamento, servizi, piattaforma e UI descritti in [`AGENTS.md`](AGENTS.md).

La provenienza dell'archivio originale e dei firmware è registrata
nell'[indice della ricerca](docs/research/README.md#fonti-ed-evidenze). Le
catture storiche restano disponibili; lo stato corrente della radio si legge
nei documenti canonici qui collegati.
