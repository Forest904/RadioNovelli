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
- script speaker con cleanup.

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

Le catture selezionate e il relativo `SHA256SUMS.txt` sono in `firmware/evidence/serial/`. Il registratore e in `tools/serial/plink-session.mjs`; `PLINK_PATH` puo sostituire il percorso predefinito del client.

