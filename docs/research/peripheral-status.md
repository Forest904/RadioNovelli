# Stato delle periferiche

Questa e l'unica matrice di avanzamento. `Verificato` significa prova live del percorso indicato; non estende il risultato a prestazioni o funzioni non osservate.

| Periferica | Stato | Evidenza corrente | Prossimo gate |
| --- | --- | --- | --- |
| console J62/UART4 | verificato | U-Boot e shell Linux interattivi a 115200 8N1 | nessuno |
| boot RAM | verificato | kernel/initramfs/DTB trasferiti e CRC controllati da POR | mantenere non persistente |
| eMMC | identificata, non collaudata nel nuovo stack | `8GSD4R`, circa 7,28 GiB | lettura controllata solo quando necessaria |
| MAX98089 | verificato nel percorso testato | card ALSA, playback e capture 48 kHz | cuffie, microfoni e route restanti |
| TPA3116D2 | verificato nel percorso speaker | sequenza power/fault/unmute e cleanup ripetibili | qualifica potenza/distorsione solo con strumenti |
| speaker interni L/R | verificato | sette toni separati 220-1760 Hz e FM udibile | separazione stereo con sorgente adatta |
| antenna e T4B FM | verificato funzionalmente | 78 seek, 87,6-107,4 MHz, cold boot e ascolto | eventuale qualifica RF strumentale |
| RDS | verificato limitatamente | PI `0x5201`, `R1`, testo coerente a 87,6 MHz | almeno due stazioni con PI same-tune |
| DAB controllo/scansione | verificato come interfaccia | ClearDB, AutoSearch 0..40, polling e Stop | riferimento RF DAB indipendente |
| DAB ricezione/audio | non verificato | zero servizi freschi in tutte le prove | ricevitore/antenna/generatore noto |
| display LVDS | parziale | output grafico visibile nel sistema sperimentale | cold boot RAM, mode e test pattern |
| backlight | parziale | illuminazione osservata | mappare PWM/GPIO e range sicuro |
| touch | verificato limitatamente | input FocalTech a `0x38`, risposta osservata | eventi raw, assi, bordi e orientamento |
| Wi-Fi WL1837 | verificato funzionalmente | due POR RAM: SDIO TI `0097:4076`, WL18xx PG 2.2, firmware `8.9.1.0.3`, IRQ GPIO6_IO11, scan 2,4/5 GHz; WPA2-PSK/CCMP, DHCP, DNS, ping Internet e HTTP riusciti; cleanup `tainted=0` | eventuale qualifica RF/throughput e rete enterprise; aggiungere `regulatory.db` prima di ampliare i canali operativi |
| Bluetooth/BLE | non verificato nel nuovo stack | hardware e firmware originali identificati | UART/reset, HCI, scan e audio out |
| microSD | storico soltanto | funzionava nel sistema originale | enumerazione USB e lettura di media test |
| CD/DVD | storico soltanto | funzionava nel sistema originale | power USB, enumerazione e lettura disco |
| camera | storico soltanto | funzionava nel sistema originale; modello non identificato | identificazione sensore e capture |
| microfoni | non verificati | connettori e route di schema | capture separata a guadagno prudente |
| cuffie | non verificate | jack RN_CB e route codec di schema | detect e playback a basso livello |
| manopole/pulsanti | parziale | power-off lungo osservato | eventi GPIO/encoder e debounce |
| LED/PCA9685 | design confermato | indirizzo previsto `0x60`; vecchio DT usava `0x70` | probe e singolo canale a duty basso |
| RTC PCF85063 | driver-bound | comunicazione, power-loss segnalato | batteria e retention |
| INA226 3,3/5 V | verificato limitatamente | circa 3,2825 V e 5,0125 V; variazione T4B osservata | confronto con multimetro |
| LTC2944 batteria | design confermato | bus/indirizzo da schema | scaling, sense resistor e letture |
| modem Telit | non verificato | hardware e SIM path di schema; SIM ora disponibile | identity USB/UART prima del servizio dati |
| Ethernet | porta assente | MAC presente ma carrier senza MagJack | adattatore USB-Ethernet |

## Regole

- Non trasformare `design confermato`, `enumerato` o `driver-bound` in `verificato` senza test funzionale.
- Registrare separatamente controllo, dati, prestazioni e uso applicativo.
- Aggiornare questa matrice e il documento specialistico esistente; non creare un nuovo diario.
- La golden baseline [FM e speaker](ram-test-6.18/audio-fm-validated.md) non deve essere retrocessa a causa del DAB ancora aperto.
