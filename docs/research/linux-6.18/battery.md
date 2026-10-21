# Batteria e gauge LTC2944

## Hardware noto e fonti

LTC2944 a `0x64` nel progetto; batteria e cablaggi descritti dalle specifiche
AD/BC in [hardware](../hardware-baseline.md#autorita-e-revisioni).
Lo schema completo SoM e i parametri di calibrazione non sono disponibili.
Sense resistor, scaling, capacita utilizzabile e relazione fra valore raw e
stima di carica non sono qualificati.

## Stato live

Non esiste un percorso LTC2944 completo validato da proporre come golden
baseline. La radio accesa a batteria con RTC avanzante dimostra quel solo
comportamento; letture INA226 non equivalgono a misura della carica.
Vedere [RTC](rtc.md), [monitor rail](ina226.md) e [matrice](../peripheral-status.md).

## Prossima prova discriminante

Dopo R07, L01/F05: identificare bus/dispositivo e configurazione senza
modificarla, confrontare schema e popolazione, determinare sense resistor e
scaling, poi letture utili confrontate con strumento. Solo successivamente
calibrare stima carica/autonomia e policy di batteria bassa. Conservare dati
raw, unita, stato alimentazione e configurazione prima/dopo ogni modifica.
Non mostrare percentuali o imporre arresti da tensioni nominali inventate.
Nessun artefatto, driver attivo o procedura di calibrazione e qui dichiarato
qualificato. Mancanze esplicite, non compatibilita implicita.
