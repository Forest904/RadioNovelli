# Batteria e gauge LTC2944

Carica grezza e misure su R19 non bastano per una percentuale. Calibrare lettura e soglie a batteria bassa.

## Contratto L01 offline del 6 novembre 2026

Sonda manuale LTC2944 a indirizzo 0x64: controllo, carica raw, tensione e
corrente raw; nessuna modifica configurazione o lettura status che cancelli
allarmi. Il driver Linux disponibile configura il chip durante il probe:
non viene abilitato automaticamente nel DTB. Conversioni tensione/corrente
basate sul driver Linux locale `ltc2941-battery-gauge.c`, con aritmetica
64 bit e resistenza di sense esplicita anche nel segno. Carica raw non e
una percentuale. Nessuna calibrazione o politica batteria reale abilitata.


## Hardware noto e fonti

LTC2944 a `0x64` nel progetto; batteria e cablaggi descritti dalle specifiche
AD/BC in [hardware](../hardware-baseline.md#autorita-e-revisioni).
Lo schema completo SoM e i parametri di calibrazione non sono disponibili.
Lo schema indica R19 da 10 mΩ come shunt del gauge; valore montato,
scaling live, capacità utilizzabile e relazione fra valore raw e stima di
carica non sono qualificati.

## Corrente a batteria dopo arresto · 7 dicembre 2026

Arresto dal pannello con alimentatore collegato, poi distacco del cavo con
batteria inserita. Circa 10 minuti dopo il distacco, a radio ancora arrestata,
il multimetro ha indicato **−2 mV ai capi di R19**. Con la polarità indicata
per la prova (rosso SENSE+, nero SENSE−) e i **10 mΩ nominali** del foglio 2,
la lettura equivale a circa **200 mA di scarica**. Valore effettivo dello shunt
montato e risoluzione del tester non annotati. È una lettura puntuale esterna
al gauge. [Tensioni misurate nella stessa prova](power.md#stato-corrente-e-prove-di-shutdown).

## Stato live

Sul boot temporaneo L01-L04 del 21 novembre 2026, `0x64` non ha risposto
su `/dev/i2c-0` ma ha risposto su `/dev/i2c-2`: controllo raw 60, carica
raw 32766, tensione e corrente raw 0. La sonda ha marcato la tensione
`uncalibrated`; lo zero non dimostra batteria scarica o assente. Serve
verificare popolazione, alimentazione e condizioni di misura.

Non esiste un percorso LTC2944 completo validato da proporre come golden
baseline. La radio accesa a batteria con RTC avanzante dimostra quel solo
comportamento; letture INA226 non equivalgono a misura della carica.
Vedere [RTC](rtc.md), [monitor rail](ina226.md) e [matrice](../../qualification.md).

## Prossima prova discriminante

Dopo R07, L01/F05: identificare bus/dispositivo e configurazione senza
modificarla, confrontare schema e popolazione, determinare sense resistor e
scaling, poi letture utili confrontate con strumento. Solo successivamente
calibrare stima carica/autonomia e policy di batteria bassa. Conservare dati
raw, unita, stato alimentazione e configurazione prima/dopo ogni modifica.
Non mostrare percentuali o imporre arresti da tensioni nominali inventate.
Nessun artefatto, driver attivo o procedura di calibrazione e qui dichiarato
qualificato. Mancanze esplicite, non compatibilita implicita.
