# Strumenti Linux 6.18 RAM

I sorgenti sono separati per modulo. Build, output, firmware e catture non appartengono a questa directory e restano sotto `firmware/` o nel workspace indicato da `RADIONOVELLI_BUILD_ROOT`.

## Struttura

| Directory | Contenuto |
| --- | --- |
| `common/` | build kernel/DTB, configurazione, DTS, initramfs, packaging e `boardctl` condiviso |
| `audio-fm/` | patch MAX98089/TinyALSA, utility PCM, test speaker/cuffie/microfono, video FM e controllo volume con manopola destra |
| `wifi-network/` | build userspace/firmware Wi-Fi, probe, DHCP e cleanup |
| `display-touch-controls/` | patch display/touch, pattern, input, backlight, PCA9685 e cleanup Modulo 3 |
| `storage-media/` | microSD read-only con doppio hash e cleanup; power/probe ottico, export WAV e CD-DA fail-closed |
| `bluetooth/` | WL1837 HCI UART, BlueZ/BlueALSA, pairing, A2DP, coesistenza Wi-Fi, regressione FM/audio e cleanup fail-closed |
| `camera/` | OV564x DVP: gate d'identita senza scritture, flag bus DT verso i.MX CSI, foto VGA/seriale con watchdog interno e cleanup unbind-aware |
| `cellular/` | Telit LE910-EU V2: power sicuro, AT/SIM/rete, PPP, prova IP/DNS/HTTP e cleanup fail-closed |
| `dab/` | sonda storica ClearDB congelata; diagnostica r9 manuale, catalogo DAB/UI, gate audio, harness GPIO, builder bundle RAM e test PTY |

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
camera/build-camera-tools.sh
camera/build-ram20.sh
camera/build-ram21.sh
camera/build-ram22.sh
camera/build-ram23.sh
cellular/build-cellular-tools.sh
python3 dab/build-bundle.py --ui-bin <radio4g-ui-ARM-validato> --output <nuova-directory-firmware>
```

`common/build.sh` applica le patch dei moduli e produce zImage, moduli e DTB integrato. I builder userspace compongono gli extras in ordine:

```text
audio/FM -> Wi-Fi -> display -> Modulo 3 -> storage/media -> Bluetooth -> cellulare -> camera
```

Il gate camera integrato e intenzionalmente manuale: preflight, token
`CAMERA_PREFLIGHT_OK`, probe e quindi operazione host `capture-camera`. Il
successo richiede verifica di lunghezza e SHA-256 del raw, conversione PNG,
ispezione visiva e cleanup; il solo probe o la sola acquisizione DMA non
qualificano la periferica.

Il blocco base64 condivide la console kernel: l'export salva il console loglevel,
sopprime i printk ordinari durante i frame e lo ripristina anche su errore. La
cattura corrente produce scena e barre colore interne OV5640 nello stesso bind;
il decoder host verifica separatamente entrambi i payload. Dopo cleanup non
eseguire unbind/rebind nello stesso boot: ram17 ha esposto un Oops V4L2;
ripartire invece da POR. Ram20 aggiunge readback dei registri OV5640 prima
dello streaming, dump CSI e statistiche host Y/U/V: i frame quasi uniformi
falliscono il gate pixel anche se lunghezza e hash sono corretti.
Ram20 live ha confermato `503d=84`, ma non ha prodotto barre; ram21
ha confermato graph/DMA del passthrough ma ancora barre uniformi, con U=0.
Ram22 usa il CSI originale ram20 e nello stesso bind ha acquisito sei pattern
con PCLK e ordine dati DVP variati separatamente. Tutti i raw restano
uniformi; l'operazione host e `capture-camera-diagnostic`.
Ram23, pronta offline, abilita due colori interni al CSI come controllo del
percorso CSI/IPU/DMA e usa il consueto `capture-camera` dopo un nuovo POR.
`camera/build-ram20.sh` ricompone la candidata partendo esattamente dal
pacchetto ram19; il DTB e la configurazione kernel sono conservati.

## Regole

- non inserire artefatti generati o cache Python;
- ogni nuovo file va nel modulo proprietario; usare `common/` soltanto se condiviso;
- mantenere gli script indipendenti dalla directory corrente usando il proprio path;
- conservare stati iniziali sicuri e cleanup esplicito;
- la sonda `dab/t4b-dab-probe.c` resta manuale perché ClearDB modifica il database del tuner.
