# Bluetooth: stato e procedura RAM

## Stato

Il percorso Bluetooth del WL1837MOD e verificato live con `ram13q` in un POR
completo:

```text
WL1837MOD -> UART3 PIO/RTS-CTS 3 Mbit/s -> HCI BR/EDR+LE
          -> BlueZ 5.85 -> BlueALSA 4.3.1 A2DP Source -> Beats Fit Pro
```

Sono verificati identita HCI, firmware TI, discovery con RSSI, bond persistente,
SDP Audio Sink, trust, A2DP stereo per 60 s, reconnect, coesistenza Wi-Fi per
120 s, regressione FM/audio e cleanup completo. L'utente ha confermato i canali
sinistro e destro sia nel test A2DP sia durante il traffico Wi-Fi.

Il collaudo end-to-end ram13q e riuscito da POR ed e stato accettato
esplicitamente dall'utente come chiusura del Modulo 5.

## Risultato live ram13q

La parola "persistente" riferita al bond della prova ram13q indica la sua
conservazione nel filesystem RAM durante la sessione, non dopo POR/eMMC.
La persistenza dopo riavvio appartiene a U27.

- controller pubblico `3C:A3:08:C8:6F:27`, version `10`, manufacturer TI `13`;
- UART3 in PIO con RTS/CTS hardware a 3 Mbit/s, firmware
  `TIInit_11.8.32.bts`, BR/EDR e LE;
- current settings prima del pairing:
  `powered bondable ssp br/edr le secure-conn`; `Pairable: yes`;
- tre discovery coerenti delle `Beats Fit Pro` `F0:D3:1F:3D:29:F7`, classe
  `0x00240418`, RSSI live `-51`, `-55` e `-53` dBm;
- `Bonded`, `Paired`, `Trusted` e `Connected: yes`, link key persistente in RAM,
  SDP completo e Audio Sink `0000110b-0000-1000-8000-00805f9b34fb`;
- PCM `/org/bluealsa/hci0/dev_F0_D3_1F_3D_29_F7/a2dpsrc/sink`, tono stereo
  48 kHz per 60 s e reconnect senza nuovo pairing;
- coesistenza su WL1837: WPA2-PSK/CCMP, DHCP `10.0.0.12`, DNS e 23 ping Internet
  senza perdita durante 120 s di A2DP; audio L/R confermato dall'utente;
- dopo cleanup Bluetooth il Wi-Fi ha ancora completato 3 ping su 3;
- regressione a 99,6 MHz con `Play FM`, volume T4B 2, speaker raw 16/16,
  `STEREO=3`, hold 15 s e cleanup inverso;
- eMMC mai montata; fine prova con `BT_EN` al pull-down, `hci0` assente, nessun
  daemon o modulo Wi-Fi residuo, amplificatore/T4B/DVD sicuri e `tainted=0`.

## U21: integrazione UI Bluetooth

La pagina Impostazioni -> Bluetooth e implementata con backend asincrono e
adattatore D-Bus BlueZ/BlueALSA: discovery, pairing, connessione A2DP Source,
disconnessione e rimozione selettiva con conferma. **Installata e verificata
live nel percorso principale; i gate di errore restano aperti.** Le prove ram13q sopra non
certificano questa integrazione ne la persistenza dei bond dopo POR.
Dipendenze U05/U08; nessuna subordinazione ai gate U18-U20, ancora aperti.
U22 routing/selettore uscite e U27 persistenza restano fuori perimetro.

Sono riusati i daemon 5.85/4.3.1 presenti nell'initramfs U28a archiviata.
Il preflight live U21 ha confrontato i nove hash runtime del bundle con i
file della radio; tutti coincidono.
La UI usa connessione bus privata e agent non-default NoInputNoOutput,
limitato al pairing locale selezionato e al sender BlueZ corrente. Rifiuta
PIN/passkey/numeric comparison invece di accettarli automaticamente.
UUID assenti prima del pairing non escludono il device; dopo SDP occorrono
ServicesResolved e Audio Sink. Connessione confermata da link e PCM
BlueALSA Source del selezionato; nessun PCM viene aperto per riprodurre.
Lo stack deve esporre soltanto A2DP-source: altri profili lo rendono
indisponibile alla UI. Non si accetta audio dal telefono.

Il helper esterno `tools/prototype-ui/persistent/bluetooth-services.sh`
possiede i daemon tramite PID/starttime/exe; rifiuta processi estranei e
stop con UI attiva o dispositivi connessi. Il bus e il controller restano
attivi/bound; Wi-Fi, bond e collegamenti estranei non vengono ripuliti.
L'app rilascia soltanto agent/discovery propri; su annullamento puo
disconnettere il selezionato solo se il collegamento non preesisteva.
Gli esiti tardivi vengono riletti, i bond gia creati restano conservati;
cleanup non confermato blocca ulteriori operazioni e update.
Questi criteri applicativi sono diversi dal cleanup RAM congelato sotto.
Nessun unbind/rebind, nessun reset WL1837 o cancellazione globale dei bond.

Verifiche PC/ARM-QEMU: contratti di stato e annullamento, D-Bus reale privato
con daemon simulati, assenza servizi, autenticazione/timeout, agent estraneo,
SDP/PCM, profilo ricevente rifiutato, ownership e PID riciclati; simulatore
con touch e worker, navigazione durante discovery e mantenimento dell'audio
precedente. Regressioni offline FM/Wi-Fi/Web/CD/U18-U20 e decoder ARM incluse.
Non sono prove RF, acustiche, di coesistenza live, di latenza SoC o POR.

Artefatti locali in `firmware/ui-prototype/evidence-u21/`: bundle versionato,
`manifest.json`, `SHA256SUMS`, `RUNTIME-SHA256SUMS`, log e schermate.
Il pacchetto **non e app-only**: app ARM con client libdbus statico e helper
per avviare i servizi esistenti, da rieseguire dopo POR. Il helper resta
volatilmente in `/tmp`; sistema U28a e autoboot non cambiano. Bond in
`/var/lib/bluetooth` RAM, nessuna persistenza U27 implicita.
Release finale `bundle-u21-r2.tar.gz`, SHA-256
`1febde91225d548207e402dacab7c9f6e7f47e1794b9a4da829693942871b023`.
App ARM `bundle-u21-r2/radio4g-ui`, SHA-256
`6f6ea885f17bf4ec031eef4e7ccad8009f4e9f6d7d28e97cc8a2d3a0e214695e`.
La prima cartella `bundle-u21` e una candidata superata, da non installare.
Il helper usa `--bt-run` del binario U21 per i timeout, poiche il BusyBox
installato non ha l'applet timeout. Conservare la copia app verificata
in `/tmp` se occorre fermare i servizi dopo il rollback a una app precedente.

Procedura concreta di installazione, rollback e prove live nel
[piano U21](prototype_ui.md#procedura-di-installazione-e-collaudo-u21-con-gate-residui).
Nella prova live U21, `bundle-u21-r2` e stato installato via COM8 con SHA app
`6f6ea885...14695e`; il helper `/tmp/bluetooth-services.sh` ha restituito
`U21_SERVICES_READY source_only=1`. Dalla UI sono riusciti ricerca, pairing,
connessione, disconnessione/riconnessione, perdita link rilevata dopo un
ritardo, Dimentica annullato e confermato e nuovo pairing delle Beats Fit Pro
`F0:D3:1F:3D:29:F7`. BlueZ ha mostrato Paired/Connected e UUID Audio Sink;
BlueALSA ha esposto `/a2dpsrc/sink`. Le 48 righe di ricerca erano quasi tutte
nomi-indirizzo, mentre Beats aveva il nome corretto. Lo stop/start della sola
app ha prodotto `UI_BLUETOOTH_CLEANUP confirmed=1` e ha preservato bond,
link e PCM. Con Beats collegate, Wi-Fi ha ottenuto IP, ping 3/3 e Web e stato
ascoltato dagli speaker interni; questo prova coesistenza, non audio BT.
Stato finale: UI e servizi attivi, Beats collegate, p10 `ro`, `tainted=0`.
Catture `firmware/evidence/serial/u21-live*` con hash in
`firmware/evidence/serial/SHA256SUMS.txt` (fuori Git).

Restano da indurre live cancel durante Pair, device non raggiungibile/rifiuto,
secondo bond per dimentica selettiva, servizio indisponibile e helper stop;
nessun POR o persistenza bond U27 e stato provato. Il log BlueALSA segnala
storage `/usr/var/lib/bluealsa` assente, senza impedire il PCM osservato;
verificarne l'effetto su volume/codec quando U22 apre il flusso. Confidenza
alta nel percorso principale osservato, moderata nei gate residui.
L'utente ha precisato il requisito U22: con cuffie connesse, Web e CD devono
suonare nelle cuffie e non negli speaker; FM segue la prova PCM T4B. Il
collegamento U21 non equivale alla verifica di quel routing.

## Artefatto ram13q

Directory locale:
`firmware/ram-test-6.18/artifacts-ram13q-bluetooth-bondable/`.

| File | Byte | Dimensione bootz | CRC32 U-Boot | SHA-256 |
| --- | ---: | --- | --- | --- |
| `zImage` | 4.824.752 | `0x00499eb0` | `1a80f534` | `766b72f1b7d2858c7fcbe483205ef3ad40524f7e1ee05b6ba39dd4c939d4ea0d` |
| `initramfs.cpio.gz` | 13.810.571 | `0x00d2bb8b` | `ad71a53c` | `8d12ce7a6973f27f8685af52a72ec940456d43133d882f39a7e027b4d344cdf7` |
| `board.dtb` | 38.147 | `0x00009503` | `e76bbac1` | `2cd613c87928c3ac28d5fb6b61e6a038c843b12220f8f20d438f52666037a47b` |
| `kernel.config` | 91.154 | - | `4e3ba7a9` | `e1ea4320cef1de874eb40ea98672258ce0bd935e6d2ff74fe6e713115704657c` |

zImage, DTB e configurazione kernel sono quelli verificati live. Nel cpio
ram13q cambiano soltanto `bluetooth-start.sh`, `bluetooth-scan.sh` e
`bluetooth-pair.sh`; due packaging indipendenti hanno prodotto output identico
byte per byte. Dopo la prova e stato corretto nel
sorgente soltanto il commento di `bluetooth-cleanup.sh` che suggeriva il rebind
nello stesso boot; comandi, comportamento e artefatto live restano invariati.

Comando verificato:

```text
setenv bootargs 'console=ttymxc3,115200n8 earlycon rdinit=/init'
bootz 0x12000000 0x12c00000:0x00d2bb8b 0x18000000
```

## Configurazione necessaria

- `BT_EN` attivo alto su GPIO6_IO31 con pull-down sicuro;
- l'OE attivo basso dei traslatori U65-U68 usa il segnale SoM separato
  `TRASLATOR BT_3V3`, con pull-down locale: non coincide con `BT_EN` e non
  richiede modifiche hardware;
- UART3 `/dev/ttymxc2` in DCE: TX/RX scambiati sui pad D24/D25, RTS/CTS nel
  verso storico sui pad D31/D23, PIO e `max-speed = <3000000>`;
- figlio serdev `ti,wl1837-st`; nessuna attivazione di AUD5;
- `CONFIG_NVMEM=y` e `CONFIG_NVMEM_SYSFS=n`, senza `nvmem-cells`: il controller
  usa il BD_ADDR pubblico di fabbrica e non entra in `HCI_UNCONFIGURED`;
- BlueZ, D-Bus, SBC, ALSA e BlueALSA A2DP Source; directory
  `/var/lib/bluealsa` creata prima del daemon;
- dopo `power on`, `btmgmt --index 0 bondable on` e rifiuto del test se i
  current settings non contengono `bondable`.

Bluetooth e Wi-Fi condividono il WL1837 e l'antenna primaria `RF_ANT1`; per
questo la prova contemporanea A2DP/Wi-Fi resta parte della procedura.

Queste scelte non modificano UART5/T4B, TinyALSA, MAX98089 o la golden baseline
FM/speaker. L'audio A2DP passa su ACL/HCI UART, non sul bus PCM AUD5.

## Procedura breve

1. Da radio spenta, avviare una nuova cattura COM8 115200 8N1 con autostop
   U-Boot armato; trasferire i tre artefatti RAM e verificare i CRC.
2. Avviare con il comando sopra; controllare eMMC non montata, stati GPIO
   sicuri, processi assenti e `tainted=0`.
3. Eseguire:

```sh
bluetooth-start.sh
bluetooth-scan.sh 20 3
bluetooth-pair.sh F0:D3:1F:3D:29:F7
bluetooth-audio-test.sh F0:D3:1F:3D:29:F7 60
bluetooth-reconnect.sh F0:D3:1F:3D:29:F7
```

Lo scan campiona RSSI durante la discovery. Gli UUID sono un gate soltanto
dopo SDP. Mantenere le Beats in modalita pairing fino al completamento di
`bluetooth-pair.sh`; non disabilitare `bondable`.

4. Per la coesistenza creare `/run/wpa.conf` con permessi `0600`, senza eco o
   persistenza delle credenziali, quindi:

```sh
bluetooth-coexistence-test.sh F0:D3:1F:3D:29:F7 120
bluetooth-cleanup.sh F0:D3:1F:3D:29:F7
ping -c 3 -W 3 1.1.1.1
wifi-cleanup.sh
bluetooth-regression-test.sh 99600
```

5. Verificare eMMC non montata, `BT_EN` non richiesto con pull-down, `hci0` e
   processi assenti, Wi-Fi scaricato, GPIO audio/T4B/DVD sicuri e `tainted=0`.
   Dopo l'unbind Bluetooth serve un nuovo POR; non fare rebind nello stesso boot.

Il cleanup rimuove il bond locale e disconnette le Beats. Non eseguire
`saveenv`, flash, mount eMMC o DAB ClearDB.

## Evidenze e limiti

- cattura che ha intercettato U-Boot:
  `firmware/evidence/serial/2026-09-27T-module5-ram13q-bluetooth-bondable-live/`;
- sessione live completa:
  `firmware/evidence/serial/2026-09-27T-module5-ram13q-bluetooth-bondable-live-retry/`;
- entrambi i percorsi contengono `MANIFEST.sha256`; la password Wi-Fi non e
  presente nei comandi o nel transcript;
- sorgenti riproducibili: `tools/ram-test-6.18/bluetooth/`.

Fuori dal percorso qualificato restano profili diversi da A2DP Source, qualifica
RF/throughput e endpoint diversi dalle Beats Fit Pro.
