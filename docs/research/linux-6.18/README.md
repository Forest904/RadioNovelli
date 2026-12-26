# Linux 6.18: moduli e applicazione

Indice dei documenti operativi per modulo: baseline RAM, integrazione app e
limiti del prodotto. I nomi dei file identificano il modulo, non il suo livello
di qualifica. Le procedure RAM rimangono congelate con il contratto sotto;
lo stato corrente e nella [matrice](../../qualification.md), le priorita nella
[roadmap di prodotto](../../roadmap.md). Per le verifiche usare la [guida ai test](../../testing.md).
Prima di riutilizzare procedure o binari confrontare il CID con il
[registro delle release](../../updates/releases.md) e verificare la [mappa del disco](../../system/storage.md).
I resoconti datati descrivono il singolo collaudo.

- [Audio/codec MAX98089](audio.md)
- [Amplificatore TPA3116D2 e speaker interni ed esterni](amplifier.md)
- [Cuffie cablate](headphones.md)
- [Microfoni J18/J19](microphone.md)
- [Tuner FM/RDS](fm.md)
- [Tuner DAB](dab.md)
- [Wi-Fi](wifi-network.md)
- [Bluetooth](bluetooth.md)
- [Cellulare LTE](cellular.md)
- [Display LVDS](display.md)
- [Backlight](backlight.md)
- [Touch](touch.md)
- [Manopole/pulsanti](controls.md)
- [LED PCA9685](led.md)
- [Camera](camera.md)
- [microSD](microsd.md)
- [Lettore ottico CD/DVD](optical.md)
- [eMMC](emmc.md)
- [USB/hub](usb.md)
- [Console UART](console.md)
- [RTC](rtc.md)
- [Monitor INA226](ina226.md)
- [Batteria LTC2944](battery.md)
- [Alimentazione/arresto](power.md)
- [Ethernet (non disponibile)](../hardware-baseline.md#ethernet)

Per i supporti rimovibili verificare prima la [topologia USB](usb.md),
poi la procedura del singolo modulo. Il [dossier di sistema](application.md) conserva hash e prove datate. I link fanno parte del dossier di ciascun modulo.
Le capacita non provate riportano esplicitamente l'assenza di baseline live.

Sistema e app: [UI, persistenza e recupero](application.md).
Il riferimento storico [browser r8](application.md#r8-browser-confezionato-offline)
prevede un kernel separato con sandbox e runtime RO; non appartiene alle
baseline RAM qualificate nella tabella seguente.
U26/U28a e U27 sono collaudate; lo stato delle funzioni e nella
[matrice periferiche](../../qualification.md). La fase persistente non
modifica il contratto RAM seguente.

## Avvio e recupero

Linux 6.18.52 e UI si avviano da p10, con rootfs in RAM e `/persist`
in sola lettura fuori transazione. Prima di intervenire verificare
[geometria e recovery](../../system/storage.md) e [procedura di recupero](application.md#sistema-persistente-e-recupero).
Preservare U-Boot e p6. Sulla nuova unità manca il precedente rescue Linux
su p6. Il pacchetto di aggiornamento originale sovrascrive eMMC.

## Contratto comune

Nelle sole prove RAM autorizzate preparare la [console J62](console.md)
e la cattura prima dell'accensione. Interrompere autoboot, trasferire
separatamente i tre artefatti con YMODEM e usare i parametri seguenti.
Dopo l'avvio verificare root in RAM, filesystem virtuali per proc, sys,
dev e debugfs ed eMMC smontata.

- console UART4 `ttymxc3`, 115200 8N1;
- zImage `0x12000000`, initramfs `0x12c00000`, DTB `0x18000000`;
- bootargs temporanei: `console=ttymxc3,115200n8 earlycon rdinit=/init`;
- trasferimento e verifica CRC in U-Boot prima di `bootz`;
- nessun flash, `saveenv`, mount o scrittura eMMC;
- cleanup del modulo, nessun processo residuo e `tainted=0` a fine prova.

Vincoli preservati in ogni estensione:

- `CONFIG_COMPAT_32BIT_TIME=y`;
- UART5/T4B in PIO, senza `dmas` e `dma-names`;
- patch TinyALSA `SYNC_PTR`, MAX98089 DAI1 sulla porta fisica S2 con AUDMUX/SSI1. I DTS originali documentano il cablaggio, usare il DTS validato per le prove;
- nessuna attivazione automatica di radio, amplificatore o LED.

## Artefatti qualificati

Gli artefatti sono locali sotto `firmware/ram-test-6.18/`, esclusi da Git.

| Baseline | Modulo qualificato | zImage CRC | initramfs CRC | DTB CRC |
| --- | --- | --- | --- | --- |
| ram6b | audio/FM/speaker | `d1a63470` | `8a539637` | `7894ba43` |
| ram7 | Wi-Fi/rete | `eda91637` | `54893735` | `fbbad7e4` |
| ram10 | display/touch/controlli | `f199f36e` | `770dfaf1` | `f38846c2` |
| ram11l | lettore ottico/CD audio | `d3c968e3` | `47540792` | `6cd8161d` |
| ram12 | microSD read-only | `85be501c` | `1a105df3` | `9aa4e98e` |
| ram13q | Bluetooth A2DP Source | `1a80f534` | `ad71a53c` | `e76bbac1` |

Camera VGA e integrazione C1/C2 hanno bundle dedicati nel
[documento Camera](camera.md). I vecchi raw grigi sono superati dal
fix HREF qualificato; non usarli come descrizione del risultato corrente.

`ram11l-video-knob` e una candidata per riprese FM/CD e volume speaker
bidirezionale tramite manopola destra. I singoli strumenti sono stati
verificati live in RAM il 29 settembre, con FM e CD udibili e cleanup completo;
il pacchetto integrato e verificato offline ma attende un proprio cold boot.
CRC: zImage `d3c968e3`, initramfs `6f53afce`, DTB `6cd8161d`.

Per ram10 il comando verificato e:

```text
bootz 0x12000000 0x12c00000:0x004d231a 0x18000000
```

Per ram11l il comando verificato e:

```text
bootz 0x12000000 0x12c00000:0x005a7e49 0x18000000
```

Per il boot live ram12 il comando verificato e:

```text
bootz 0x12000000 0x12c00000:0x005db7be 0x18000000
```

Il manifesto locale corrente di ram12 include due correzioni post-prova del
solo harness (topologia USB e riconoscimento exFAT) verificate offline; il
secondo boot e stato rinunciato esplicitamente dopo il POR in U-Boot.

Hash, procedure, limiti e catture sono nei documenti del modulo corrispondente.

## Sorgenti riproducibili

L'indice operativo dei sorgenti e in `tools/ram-test-6.18/README.md`. La
directory `common/` contiene build kernel/DTB, configurazione, DTS, initramfs,
packaging e `boardctl`; le patch, le utility e gli script di collaudo sono
separati nelle directory `audio-fm/`, `wifi-network/`,
`display-touch-controls/`, `storage-media/`, `bluetooth/`, `cellular/` e `dab/`.
Il Modulo 6 camera aggiunge `camera/` senza caricamento automatico del sensore.

Usare `RADIONOVELLI_BUILD_ROOT` per indicare il workspace Linux. Firmware, build, log e materiale riservato restano sotto `firmware/`.

## Evidenze

Le catture selezionate sono sotto `firmware/evidence/serial/` con manifesti SHA-256. Il registratore e `tools/serial/plink-session.mjs`; `PLINK_PATH` puo sostituire il client predefinito.
