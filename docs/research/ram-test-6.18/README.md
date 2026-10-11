# Linux 6.18 RAM

Indice operativo delle baseline avviate interamente in RAM. Le procedure e le evidenze sono separate per modulo:

- [Audio, FM e speaker](audio-fm-validated.md)
- [Wi-Fi e rete](wifi-network-validated.md)
- [Display, touch e controlli](display-touch-controls-validated.md)
- [Storage e media: microSD e CD audio](storage-media-status.md)
- [Bluetooth: ricerca e piano di collaudo](bluetooth-status.md)
- [Camera: ricerca e piano di collaudo](camera-status.md)
- [Cellulare LTE: ricerca e piano di collaudo](cellular-status.md)
- [DAB: stato e gate di ripresa](dab-status.md)

Piano applicativo: [prototipo UI LVGL](prototype_ui.md), requisiti v1/v2,
navigazione e milestone. U26/U28a sono concluse: Linux 6.18 su eMMC con
avvio automatico Linux/UI e app aggiornabile separatamente via seriale.
U16/U17 CD sono concluse per v1. Il bundle separato U18-U20 (indice microSD,
WAV e MP3) e preparato ma non collaudato; il binario U21 installato contiene
quelle funzioni senza chiuderne i gate live. [Artefatto e gate live](prototype_ui.md#u18-u19-e-u20-bundle-microsd-candidata-offline).
U21 ha superato live il percorso principale UI Bluetooth con Beats Fit Pro;
restano prove di errore e stop dei servizi. Il routing audio e in U22.
La fase persistente ha criteri propri di installazione e recupero e non
modifica il contratto delle baseline RAM sotto.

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
| ram12 | microSD read-only | `85be501c` | `1a105df3` | `9aa4e98e` |
| ram13q | Bluetooth A2DP Source | `1a80f534` | `ad71a53c` | `e76bbac1` |

`ram19` e la baseline diagnostica camera storica. Da POR ha superato CRC,
boot, preflight, ID OV5640, graph e DMA; ha esportato con hash corretto e aperto
sul PC scena e pattern interno nello stesso bind. Entrambi sono invalidi: scena
125..129 e pattern soltanto 128, quindi il residuo e nel
percorso/configurazione DVP/CSI. Il cleanup ha rimosso il modulo, lasciato le
rail a zero consumer, eMMC non montata e `tainted=0`. Non entra nella tabella
qualificata finche scena e pattern non sono validi. CRC ram19: zImage
`de5eada5`, initramfs `aa298df9`, DTB `c310b81b`. Hash e procedura sono in
[Camera](camera-status.md).

`ram24` ha completato un nuovo boot RAM da POR con tre CRC corretti, preflight,
un bind e sei catture A/B/A. Invertendo HREF solo al CSI appaiono una scena
riconoscibile e barre colore corrette; il ripristino torna ai raw grigi.
Hash target/host, PNG e cleanup sono verificati. Serve una candidata fissa
ripetuta da POR prima della promozione del percorso VGA.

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

L'integrazione Camera C1/C2 r8 e la successiva anteprima r12 hanno prove live
separate dalle sonde RAM storiche. R13 e bloccata; r15 ha discriminato il
timeout e r16 da POR ha ripristinato l'anteprima, con gate e quote nel
[documento Camera](camera-status.md).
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
