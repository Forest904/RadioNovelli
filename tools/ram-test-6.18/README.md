# Strumenti Linux 6.18 RAM

I sorgenti sono separati per modulo. Build, output, firmware e catture non appartengono a questa directory e restano sotto `firmware/` o nel workspace indicato da `RADIONOVELLI_BUILD_ROOT`.

## Struttura

| Directory | Contenuto |
| --- | --- |
| `common/` | build kernel/DTB, configurazione, DTS, initramfs, packaging e `boardctl` condiviso |
| `audio-fm/` | patch MAX98089/TinyALSA, utility PCM e test speaker/cuffie/microfono |
| `wifi-network/` | build userspace/firmware Wi-Fi, probe, DHCP e cleanup |
| `display-touch-controls/` | patch display/touch, pattern, input, backlight, PCA9685 e cleanup Modulo 3 |
| `storage-media/` | microSD read-only con doppio hash e cleanup; power/probe ottico, export WAV e CD-DA fail-closed |
| `bluetooth/` | WL1837 HCI UART, BlueZ/BlueALSA, pairing, A2DP, coesistenza Wi-Fi, regressione FM/audio e cleanup fail-closed |
| `cellular/` | Telit LE910-EU V2: power sicuro, AT/SIM/rete, PPP, prova IP/DNS/HTTP e cleanup fail-closed |
| `dab/` | sonda DAB manuale |

## Entry point

```text
common/build.sh
common/check-dt.sh
audio-fm/build-tools.sh
wifi-network/build-wifi-tools.sh
display-touch-controls/build-display-tools.sh
display-touch-controls/build-module3-tools.sh
storage-media/build-module4-tools.sh
bluetooth/build-bluetooth-tools.sh
cellular/build-cellular-tools.sh
```

`common/build.sh` applica le patch dei moduli e produce zImage, moduli e DTB integrato. I builder userspace compongono gli extras in ordine:

```text
audio/FM -> Wi-Fi -> display -> Modulo 3 -> storage/media -> Bluetooth -> cellulare
```

## Regole

- non inserire artefatti generati o cache Python;
- ogni nuovo file va nel modulo proprietario; usare `common/` soltanto se condiviso;
- mantenere gli script indipendenti dalla directory corrente usando il proprio path;
- conservare stati iniziali sicuri e cleanup esplicito;
- la sonda `dab/t4b-dab-probe.c` resta manuale perché ClearDB modifica il database del tuner.
