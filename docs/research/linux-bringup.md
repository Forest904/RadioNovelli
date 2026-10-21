# Linux e recupero

Linux 6.18.52 e UI si avviano automaticamente da eMMC p10. La rootfs viene
caricata in RAM; p10 e montata su `/persist` in sola lettura fuori dalle
transazioni. App e dati sono separati dagli artefatti di boot.

Identita del target, layout, comandi di aggiornamento e ripristino U-Boot
sono nel [documento del sistema](linux-6.18/application.md#sistema-persistente-e-recupero).
P6 e bootloader sono conservati; sulla nuova unita p6 non contiene il rescue
Linux precedente. Il recupero RAM indipendente va identificato nel documento operativo. Il pacchetto di aggiornamento
del firmware di produzione non e una procedura di recupero del nuovo Linux.

Le [baseline RAM](linux-6.18/README.md) restano disponibili per isolare
problemi senza montare la eMMC. La numerazione di un artefatto non ne prova
la copertura funzionale: scegliere il bundle coerente con la periferica.

## Console e caricamento RAM

1. Collegare J62 con adattatore TTL 3,3 V usando soltanto GND/RX/TX.
2. Avviare la cattura seriale a 115200 8N1 prima dell'accensione.
3. Interrompere autoboot.
4. Trasferire zImage, initramfs e DTB uno alla volta e verificarne CRC/hash.
5. Impostare bootargs volatili e usare `bootz`.
6. Verificare che `/`, `/proc`, `/sys`, `/dev` e debugfs siano RAM o virtuali e che eMMC non sia montata.

Il registratore seriale e `tools/serial/plink-session.mjs`. Le catture chiave e il manifesto hash sono in `firmware/evidence/serial/`.


## Vincoli Linux

Conservare `CONFIG_COMPAT_32BIT_TIME=y`, UART5 PIO senza `dmas`/`dma-names`,
patch TinyALSA SYNC_PTR e MAX98089 DAI1 sulla porta fisica S2 con AUDMUX/SSI1.
I DTS originali sono riferimenti di cablaggio, non sostituti del DTS validato.
Firmware e build originali restano locali sotto `firmware/`; inventario nel
[README principale](../../README.md).

Evidenze di boot/recupero: `firmware/evidence/serial/2026-09-02/`,
`u26-u28a-emmc-connected/`, `u26-u28a-linux-install/`,
`u26-u28a-linux-install-retry/` e `u27-resume/`, tutte sotto la stessa
directory seriale. Le prove funzionali sono nei documenti dei moduli.
