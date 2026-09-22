# Stato delle periferiche

Matrice sintetica dei percorsi osservati live. `Verificato` vale soltanto per il percorso indicato; progetto elettrico, firmware storico o solo probe non bastano.

| Periferica | Stato | Percorso verificato | Residuo |
| --- | --- | --- | --- |
| console J62/UART4 | verificato | U-Boot e Linux su `ttymxc3`, 115200 8N1 | nessuno |
| boot RAM | verificato | YMODEM -> CRC U-Boot -> zImage/initramfs/DTB -> `rdinit=/init`, senza eMMC | mantenere non persistente durante il bring-up |
| eMMC | identificata, non collaudata | `8GSD4R`, circa 7,28 GiB; mai montata nei test RAM | lettura controllata solo quando necessaria |
| MAX98089 | verificato nei percorsi provati | ALSA 48 kHz -> playback/capture -> cuffie e mixer speaker | microfoni e route non ancora chiusi |
| TPA3116D2 | verificato | GPIO power/fault/unmute -> amplificatore -> cleanup inverso | qualifica potenza/distorsione strumentale |
| speaker interni L/R | verificati | MAX98089 -> TPA3116D2 -> speaker interni, toni e FM udibili | separazione stereo con sorgente adatta |
| speaker esterni L/R | verificati | route separate -> RL2/J34 sinistro, RL1/J33 destro | nessuno |
| cuffie L/R | verificate | MAX98089 -> jack, scale separate e T4B INB1/INB2 udibile | jack detect non qualificabile sul cablaggio attuale |
| microfoni | sospesi | MIC2 acquisisce, ma senza voce riconoscibile | microfono noto su J19 o headset compatibile |
| T4B FM | verificato | UART5 PIO -> T4B -> `STREAM_Search Forward` -> MAX98089 -> speaker/cuffie | eventuale qualifica RF |
| RDS | verificato limitatamente | stessa sintonia FM -> PI/PS/radiotext coerenti | seconda stazione same-tune |
| DAB controllo | verificato | UART5 -> ClearDB/AutoSearch/poll/Stop | ricevitore o sorgente Band III nota |
| DAB ricezione/audio | non verificato | nessun servizio fresco osservato | gate RF indipendente |
| Wi-Fi WL1837 | verificato | USDHC1/SDIO -> `wl18xx` -> `wlan0` -> WPA2/DHCP/DNS/IP/HTTP -> cleanup | RF/throughput, enterprise, `regulatory.db` |
| display LVDS | verificato | IPUv3 -> LDB -> LVDS -> 1024x600 RGB565, otto barre stabili da POR | nessuno nel profilo corrente |
| backlight | verificato con limite | PWM1/GPIO_9 -> regolazione visibile fino al minimo | zero software resta acceso al minimo; spegnimento con alimentazione radio |
| touch | verificato | I2C3 `0x38` -> `edt_ft5x06` -> eventi raw, bordi e cinque punti | orientamento semantico della futura UI |
| manopole | verificate | GPIO quadratura -> due `rotary-encoder` -> `REL_DIAL` in entrambi i versi | comportamento applicativo UI |
| power/mute | verificati | push sinistro -> `KEY_POWER`; push destro -> `KEY_MUTE`; press/release attivi bassi | comportamento applicativo UI |
| LED manopole | verificati | I2C3 `0x60` -> PCA9685 canale 0 -> entrambi gli anelli -> OE/registri ripristinati | altri canali/colori quando richiesti dalla UI |
| Bluetooth/BLE | non verificato | hardware e firmware storico identificati | UART/reset, HCI, scan e audio |
| microSD | storico | funzionava nel sistema originale | power, enumerazione e lettura |
| CD/DVD | storico | funzionava nel sistema originale | power USB, enumerazione e lettura |
| camera | storico | funzionava nel sistema originale; sensore non identificato | identificazione e frame |
| RTC PCF85063 | driver-bound | bus e driver comunicano; power-loss segnalato | batteria e retention |
| INA226 3,3/5 V | verificato limitatamente | letture circa 3,2825 V e 5,0125 V | confronto con multimetro |
| LTC2944 batteria | design confermato | bus/indirizzo da schema | scaling, sense resistor e letture live |
| modem Telit | non verificato | hardware e SIM path da schema | power sicuro, identita USB/UART, SIM e rete |
| Ethernet | porta assente | MAC presente, nessun MagJack/carrier | adattatore USB-Ethernet |

## Documenti operativi

- [Audio, FM e speaker](ram-test-6.18/audio-fm-validated.md)
- [Wi-Fi e rete](ram-test-6.18/wifi-network-validated.md)
- [Display, touch e controlli](ram-test-6.18/display-touch-controls-validated.md)
- [DAB](ram-test-6.18/dab-status.md)

La golden baseline audio/FM non va retrocessa per periferiche ancora aperte. Aggiornare questa matrice solo dopo un risultato live osservabile e ripetibile.
