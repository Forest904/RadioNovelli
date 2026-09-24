# Linux 6.18 RAM

Indice operativo delle baseline avviate interamente in RAM. Le procedure e le evidenze sono separate per modulo:

- [Audio, FM e speaker](audio-fm-validated.md)
- [Wi-Fi e rete](wifi-network-validated.md)
- [Display, touch e controlli](display-touch-controls-validated.md)
- [Storage e media: stato CD/DVD](storage-media-status.md)
- [DAB: stato e gate di ripresa](dab-status.md)

## Contratto comune

- console UART4 `ttymxc3`, 115200 8N1;
- zImage `0x12000000`, initramfs `0x12c00000`, DTB `0x18000000`;
- bootargs temporanei: `console=ttymxc3,115200n8 earlycon rdinit=/init`;
- trasferimento e verifica CRC in U-Boot prima di `bootz`;
- nessun flash, `saveenv`, mount o scrittura eMMC;
- cattura seriale avviata prima del POR;
- cleanup del modulo, nessun processo residuo e `tainted=0` a fine prova.

Vincoli preservati in ogni estensione:

- `CONFIG_COMPAT_32BIT_TIME=y`;
- UART5/T4B in PIO, senza `dmas` e `dma-names`;
- patch TinyALSA `SYNC_PTR`;
- nessuna attivazione automatica di radio, amplificatore o LED.

## Artefatti qualificati

Gli artefatti sono locali sotto `firmware/ram-test-6.18/`, esclusi da Git.

| Baseline | Modulo qualificato | zImage CRC | initramfs CRC | DTB CRC |
| --- | --- | --- | --- | --- |
| ram6b | audio/FM/speaker | `d1a63470` | `8a539637` | `7894ba43` |
| ram7 | Wi-Fi/rete | `eda91637` | `54893735` | `fbbad7e4` |
| ram10 | display/touch/controlli | `f199f36e` | `770dfaf1` | `f38846c2` |
| ram11l | lettore ottico/CD audio | `d3c968e3` | `47540792` | `6cd8161d` |

Per ram10 il comando verificato e:

```text
bootz 0x12000000 0x12c00000:0x004d231a 0x18000000
```

Per ram11l il comando verificato e:

```text
bootz 0x12000000 0x12c00000:0x005a7e49 0x18000000
```

Hash, procedure, limiti e catture sono nei documenti del modulo corrispondente.

## Sorgenti riproducibili

L'indice operativo dei sorgenti e in `tools/ram-test-6.18/README.md`. La
directory `common/` contiene build kernel/DTB, configurazione, DTS, initramfs,
packaging e `boardctl`; le patch, le utility e gli script di collaudo sono
separati nelle directory `audio-fm/`, `wifi-network/`,
`display-touch-controls/`, `storage-media/` e `dab/`.

Usare `RADIONOVELLI_BUILD_ROOT` per indicare il workspace Linux. Firmware, build, log e materiale riservato restano sotto `firmware/`.

## Evidenze

Le catture selezionate sono sotto `firmware/evidence/serial/` con manifesti SHA-256. Il registratore e `tools/serial/plink-session.mjs`; `PLINK_PATH` puo sostituire il client predefinito.
