# Applicazione Radio4G

Questa directory contiene l'app LVGL per la radio e il simulatore PC.
Lo stato funzionale e i limiti sono nel [documento UI](../../docs/research/ram-test-6.18/prototype_ui.md).

| Directory | Responsabilita |
| --- | --- |
| `ui/` | Schermate, componenti, tema e touch |
| `core/` | Modello applicativo, player e input |
| `services/` | Protocolli, cataloghi, decoder e backend simulati |
| `platform/` | Integrazione Linux/SDL, audio, rete e persistenza |
| `camera/`, `microphone/` | Acquisizione, archivi, servizi e bundle dedicati |
| `persistent/` | Boot, aggiornamento, dati, installazione e recupero |
| `tests/` | Verifiche applicative e contratti hardware simulati |
| `cmake/`, `font-tools/` | Configurazione build e strumenti font |

## Comandi principali

Da Linux/WSL con dipendenze predisposte:

```sh
bash tools/prototype-ui/build.sh        # simulatore e CTest
bash tools/prototype-ui/run.sh          # avvio simulatore
bash tools/prototype-ui/build-linux.sh  # binario ARM
```

`RADIO_UI_BUILD_DIR` sceglie una directory di compilazione esterna ai
sorgenti; `RADIONOVELLI_BUILD_ROOT` sceglie il workspace Linux.
Dipendenze locali in `firmware/ui-prototype/deps/`: non sono una cache
da eliminare insieme alle vecchie compilazioni.

Gli script `package-*.py` confezionano artefatti diversi: RAM, sistema
persistente, Bluetooth e dati U27. Non sono versioni intercambiabili dello
stesso comando. Prima di usarli consultare `--help` e il documento del modulo.
Gli script diagnostici non sono comandi di build e possono accedere alla radio.

## Confini del sorgente

Output, catture e bundle vanno sotto `firmware/`, fuori Git. Conservare
i percorsi attuali finche builder e packager li usano; una rinomina della
directory applicativa richiede una migrazione e una build dedicate.
Le baseline hardware separate restano in [ram-test-6.18](../ram-test-6.18/README.md).
Immagini e riferimenti per U30 restano in
[ui-wireframes](../../docs/research/ram-test-6.18/ui-wireframes/).
