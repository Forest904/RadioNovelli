# Linux 6.18 RAM

Questa directory contiene i tre documenti canonici del bring-up RAM:

- [Golden baseline antenna FM e speaker](audio-fm-validated.md)
- [Stato DAB e gate di ripresa](dab-status.md)
- questo documento di riproduzione

Il percorso FM/audio validato e patrimonio operativo del progetto. Non regredirlo tornando a UART5 SDMA, timer senza compatibilita time32, TinyALSA non corretto o sequenze GPIO precedenti.

## Sorgenti

I file eseguibili e di build sono in `tools/ram-test-6.18/`:

- `kernel.fragment` e `imx6dl-radionovelli-ram.dts`;
- `build.sh`, `check-dt.sh`, `package.py` e repacker initramfs;
- patch MAX98089 e TinyALSA;
- `boardctl`, prove PCM e capture e sonda DAB manuale;
- script speaker, cuffie e capture microfono esplorativa con cleanup;
- `build-wifi-tools.sh`, profilo `wpa_supplicant.config` e script Wi-Fi/DHCP con cleanup.

Usare `RADIONOVELLI_BUILD_ROOT` per indicare il workspace Linux. Gli artefatti e ogni dipendenza riservata restano sotto `firmware/`, escluso da Git.

## Baseline ram6b

| Proprieta | Valore |
| --- | --- |
| kernel | `6.18.52-radionovelli-ram6-time32` |
| directory | `firmware/ram-test-6.18/artifacts-ram6b-time32-pio-capture/` |
| zImage CRC | `d1a63470` |
| initramfs CRC | `8a539637` |
| DTB CRC | `7894ba43` |
| console | UART4, `ttymxc3`, 115200 8N1 |
| T4B | UART5, `ttymxc4`, 115200 8N1, PIO |
| bootargs | `console=ttymxc3,115200n8 earlycon rdinit=/init` |

Vincoli non negoziabili:

- `CONFIG_COMPAT_32BIT_TIME=y`;
- UART5 senza `dmas` e `dma-names`;
- boot e filesystem soltanto RAM o virtuali;
- nessun caricamento automatico che azioni radio o amplificatore;
- nessun flash, `saveenv`, mount o scrittura eMMC.

## Procedura minima

1. Avviare la cattura seriale prima dell'accensione.
2. Interrompere autoboot e trasferire zImage, initramfs e DTB uno alla volta.
3. Verificare i tre CRC in U-Boot.
4. Impostare bootargs soltanto nella sessione corrente e avviare con `bootz`.
5. Controllare kernel, cmdline, mount, timer reali, UART5 PIO e `tainted=0`.
6. Avviare un solo `boardctl /run/board.fifo` e verificare i livelli sicuri.
7. Eseguire soltanto il test delimitato richiesto.
8. Applicare e verificare il cleanup descritto nella golden baseline.

## Baseline Wi-Fi e rete ram7

### Risultato qualificato

Il percorso WL1837 funziona end-to-end su Linux avviato interamente in RAM. In due POR sono stati verificati:

- SDIO TI `0097:4076`, WL18xx PG 2.2 e MAC hardware stabile;
- IRQ GPIO6_IO11, firmware `8.9.1.0.3` e interfaccia `wlan0`;
- scansione su 2,4 e 5 GHz;
- WPA2-PSK/CCMP a 2,4 GHz sull'hotspot;
- DHCP, route predefinita, DNS e ping Internet senza perdita;
- download HTTP di 559 byte con `HTTP_RC=0`;
- `CONNECT_RC=0` usando lo script riproducibile;
- cleanup senza processi o moduli Wi-Fi residui e con `tainted=0`.

La rete universitaria aperta ha inoltre verificato associazione, DHCP, gateway e DNS. Il traffico Internet non autenticato e rimasto bloccato dal captive portal, distinto correttamente dal funzionamento del link locale.

### Artefatto riproducibile

Directory locale esclusa da Git: `firmware/ram-test-6.18/artifacts-ram7-wifi-final/`.

| File | Byte | SHA-256 | CRC32 U-Boot |
| --- | ---: | --- | --- |
| `zImage` | 3.518.808 | `01d157b5f6b08d7871592fd0ca87ada37b0a1cfe49fb4b35805a09159cece0ce` | `eda91637` |
| `initramfs.cpio.gz` | 4.256.803 | `7b5b29bf70aba7e615329bba155cfb926aa22ce8c4d159287cfcd31de7df873b` | `54893735` |
| `board.dtb` | 33.762 | `353208b9c0914f4db6e90c26d8417487a46c39de40318068693a4373f387b82d` | `fbbad7e4` |
| `kernel.config` | 69.564 | `51c542a6cb86161f3069f8b313fd1176ac7cc70fc81372a70885455e5d954764` | non richiesto |

Indirizzi RAM verificati: zImage `0x12000000`, initramfs `0x12c00000`, DTB `0x18000000`. Con questo artefatto il comando finale e:

```text
bootz 0x12000000 0x12c00000:0x40f423 0x18000000
```

### Correzioni obbligatorie

- DT: USDHC1 non rimovibile a 25 MHz e `WLAN_EN` su EIM_A18/GPIO2_IO20 tramite `mmc-pwrseq-simple`.
- DT: IRQ level-high su GPIO6_IO11 e OE attivo basso del traslatore su EIM_BCLK/GPIO6_IO31, come RN_BOARD V4 fogli 19-20.
- Kernel: `wlcore`, `wl18xx` e `wlcore_sdio` modulari; `CONFIG_PACKET=y` per DHCP.
- Firmware: `wl18xx-fw-4.bin` versione `8.9.1.0.3` e `wl18xx-conf.bin` generato dal profilo WL1837 FCC/CE.
- Userspace: `wpa_supplicant`/`wpa_cli` statici con nl80211 e script DHCP per l'initramfs minimale.

`build-wifi-tools.sh` verifica gli hash delle sorgenti, costruisce gli strumenti ARM e prepara gli extras senza credenziali. `package.py` li unisce alla baseline ram6b senza modificare timer, UART5 PIO o percorso audio/FM.

### Procedura verificata

1. Avviare la baseline ram7 seguendo la procedura RAM e verificando i tre CRC.
2. Eseguire `/usr/bin/wifi-probe.sh enumerate`; devono comparire vendor `0x0097` e device `0x4076`.
3. Eseguire `/usr/bin/wifi-probe.sh driver`; devono comparire `wlan0`, WL18xx PG 2.2, firmware avviato e IRQ `wl18xx` su GPIO11.
4. Per una scansione senza credenziali, eseguire `/usr/bin/wifi-probe.sh scan`.
5. Creare `/run/wpa.conf` con permessi `0600`, senza eco seriale e senza salvarlo in artefatti o catture.
6. Eseguire `/usr/bin/wifi-probe.sh connect`; il successo richiede `wpa_state=COMPLETED`, lease DHCP, route, ping `1.1.1.1` e risposta DNS.
7. Per verificare traffico TCP, scaricare una risorsa di test in `/tmp` e controllare codice di uscita e byte ricevuti.
8. Eseguire `/usr/bin/wifi-cleanup.sh`, rimuovere l'eventuale `/etc/resolv.conf` nel rootfs RAM e verificare stato sicuro.

### Stato sicuro e limiti

Al termine devono risultare:

```text
wifi_modules=0
wpa_processes=0
nessuna route su wlan0
nessun /run/wpa.conf o resolver DHCP residuo
soltanto rootfs RAM e filesystem virtuali montati
tainted=0
```

La richiesta del generico `wl1271-nvs.bin` fallisce, ma il percorso WL18xx usa `wl18xx-conf.bin`, legge il MAC hardware e completa firmware, associazione e traffico in entrambi i POR. L'initramfs non contiene ancora `regulatory.db`: il collaudo e stato eseguito conservativamente a 2,4 GHz sul canale 1 e non qualifica RF, conformita normativa, throughput o reti enterprise.

### Evidenze conservate

- `firmware/evidence/serial/2026-09-18T15-34-00-wifi-bringup/`
- `firmware/evidence/serial/2026-09-18T15-34-00-wifi-bringup-reconnect/`
- `firmware/evidence/serial/2026-09-18T16-29-00-wifi-cleanup-check/`
- `firmware/evidence/serial/SHA256SUMS.txt`
- strumenti riproducibili in `tools/ram-test-6.18/`

Le catture selezionate e il relativo `SHA256SUMS.txt` sono in `firmware/evidence/serial/`. Il registratore e in `tools/serial/plink-session.mjs`; `PLINK_PATH` puo sostituire il percorso predefinito del client.
