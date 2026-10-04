# Bring-up Linux e boot

## Stato corrente

La piattaforma puo essere controllata da J62, fermata in U-Boot e avviata con un kernel, initramfs e DTB caricati interamente in RAM. Questa e la base piu sicura per il prototipo e non implica ancora la scelta definitiva di distribuzione o kernel di prodotto.

La baseline operativa parte da `6.18.52-radionovelli-ram6-time32`, verificata per console, GPIO di board, MAX98089, playback/capture, amplificatore, speaker e tuner FM. Ram7 aggiunge Wi-Fi/rete; ram10 aggiunge display, touch e controlli senza regredire i percorsi precedenti. Indice, hash e procedure sono in [Linux 6.18 RAM](ram-test-6.18/README.md).

## Prossima fase: boot da eMMC

La prossima implementazione e U26 -> U28a del
[piano UI](ram-test-6.18/prototype_ui.md#prossima-milestone-linux-su-emmc-e-aggiornamento-separato-dellapp):
identificazione della partizione app, poi installazione di kernel/initramfs/DTB
e userspace coerenti per le periferiche validate. L'app resta separata e
aggiornabile via seriale senza ricostruire o trasferire il sistema.
Riutilizzare il Linux 6.18 gia sviluppato, con avvio automatico Linux/UI.
La partizione app e sovrascrivibile senza backup per richiesta esplicita;
conservare bootloader e altre aree. Sono autorizzate modifiche mirate alla
configurazione persistente U-Boot, registrando prima quella attuale.
Non si assume ancora un layout, un filesystem o un comando U-Boot specifico.
Il primo test e l'ispezione in sola lettura di eMMC e configurazione di boot;
la rescue RAM e gli artefatti qualificati rimangono il percorso di recupero.
Nessuna scrittura o prova persistente e stata eseguita in questa pianificazione.

## Boot originale e firmware

- U-Boot installato offre un countdown di due secondi e console interattiva.
- Il percorso automatico originale raggiunge Linux/Android.
- Le variabili conservate descrivono anche un boot alternativo USB con `ext4load`; la configurazione esiste ma il percorso non e stato qualificato.
- Il pacchetto di update produzione scrive partizioni eMMC e non deve essere usato come rescue.
- Il clone eMMC indicato dall'utente contiene Android 6.0.1, Oceanus, HAL e firmware Wi-Fi/Bluetooth; e fonte software storica, non architettura del sostituto.
- I binari Linux 6.6.142 e le configurazioni estratte coincidono con gli artefatti conservati, ma manca un source tree completo e riproducibile per quella build.

Gli artefatti originali sono sotto `firmware/`, esclusi da Git; il loro inventario principale e nel README della repository.

## Console e caricamento RAM

1. Collegare J62 con adattatore TTL 3,3 V usando soltanto GND/RX/TX.
2. Avviare la cattura seriale a 115200 8N1 prima dell'accensione.
3. Interrompere autoboot.
4. Trasferire zImage, initramfs e DTB uno alla volta e verificarne CRC/hash.
5. Impostare bootargs volatili e usare `bootz`.
6. Verificare che `/`, `/proc`, `/sys`, `/dev` e debugfs siano RAM o virtuali e che eMMC non sia montata.

Il registratore seriale e `tools/serial/plink-session.mjs`. Le catture chiave e il manifesto hash sono in `firmware/evidence/serial/`.

## DTB e driver

Le descrizioni conservate hanno ruoli diversi:

| Riferimento | Ruolo e limite |
| --- | --- |
| DTB produzione `imx6dl-lnk001...v1.0` | descrizione firmware storica, con periferiche discordanti dalla carrier corrente |
| DTB dal clone Android | miglior riferimento software originale, non prova di ogni nodo hardware |
| DTB rescue 6.6 | avvia console/rescue ma eredita periferiche di altra carrier |
| DTB normal 6.6 | sperimentale e noto incompleto |
| DTS ram10 | percorso integrato testato per audio, GPIO, T4B/FM, Wi-Fi, display, touch e controlli |

Le due correzioni che non devono essere perse sono `CONFIG_COMPAT_32BIT_TIME=y` e UART5 in PIO senza proprietà DMA. Il MAX98089 richiede inoltre la selezione DAI1 sulla porta fisica S2 e il routing AUDMUX/SSI1 verificato.

## Regole di promozione

- Schema/BOM confermano il progetto, non il funzionamento live.
- DTB e probe confermano una descrizione o un binding, non una funzione completa.
- Un risultato e funzionalmente verificato soltanto con output osservabile e cleanup documentato.
- Il funzionamento Android e requisito storico; non prova la compatibilita del nuovo Linux.
- Ogni nuova periferica parte dall'ultima baseline che contiene tutti i percorsi da preservare. Modifiche integrate sono ammesse quando il modulo e interdipendente, purche gli stati iniziali siano sicuri e i risultati distinguibili.

## Evidenze selezionate

- `firmware/evidence/serial/2026-09-02/`: boot e U-Boot iniziali.
- `firmware/evidence/serial/2026-09-16-lr-scale-audiofix2/`: speaker L/R.
- `firmware/evidence/serial/2026-09-17T-ram6-time32-capture/`: timer, UART PIO, T4B e ADC.
- `firmware/evidence/serial/2026-09-17T15-16-00-coldboot-final-radio/`: ripetibilita FM da POR.
- le due sessioni DAB elencate in [Stato DAB](ram-test-6.18/dab-status.md).
- `firmware/evidence/serial/2026-09-18T15-34-00-wifi-bringup/` e `-reconnect/`: due POR, probe WL1837, rete e cleanup.
- `firmware/evidence/serial/2026-09-18T16-29-00-wifi-cleanup-check/`: verifica finale di route, resolver e `tainted=0`.
- `firmware/evidence/serial/2026-09-22T-module3-ram10-resume/`: display, touch, controlli, LED e regressioni finali.
