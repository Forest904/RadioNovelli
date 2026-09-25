# Bluetooth: ricerca e piano di collaudo

## Stato

Il Modulo 5 non e ancora qualificato live. Le prove ram13d/ram13e hanno
discriminato il cablaggio UART ma non hanno inizializzato HCI. Il progetto
elettrico identifica U35 come `WL1837MOD`; il Wi-Fi dello stesso modulo e gia
collaudato, ma questo non prova firmware BT, link o profili audio.

La sessione di progettazione e chiusa con `ram13h` pronta e verificata offline,
ma mai avviata. Il prossimo lavoro e una nuova sessione esclusivamente di
collaudo live; lo stato resta `in collaudo`.

L'endpoint scelto per il collaudo e una coppia di cuffie osservata dall'utente
come `Beats Fit Pro`, tipo audio `headphones`. La radio operera come sorgente
A2DP e le cuffie come sink.

## Evidenza hardware

Lo schema RN_BOARD `04_00_04`, fogli 19, 20 e 22, mostra:

- `BT_EN` del WL1837MOD, pin 41, pilotato da `GPIO6_IO31` attraverso R322
  8,2 kohm e R323 10 kohm verso massa; il partitore porta il livello alto 3,3 V
  nell'intervallo 1,8 V del modulo;
- HCI a quattro fili sulla UART3 i.MX6, con RTS/CTS e traslatori U65-U68
  `SN74LV1T125DBV`;
- clock lento locale X3 a 32,768 kHz;
- audio Bluetooth fisico su AUD5, con il WL1837 master di clock e il SoM
  slave; questo bus non serve per A2DP verso cuffie e resta inattivo nel primo
  collaudo;
- RF Bluetooth sull'antenna primaria condivisa `RF_ANT1`.

Il DT Android recuperato descrive UART3 come `/dev/ttymxc2`, hardware flow
control, `kim` con `nshutdown_gpio = 191`, baud iniziale 115200 e nodo
`btwilink`. Il GPIO legacy 191 corrisponde a GPIO6_IO31. E una descrizione
firmware storica, non una prova funzionale live.

Il pinmux storico di UART3 corrisponde a:

```text
EIM_D23 -> UART3_CTS_B
EIM_D31 -> UART3_RTS_B
EIM_D25 -> UART3_RX_DATA
EIM_D24 -> UART3_TX_DATA
```

I nomi delle reti sono locali ai due endpoint. Il WL1837 dichiara TX e RTS
come uscite e RX e CTS come ingressi; la carrier collega `BT_HCI_TX_1V8` a
`UART3_TXD` e `BT_HCI_RTS_1V8` a `UART3_RTS`, mentre le altre due direzioni
partono dal SoM. Ne risulta un cablaggio misto: TX/RX richiedono lo scambio
delle funzioni IOMUX sui pad D24/D25, mentre RTS/CTS sono gia corretti in DCE.
Usare `fsl,dte-mode` corregge i dati ma inverte anche il flow control.

Il datasheet TI conferma che `BT_EN` e attivo alto, che HCI parte a 115200
8N1 con RTS/CTS e puo salire fino a 4 Mbit/s. Il binding Linux corrente usa un
figlio serdev `ti,wl1837-st`, `enable-gpios` attivo alto e 3 Mbit/s come
velocita operativa predefinita. Il driver richiede il service pack determinato
dalla versione ROM; per WL18xx PG2.1/PG2.2 il riferimento TI e
`ti-connectivity/TIInit_11.8.32.bts`.

Fonti pubbliche primarie:

- [datasheet TI WL1837MOD](https://www.ti.com/lit/ds/symlink/wl1837mod.pdf);
- [binding Linux TI Bluetooth](https://www.kernel.org/doc/Documentation/devicetree/bindings/net/bluetooth/ti,bluetooth.yaml);
- [driver Linux 6.18 `hci_ll`](https://github.com/torvalds/linux/blob/v6.18/drivers/bluetooth/hci_ll.c);
- [service pack Bluetooth TI](https://git.ti.com/cgit/ti-bt/service-packs/about/).

## Enable e traslatori

Il netlist di fabbricazione elimina una precedente lettura errata dello
schema: `GPIO6_IO31` raggiunge solo `BT_EN_1V8` tramite R322/R323. R328 da
0 ohm collega invece J43-18, rete SoM separata `TRASLATOR BT_3V3`, all'OE
attivo basso comune di U47 e U65-U68; R329 da 10 kohm porta l'OE a massa.
Pertanto l'abilitazione del WL1837 non disabilita i buffer. L'origine di
J43-18 nel SoM resta ignota, ma il pull-down abilita i buffer se il segnale e
Hi-Z; inoltre U47 condivide lo stesso OE e il suo percorso IRQ Wi-Fi e gia
stato verificato live. Non sono autorizzate modifiche hardware.

Il pacchetto Android di produzione recuperato conferma `/dev/ttymxc2`,
`uim-sysfs`, flow control attivo, baud iniziale 115200 e lo stesso service pack
`TIInit_11.8.32.bts`. Non contiene un comando userspace per J43-18. La copia
storica del service pack e TI_P2.107; il candidato usa la revisione ufficiale
TI_P2.148, stesso ROM target 8.0.32, prelevata e verificata per hash.

## Aggiornamento RAM progettato

Il candidato deriva dalla baseline ram12, senza flash, `saveenv` o accesso
eMMC, e applica queste scelte:

1. sostituire il hog GPIO6_IO31 con il controllo sicuro del figlio Bluetooth,
   inizialmente basso e con pull-down fino alla presa in carico del driver;
2. abilitare UART3 in DCE con RTS/CTS storici e le sole funzioni TX/RX
   scambiate sui pad D24/D25;
3. aggiungere il figlio `ti,wl1837-st`, `enable-gpios` attivo alto e
   `max-speed = <3000000>`; non abilitare AUD5;
4. aggiungere al kernel Bluetooth Classic/LE, HCI UART, serdev, H4 e HCILL,
   preservando UART5 PIO e tutti i vincoli della golden baseline;
5. includere il service pack TI con hash fissato e userspace riproducibile:
   BlueZ, D-Bus, SBC, ALSA e BlueALSA A2DP source;
6. non avviare automaticamente scan, pairing, audio, Wi-Fi, radio o
   amplificatore; usare script espliciti con cleanup.

BlueALSA evita un server audio general purpose. Per A2DP i frame SBC passano
su ACL/HCI UART: il percorso MAX98089/TPA3116 e il bus PCM AUD5 non vengono
riconfigurati.

La prima prova ram13d ha verificato CRC e avvio: il gate CTS e stato superato,
ma i comandi HCI sono andati in timeout perche TX/RX erano entrambi nel verso
DCE storico. Ha anche scoperto due errori userspace poi corretti: D-Bus
richiedeva le identita `messagebus` in passwd/group e i controlli GPIO dovevano
usare offset per-chip, non il vecchio numero globale 191. La ram13e con DTE ha
raggiunto il gate `Failed to get CTS`: DTE correggeva TX/RX ma invertiva anche
le due linee di flow control gia orientate correttamente. I due risultati
indipendenti motivano DCE con il solo scambio TX/RX. Entrambe le prove sono
terminate con eMMC non montata, `BT_EN` rilasciato con pull-down, nessun daemon
residuo e `tainted=0`.

La ram13f con bypass CTS e limite 115200 era solo una diagnostica preparata e
non e stata avviata; viene scartata. Il candidato successivo usa il driver
upstream senza bypass, DCE, TX/RX rimappati, hardware flow control e 3 Mbit/s.

Il candidato `ram13g` ha superato CRC e boot, ma e stato respinto prima dei test
funzionali: lo zImage conteneva ancora `hci_ll.o` della diagnostica ram13f. Il
sorgente era upstream, ma il timestamp ripristinato dal tar era precedente a
quello dell'oggetto incrementale, quindi `make` non lo aveva ricompilato. Il
cleanup live ha lasciato eMMC non montata, `hci0` assente, `BT_EN` in pull-down,
nessun daemon e `tainted=0`. Il builder ora rifiuta il marker diagnostico e
forza sempre la ricompilazione di `hci_ll.c`.

Lo zImage respinto e identificato da CRC `bcc84f6c` e SHA-256
`42718914bcc1265d8d3a759d2db44afc44fef64bdda04e8a10110a957c8bbce3`.

Il sostituto `ram13h` proviene da una build completamente pulita ed e nella
directory locale esclusa da Git
`firmware/ram-test-6.18/artifacts-ram13h-bluetooth-final/`:

| Artefatto | Byte | Dimensione bootz | CRC32 U-Boot | SHA-256 |
| --- | ---: | --- | --- | --- |
| zImage | 4.818.552 | `0x00498678` | `53baa536` | `57adb68b8ae3669f485c9aeeee7bcaeae163242935bb5dc2f56e774a1790e492` |
| initramfs | 13.809.451 | `0x00d2b72b` | `d899d3c2` | `ff8c794a7d3449f1d2fae3e76eaf84ea8e45b965cba63e1c435198aad080121a` |
| DTB | 37.979 | `0x0000945b` | `538817ff` | `2b1399cf4c2bc2b2a10a1e46e4cae8db8ae82b15628ec78263433a73b583aebb` |
| kernel config | 90.761 | - | `48d88d27` | `23f04d18cfe927bba8237da9e4bfd5d8cf0800022cab9079181609950653fd34` |

Il packaging ram13h e stato ripetuto su NTFS e WSL/ext4 con output identico byte
per byte. Il DTB passa `dt-validate`; initramfs, permessi, symlink, firmware
fissato, dipendenze dirette ELF e script shell sono stati controllati offline.
Il sorgente `hci_ll.c` coincide con il tar Linux 6.18.52; oggetto e `vmlinux`
non contengono il marker diagnostico e conservano il gate CTS upstream. Il
comando di boot, dopo i tre trasferimenti e CRC, e:

```text
setenv bootargs 'console=ttymxc3,115200n8 earlycon rdinit=/init'
bootz 0x12000000 0x12c00000:0x00d2b72b 0x18000000
```

I candidati da ram13 a ram13g sono superati e non devono essere avviati.

## Chiusura della sessione di progettazione

La cattura completa e conservata localmente in
`firmware/evidence/serial/2026-09-24T-module5-ram13d-bluetooth-live/`, con
`MANIFEST.sha256`. Include le prove ram13d/ram13e, il boot respinto ram13g e
l'audit finale. Plink su COM8 e stato chiuso.

Durante un POR il countdown U-Boot non e stato intercettato e la catena di
produzione si e avviata: il rescue 6.6 ha montato `mmcblk2p4` in sola lettura,
ma ext4 ha eseguito il journal recovery abilitando temporaneamente la scrittura,
poi ha eseguito kexec verso il sistema normale con root `rw`. Non sono stati
inviati comandi di scrittura, flash o `saveenv`, ma non si puo affermare che
l'eMMC sia rimasta immutata in quell'avvio automatico. I POR di test successivi
devono quindi armare l'interruzione automatica prima dell'accensione.

Al termine della sessione la radio era nel rescue RAM ram13g respinto ma
bonificato, con:

- eMMC non montata;
- `hci0` assente e `BT_EN` non richiesto, mantenuto dal pull-down;
- nessun `bluetoothd`, BlueALSA, D-Bus o `wpa_supplicant` residuo;
- amplificatore spento/in fault/mute e rele speaker aperti;
- T4B disabilitato e non alimentato, reset non forzato;
- lettore ottico spento;
- `tainted=0`.

La seriale e stata chiusa soltanto dopo `===SAFE_TO_REMOVE_POWER===`; la radio
puo essere spenta fisicamente. `ram13h` non e mai stata trasferita alla radio.

## Sequenza live

Eseguire da POR con cattura seriale gia attiva:

1. preflight: artefatti/CRC, eMMC non montata, `BT_EN` basso, nessun processo
   Bluetooth e `tainted=0`;
2. HCI: power-on manuale, caricamento `TIInit_11.8.32.bts`, BD_ADDR, versione,
   feature Classic/LE, errori UART/CTS e stato GPIO;
3. scan: Beats Fit Pro in modalita pairing, nome, indirizzo, class/UUID e RSSI;
4. link: pairing, trust, connessione A2DP, disconnect/reconnect nella stessa
   sessione RAM;
5. audio: tono stereo e campione noto per almeno 60 secondi, udibilita L/R e
   assenza di drop percepibili;
6. coesistenza: ripetere connessione Wi-Fi, ping e traffico breve durante A2DP,
   osservando IRQ, errori e drop di entrambi i sottosistemi;
7. regressione: dopo cleanup Bluetooth, smoke test della catena audio/FM con i
   livelli protetti e nessuna reinterpretazione della baseline;
8. cleanup: stop stream/daemon, disconnect/remove del device di test,
   controller down, `BT_EN` basso, Wi-Fi ripristinabile, nessun processo o
   modulo residuo e `tainted=0`.

Comandi del ciclo, con `MAC` sostituito dall'indirizzo osservato:

```sh
bluetooth-start.sh
bluetooth-scan.sh 20 3
bluetooth-pair.sh MAC
bluetooth-audio-test.sh MAC 60
bluetooth-reconnect.sh MAC
# Preparare /run/wpa.conf come nella procedura Wi-Fi, senza loggare la chiave.
bluetooth-coexistence-test.sh MAC 120
bluetooth-cleanup.sh MAC
ping -c 3 -W 3 1.1.1.1
wifi-cleanup.sh
bluetooth-regression-test.sh 99600
```

`bluetooth-coexistence-test.sh` richiede che `/run/wpa.conf` esista gia e
mantiene il traffico Wi-Fi dentro la finestra audio A2DP. Il test di regressione
usa solo `Play FM`, volume T4B 2 e speaker raw 16/16; non esegue ClearDB o una
ricerca DAB. L'operatore deve confermare l'audio udibile delle Beats e della FM.

Il database BlueZ e le chiavi locali restano in RAM. Le Beats possono
conservare il bond finche non viene rimosso dal test o resettato sulle cuffie.

## Criterio di chiusura

Il modulo puo essere promosso soltanto dopo almeno due boot da POR con:

- identita HCI e firmware osservabili;
- tre scan che ritrovano `Beats Fit Pro`;
- pairing, A2DP e reconnect ripetibili;
- audio stereo continuo udibile;
- coesistenza Wi-Fi senza regressione osservata;
- cleanup completo con `BT_EN` basso e `tainted=0`;
- smoke test audio/FM ancora valido.

Fino ad allora lo stato resta `in collaudo`. La prossima sessione deve aprire
una nuova cattura, armare l'autostop U-Boot prima del POR e usare soltanto
ram13h. Il primo gate e l'assenza del marker diagnostico nel log, seguita da
CTS, lettura versione e caricamento firmware; solo dopo si procede alle prove
funzionali, senza reinterpretare un semplice probe come successo.
