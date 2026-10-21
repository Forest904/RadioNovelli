# Console seriale

## Collegamento e baseline live

J62 espone UART4 i.MX6, Linux `ttymxc3`, 115200 8N1; adattatore TTL 3,3 V,
solo GND/RX/TX, nessuna alimentazione dal cavo. J52 espone la stessa console
ma pin 1 e `3V3_AUX`: lasciarlo scollegato. J52 osservato popolato nonostante
NM in una BOM; il campo NM non e prova di assenza. UART5/`ttymxc4` e il tuner.

U-Boot, caricamento YMODEM/CRC e console Linux sono provati. Per una regressione
verificare cavo/livelli/baud, catturare prima del POR e distinguere prompt
U-Boot, earlycon e console kernel. Non usare updater originale: sovrascrive eMMC.
Boot RAM e indirizzi nel [contratto comune](README.md#contratto-comune).

## Strumenti ed evidenze

`tools/serial/plink-session.mjs`, con override `PLINK_PATH`; sessioni con
manifesti sotto `firmware/evidence/serial/`. COM8 compare nelle prove storiche,
non identifica automaticamente la porta attuale. Catture boot: `2026-09-02/`,
`u26-u28a-emmc-connected/`, `u26-u28a-linux-install/`,
`u26-u28a-linux-install-retry/`, `u27-resume/`.
Fonti: [accesso hardware](../hardware-baseline.md#accesso-sicuro),
[boot Linux](../linux-bringup.md#console-e-caricamento-ram).
