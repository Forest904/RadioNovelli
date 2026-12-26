# Bluetooth

Uscita audio provata con errore di riconnessione su C3. Ripetere dopo riavvio e qualificare separatamente ricezione e FM/DAB.

## Uscita PCM in stabilization-1

Un unico proprietario per processo protegge il figlio audio fra sorgenti.
Se la chiusura scade, PID ed errore restano registrati. Apertura e
arresto pulito richiedono conferma della terminazione. La generazione
impedisce a una vecchia sessione di chiudere quella nuova. Verificare
separatamente la riconnessione su hardware.

## Riavvio dopo OTA del 20 dicembre

Il supervisore ha segnalato un errore di riconnessione all'avvio.
L'utente ha poi confermato l'ascolto con più sorgenti. Ripetere il
riavvio con un dispositivo associato per verificare la riconnessione
automatica. [Prova pilota](application.md#installazione-pilota-dal-canale-ufficiale).

## FM verso Beats Fit Pro, nuova radio, 30 novembre 2026

Controllo sulla stessa build `connected-7`: `03-MP3-VBR-30s.mp3` dalla
microSD e udibile nelle Beats Fit Pro con jack scollegato; gli speaker
tacciono. Volume, mute, EQ e Stop funzionano secondo l'osservazione sul
dispositivo. La via A2DP della microSD funziona; resta da ricollaudare
specificamente il tuner FM sulla build app-only successiva.

Sulla build app-only `8a2e84b7...` il percorso FM 98,7 MHz verso Beats Fit
Pro e riuscito: audio udibile nelle cuffie, speaker silenziosi, mute e Stop
riusciti secondo l'utente. Il log registra `BT_AUDIO_OPEN`, route
`INB-ADC-BT` e `BT_AUDIO_CLOSE safe=1`. Questa e la ricollauda live della
correzione tuner PCM; il percorso DAB verso Bluetooth resta aperto.

Su `connected-7` le Beats Fit Pro sono associate e connesse; BlueALSA espone
`/org/bluealsa/hci0/dev_F0_D3_1F_3D_29_F7/a2dpsrc/sink`. Con jack cablato
scollegato, selezionare Bluetooth prima o durante FM 98,7 MHz lascia l'audio
agli speaker. Stop interrompe l'ascolto e il tuner si rilascia. Nel sorgente
installato il tuner consulta `desired_output(false)` e `tuner_pcm` ha solo
playback ALSA locale: manca il trasporto PCM verso A2DP. Il successivo
ricollaudo live sulla build `8a2e84b7...` e riportato sopra. Cattura COM8:
`firmware/evidence/serial/media-audio-20261130-raw.log`.

## Live 4 novembre: reconnect pendente

Sul candidato `p4-6588a40f203526c6`, helper `radio4g-ui --bt-run` e
`reconnect.active` osservati insieme con cuffie associate indisponibili.
Arresta UI ha prodotto `BT_HELPER_RESULT result=124 release_confirmed=1` e
`BT_RECONNECT_RELEASE confirmed=1` prima degli umount. P4/p10 smontate,
GPIO sicuri, `tainted=0`, halt. I bond mantengono gli hash del backup e
al boot successivo il reconnect automatico e ripartito. PASS mirato;
il primo tentativo dopo la fine spontanea del retry era NON CONCLUSIVO.
[Cattura e contesto](application.md#collaudo-live-del-4-novembre-2026-candidato-p4-6588a40f203526c6).

## Correzione offline reconnect e shutdown

Consegna 4 novembre **`p4-6588a40f203526c6`**, gate host/ARM/QEMU e sistema
PASS; [risultati e hash](application.md#successore-bluetooth-writer-e-dab-consegna-offline-del-4-novembre-2026).
Rilascio incerto simulato: nessun umount. Helper reale pendente: cancel,
waitpid e rilascio verificati. Nessuna nuova prova sulla radio.

Successore di `p4-2437d4cf858088d6`: ownership `reconnect.active` pubblicata
prima di lanciare il worker, sotto lock del servizio. `quiesce` inibisce nuovi
retry e chiede cancel tramite file RAM; il runner termina il gruppo figlio e
usa waitpid. Exit 124 significa terminazione raccolta; 125 significa rilascio
incerto. Solo il supervisore che ha atteso tutti gli helper elimina il marker.
Shutdown chiama quiesce prima degli smontaggi; deadline/marker persistente
rifiutano halt. Un crash del supervisore conserva il marker per ispezione.
Nessun intervento sui bond, HCI, stack o routing audio. Dopo quiesce
l'autoreconnect resta inibito fino al prossimo boot; Connect manuale resta
disponibile, e un nuovo start non annulla l'inibizione durante shutdown.

Test offline: helper realmente pendente e raccolto, cancel prima di spawn,
owner incerto/lock concorrente, nessun umount con quiesce fallito. Il live con cuffie indisponibili e verifica bond dopo POR e riuscito il 4 novembre, come sopra. [Piano](../../../tools/ram-test-6.18/corrective-r07/pending-live.txt).


<a id="follow-up-live-candidato-3-novembre-2026"></a>
<a id="shutdown-r07-dopo-live-browsermmc-del-3-novembre-2026"></a>
## Origine del fix di shutdown

Il 3 novembre, sia sul candidato Browser/MMC sia sul boot R07 salvato,
il helper `radio4g-ui --bt-run ... bluetoothctl` del reconnect teneva p10
occupata dopo stop app/Camera e umount p4. Il gestore rifiutava umount/halt
finche terminavano i quattro retry (`U27_RECONNECT result=unavailable`),
poi chiudeva con GPIO sicuri e `tainted=0`, senza force/lazy umount.
Il candidato del 4 novembre corregge il coordinamento; il boot salvato
precedente conserva il comportamento storico. Cattura:
`firmware/evidence/serial/r07-browser-mmc-followup-20261103-02-bt/`.

## Prototype 1 R07 live, 29 ottobre 2026

Utente conferma snapshot aggiornato nella stessa schermata, pairing/reconnect,
Web udibile in cuffia, perdita link, Stop e recupero. Due
`BT_AUDIO_OPEN/BT_AUDIO_CLOSE safe=1`; stop app RC0, cleanup Bluetooth
confermato e bond preservati. CD->BT bloccato dal CD espulso prima del TOC;
FM/DAB->BT non sono route qualificate da questa prova.

## Contesto delle prove precedenti

A2DP Source, snapshot UI e reconnect hanno le prove sopra; le transizioni non esercitate restano aperte. A2DP Sink e obiettivo opzionale
a fine fase Linux (L05); FM/DAB verso Bluetooth richiede prima PCM valido (F09).

La [roadmap](../../roadmap.md) e la
[matrice periferiche](../../qualification.md) distinguono obiettivi e prove.
Le procedure e gli artefatti sotto conservano il proprio perimetro storico;
non autorizzano nuove connessioni o promozioni hardware.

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

## Bug attuali segnalati

- Intermittenze audio: segnalazione chiusa sulla conferma utente del
  15 ottobre, senza attribuzione a una correzione o nuova misura RF.
- Stato nelle Impostazioni: il vecchio mancato refresh e superato nel
  percorso R07 del 29 ottobre, con snapshot/reconnect confermati; altri
  device e casi di errore richiedono prove proprie.
- CD speaker->BT durante Play resta da qualificare nella variante corrente
  (L02/F02). FM/DAB->BT non eredita la qualifica Web/CD; A2DP Sink e L05.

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


## Integrazione UI e persistenza

U21: discovery, pairing, link, disconnessione/reconnect, perdita e Dimentica
verificati con Beats Fit Pro. U22: Web e CD realmente ascoltati nelle Beats,
volume/mute/Stop, perdita senza fallback e ripresa; Web anche con collegamento
durante Play. CD 44,1 kHz convertito a 48 kHz: cambio speaker->BT durante
Play ancora non osservato per errore BlueZ. Cinque retry massimi su letture
CD transitorie EIO, recuperate live. U27 qualifica bond e reconnect dopo POR.

Restano cancel/rifiuto durante Pair, secondo bond, helper indisponibile,
latenza e errore A2DP persistente. FM->BT richiede prima acquisizione PCM
T4B riconoscibile a speaker spenti; presenza del PCM BlueALSA non basta.
[Matrice e contratti UI](application.md#matrice-audio).

Evidenze UI: `firmware/evidence/serial/u21-live/`, `u21-live-interactive/`,
`u22-live/`, `u22-cd-live/`, `u22-cd-live2/` e `u27-resume/`.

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

## Volume comandato dalla radio: candidata offline

La manopola destra modifica il volume globale 0-100 e mute gia distribuiti
ai player Web/CD. L'uscita Bluetooth attenua il PCM prima della trasmissione;
ora ogni apertura/riconnessione richiede esplicitamente BlueALSA
`VOL=100,SOFTVOL=yes`, evitando una seconda attenuazione locale ricordata.
Il 100 e il guadagno interno del backend, non un comando per portare le
cuffie al massimo: i campioni sono gia scalati al livello scelto sulla radio.
Overlay corretto in `Volume Bluetooth`. Nessun volume remoto modifica il
valore della manopola; i test seguono encoder destro, incremento/decremento,
mute e riapertura a 44,1/48 kHz fino ai campioni inviati.

Questo implementa la radio come autorita del livello audio trasmesso, non
un blocco universale dei pulsanti/amplificatori delle cuffie. Non si promette
una sincronizzazione AVRCP unidirezionale su ogni dispositivo: guadagno e
limiti locali delle cuffie vanno verificati. Riferimento semantica backend:
[BlueALSA volume control](https://github.com/arkq/bluez-alsa/blob/master/doc/bluealsad.8.rst).
Prova live: Web/CD su Beats, manopola nei due versi, zero/mute, Stop e
riconnessione senza salto di volume. FM/DAB->BT resta un gate PCM distinto.

## Candidata r6: nomi dei dispositivi

Solo offline: alias leggibile prioritario; se e il MAC, usare `Name` senza
dipendere dall'ordine D-Bus. Nome assente: `Dispositivo senza nome` con MAC
separato. Polling della discovery conserva gli aggiornamenti tardivi; nessuna
connessione/pairing aggiunta per cercare nomi. Test con D-Bus privato per
alias-MAC, nome tardivo e alias personalizzato; non dimostrano i nomi degli
apparecchi reali. Prima prova: secondo dispositivo con nome noto in modalita
rilevabile, confronto proprieta/UI e regressione Beats. Un dispositivo che
non trasmette il nome resta anonimo. Bundle e gate nel
[documento UI](application.md#candidata-integrata-v1-per-la-nuova-radio).

## Percorso di regressione

Per assenza link/audio ripartire da ram13q con gli stessi endpoint: identita
HCI/firmware, discovery, pairing, SDP, PCM BlueALSA, tono stereo e reconnect.
Distinguere link connesso da trasporto pronto e da audio ascoltato. Per errore
UI confrontare snapshot backend e Impostazioni senza riaprire la pagina.
Solo dopo il tono riprovare Web/CD e coesistenza Wi-Fi, con cleanup della
procedura sotto. La baseline Source non dimostra Sink o FM/DAB->Bluetooth.
