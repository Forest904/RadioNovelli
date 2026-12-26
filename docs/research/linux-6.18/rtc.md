# RTC PCF85063

PCF85063 verificato a radio accesa. Ripetere la lettura dopo spegnimento elettrico e verificare il recupero dell’ora invalida.

## Diagnostica L02 offline del 6 novembre 2026

Lo snapshot espone disponibilita di `RTC_VL_READ`, flag e invalidita dati;
`--time-status` li esporta separatamente dall'attestazione HTTPS.
La lettura non corregge l'ora e non cancella flag. Fault test con ioctl
simulati coprono assenza, ioctl non supportato, power-loss e lettura fallita
su host/sanitizer/ARM. Retention fisica resta aperta.


## Hardware e percorso osservato

PCF85063 su bus Linux I2C0, indirizzo `0x51`, `/dev/rtc0`.
RTC -> driver Linux -> hctosys -> ora di sistema; la UI distingue origine,
validita e ora attendibile per HTTPS. Non confondere numerazione bus Linux
con etichette controller SoC.

## Prove live e limiti

Sul boot temporaneo L01-L04 del 21 novembre 2026, dopo POR il driver ha
segnalato `Power loss detected, invalid time`; `hwclock -r -u` e fallito con
`RTC_RD_TIME: Invalid argument`, Linux era al 1970. La nuova app ha riportato
`rtc_invalid=1`, `rtc_voltage_flags=1`, `https_trusted=0`. Il fault viene
quindi esposto senza promuovere un'ora inattendibile; la retention resta aperta.

`hctosys=1` con ora valida; indicazione power-loss rifiutata. Senza batteria
la retention fallisce nei cicli POR/WDOG. Con batteria principale e senza
cavo la radio rimane accesa e RTC/Linux avanzano concordi: non dimostra
retention a radio realmente spenta. U25 ha verificato Salva/rilettura,
Italia/UTC, NTP e Web HTTPS. SNTP multi-server non autenticato; rifinitura
del titolo UI non rivista live. Non e qualificato il risveglio per sveglia.

## Percorso di regressione

Dopo preflight concordato confrontare RTC, ora Linux, `hctosys` e power-loss
prima di correggere l'ora. Ripetere Salva/rilettura U25, poi NTP con rete
valida e HTTPS. Il test discriminante L02 e retention dopo spegnimento reale,
con riferimento temporale esterno: un reboot o la rimozione del cavo non bastano.
Nessun reset dell'RTC o set automatico per nascondere un dato invalido.

## Sorgenti ed evidenze

`tools/ram-test-6.18/common/rtc-probe.sh` offre read/set/sync; set modifica
l'RTC e sync l'ora Linux, quindi non sono letture innocue. L'app usa
`app/src/platform/workers/time_status.c` e policy nel core.
Catture `rtc-*`, `u25-*` sotto `firmware/evidence/serial/`; contesto in
[ora e arresto](application.md#display-standby-ora-e-arresto).
Nessun artefatto autonomo RTC completamente qualificato per retention.
