# L01-L04: strumenti offline

Consegna offline verificata: candidato `p4-fac40b728d90e0a2`, R07/R06 e
riesame del pacchetto PASS. Il successivo staging e boot temporaneo live
sono riusciti; l'helper GPIO LTE installato ha fallito per nomi troncati
da debugfs. Il fix sorgente e stato verificato in RAM, senza aggiornare
il bundle. Riferimenti e hash finali nel documento canonico
[sistema/app](../../../docs/research/linux-6.18/application.md).
I contratti verificati non chiudono le milestone. La matrice `requirements.json`
separa implementazione, lacune e prove live. Nessun comando sotto apre la radio.

In WSL Ubuntu 24.04, dalla radice repository:

```sh
export RADIONOVELLI_BUILD_ROOT="$HOME/radionovelli-6.18"
python3 tools/ram-test-6.18/system-contract/verify.py \
  "$RADIONOVELLI_BUILD_ROOT/firmware/ui-prototype/l01-l04-NUOVO"
```

Il gate mirato compila/esegue conversioni, policy, backlight, I2C e RTC
su host, ASan/UBSan e ARM/QEMU; include helper PPP reale, simulazione modem,
gestore shutdown e confini. Conserva comandi, log, hash sorgenti e stabilita
del tree. `--full --chromium PERCORSO_LOCALE` aggiunge R07/R06 canonico.
Un PASS mirato non equivale a PASS R07/R06 o candidato pronto.

`inventory.py BUNDLE OUTPUT.json` verifica le componenti del manifesto
e inventaria initramfs, kernel config, moduli, firmware, librerie e servizi.
Il runtime Browser esterno resta un riferimento, non un file verificato
da questo comando. Le capacita future restano `NOT_VERIFIED`.

`manifest.py create|verify` richiede radice componente, manifesto esterno,
runtime ID e profilo hardware; rifiuta file aggiunti/mancanti/modificati,
symlink, path non sicuri e componenti diverse da `app/radio4g-ui` e `app/SHA256SUMS` nel profilo app-only v1.
Non sostituisce il contratto dati del gestore release.

`package.py` richiede baseline, gate R07 PASS, contratti PASS, riferimento
app current e suo hash esplicito. Confronta sorgenti correnti e doppie build
ARM, conserva kernel/DTB/Camera della baseline e ricompone l'initramfs.
Genera staging separato dal boot temporaneo; resta `deployable=false`
finche non sono verificate transazioni dello script emesso e recupero.
Non esegue staging e non modifica gli artefatti di input.

`rebase_current_app.py` riemette una consegna gia verificata quando la sola
app installata e avanzata: richiede gli hash espliciti di app precedente e
corrente, verifica i checksum di origine, aggiorna il riferimento rollback e
lo script di staging, poi ricrea checksum e payload deterministico. Due
emissioni identiche e `verify_delivery.py` hanno qualificato offline il
payload `ce06f02b...` usato nello staging live; il nuovo bundle resta
vincolato alle verifiche sul target.

`verify_delivery.py BUNDLE_A BUNDLE_B NUOVO_OUTPUT` verifica checksum,
manifesti, identita dei due archivi e fault dello script di staging emesso
su filesystem temporanei. Produce il riesame per requisito; un PASS riguarda
la consegna offline, mai il poweroff elettrico, il difetto microSD storico o
la qualifica hardware. Il campo `deployable=false` del pacchetto resta
conservativo: il rapporto esterno non autorizza attivazione o promozione.
Il packager include sorgenti e provenienza dei driver, tiene separati
predecessore installato e baseline di costruzione e verifica compatibilita
bidirezionale dei dati con il rollback esplicitamente indicato.

## Sonde per il futuro live

`radio4g-system-probe --contract` non apre dispositivi. Le altre opzioni
sono manuali, da eseguire solo nella campagna autorizzata:

- `--read-energy /dev/i2c-N 0x40|0x44|0x64`: bus identificato prima,
  registri ammessi, nessuna scansione o calibrazione scritta. Rifiuta indirizzi
  posseduti da driver; trasferimenti incompleti falliscono. Il registro status
  LTC2944 non viene letto, per non cancellare evidenze di allarme.
- `--camera-capabilities /dev/videoN`: query/enumerazione V4L2, nessun
  set formato, stream o rebind. I formati enumerati non provano acquisizione.
- `--optical-capabilities /dev/srN`: capability ioctl, nessun eject o
  lettura media. La dichiarazione DVD non prova playback o decoder.

La policy batteria non ha soglie di prodotto predefinite ed e disabilitata
senza calibrazione esplicita. Il suo intento usa lo shutdown applicativo
esistente; non comanda direttamente storage, alimentazione o PMIC.

## Copertura e discriminanti

`test_at_pty.py` esegue il vero helper integrato contro peer PTY, anche ARM:
risposte frammentate, URC, ERROR, timeout e falsi prefissi CONNECT. Il parser
integrato richiede righe terminali complete; l'harness RAM storico resta
invariato. Un OK identico tardivo non contiene un ID transazione: questa
ambiguita del protocollo non e risolta dal framing e resta limite esplicito.
`test_ports.py` usa sysfs sintetico e verifica parent unico, interfacce USB,
numero tty globale irrilevante e rifiuto di override non verificati.

`features.py` verifica il manifesto media ARM e registra protocolli/codec
abilitati, ownership delle dipendenze e prerequisiti delle feature. La sonda
PCM esistente `pcm-capture-probe` e presente nell'initramfs di riferimento;
riusarla solo in sessione esclusiva esplicita sul percorso INB1/INB2,
con configurazione e cleanup documentati. Non avvia tuner o routing BT.
