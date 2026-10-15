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

## Bundle integrato v1

`build.sh` e `build-linux.sh` accettano opzioni CMake aggiuntive:
`-DRADIO_DEVICE_CID=<CID osservato> -DRADIO_MEDIA_UUID=<UUID p4 osservato>`.
Usare directory di build separate per unita. Il profilo genera un unico
header per UI, Camera e Microfono e `device-identity.json` nella build.
`--device-identity` nei tre eseguibili deve coincidere; il gestore app rifiuta
update/rollback della sola app con identita o API incompatibili.

`package-v1.py --app-build <build ARM> --target <JSON locale> --output <nuova directory firmware>`
ricompone la v15 con kernel/DTB conservati. Il JSON contiene `cid`, `p4_uuid`,
`previous_boot`, `previous_app_sha256` e `previous_system` (hash del trio
installato), da riconfermare live prima dello staging. Produce manifesti,
sorgenti, payload, staging p10 e comandi di boot temporaneo/recupero RAM.
Non seleziona il boot e non scrive p4/p6. Il rollback di sistema conserva
i dati, ma la v15 precedente della nuova radio non puo salvarli correttamente.
I test `media-identity-contract` e `tests/stage_v1_test.py` coprono rifiuto
di identita errata, volume dirty, hash errato e copia interrotta; la durabilita
e le funzioni hardware restano da collaudare sulla radio.

## Confini del sorgente

Output, catture e bundle vanno sotto `firmware/`, fuori Git. Conservare
i percorsi attuali finche builder e packager li usano; una rinomina della
directory applicativa richiede una migrazione e una build dedicate.
Le baseline hardware separate restano in [ram-test-6.18](../ram-test-6.18/README.md).
Immagini e riferimenti per U30 restano in
[ui-wireframes](../../docs/research/ram-test-6.18/ui-wireframes/).

RDS/telemetria della candidata v1: PS same-tune con retry, RadioText opzionale,
refresh anche senza cambiare frequenza; strength FM e qualita DAB native
lette senza retune e mostrate solo sulla card in ascolto. Valori non
calibrati: nessuna conversione in SNR/percentuale. SNR n/d e jack automatico
bloccato dal cablaggio documentato; vedere
[gate e prove](../../docs/research/ram-test-6.18/prototype_ui.md#fm-e-rds).

Cellulare v1: pagina Dati mobili, worker asincrono, uplink esclusivo e cleanup
in standby/arresto; modem spento al boot. APN volatile, PIN una volta per boot,
roaming disabilitato. `package-v1.py` aggiunge helper e PPP pinning senza
modificare kernel/DTB. `--cellular-apks` indica la cache verificata contenente
libcrypto3 (provider legacy richiesto). Test `cellular-contract` e
`cellular-shell-contract`; qualifica hardware ancora aperta.
Volume Bluetooth: attenuazione PCM comandata dalla manopola destra,
backend SOFTVOL esplicito e guadagno locale normalizzato ad ogni apertura.
