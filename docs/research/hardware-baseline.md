# Baseline hardware Radio4G

## Autorita e revisioni

L'hardware non deve essere modificato. La baseline di produzione e costituita da:

| Blocco                | Evidenza principale                                                                                                               | Revisione                                  |
| --------------------- | --------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------ |
| carrier RN_BOARD      | [schema](<../../hardware/10.%20Board/10.4%20rn_board.pdf>), [pacchetto V4](<../../hardware/3.%20DOC_17LK10401B_RN_BOARD_V4/RN_BOARD_V4.pdf>) | schema `04_00_04`, PCB V4, settembre 2018 |
| connector board RN_CB | [schema](<../../hardware/10.%20Board/10.6%20rn_cb.pdf>), [BOM](<../../hardware/2.%20BOM-RN_CB-CB/2.1%20BOM-RN_CB-CB.XLSX>)          | schema`03_00_05`, BOM CB, settembre 2018 |
| batteria              | [specifica](<../../hardware/10.%20Board/10.1%2010401-BATTERY-AD.XLSX>)                                                             | AD                                         |
| cablaggi              | [specifica](<../../hardware/10.%20Board/10.2%2010401-CAB-BC_specifica.XLSX>)                                                       | BC, sette cablaggi                         |

`hardware/10. Board/` e l'unica copia operativa degli schemi correnti. La precedente cartella `hardware/9. Schemi_Elettrici/`, byte-identica, e stata rimossa. I pacchetti di fabbricazione RN_BOARD V4 e RN_CB V3 sono estratti nelle rispettive cartelle per accesso diretto; gli ZIP ridondanti sono stati rimossi.

Una voce `NM` esprime la classificazione di quella tabella, non prova da sola l'assenza sull'unita. J52 e un caso noto: nel pacchetto RN_BOARD V4 `BOM_R&D` lo indica NM, `BOM_XY` assegna un componente e l'unita ispezionata lo ha popolato.

## Architettura

- SoM Leila con i.MX6 DualLite, 2 GiB rilevati da U-Boot/Linux e console SoC UART4.
- eMMC `8GSD4R` da circa 7,28 GiB rilevata, da non montare o scrivere durante il bring-up RAM.
- Carrier RN_BOARD V4 e scheda connettori RN_CB V3.
- Hub USB di carrier, porte esterne, lettore ottico e bridge microSD.
- Display LVDS, touch I2C, camera DVP 8 bit su J56; l'unita osservata ha risposto
  live come OV5640 a `0x3c` e ha prodotto dieci frame VGA. Codec audio MAX98089
  e amplificatore TPA3116D2.
- Wi-Fi/Bluetooth TI WL1837, modem cellulare Telit LE910V2 e tuner Keystone T4B.
- Controlli rotativi, PCA9685 per illuminazione, RTC, gauge batteria e monitor INA226.

## Accesso sicuro

J62 e il connettore di servizio preferito. Espone UART4 i.MX6, `ttymxc3`, 115200 8N1 ed e previsto per cavo FTDI TTL 3,3 V. Collegare soltanto GND, RX e TX; non collegare alimentazione dall'adattatore.

J52 espone la stessa console ma il pin 1 porta `3V3_AUX`; usarlo solo lasciando scollegato il pin di alimentazione. J62 e J52 non sono la UART applicativa del tuner: il T4B usa UART5, `ttymxc4`.

Il boot alternativo USB configurato in U-Boot e distinto dall'updater di produzione. L'updater decifra un pacchetto nominato esattamente e sovrascrive partizioni eMMC: non e un metodo di accesso e non deve essere provato durante il bring-up.

### Ethernet

La carrier osservata espone MAC/FEC, segnali e test point, ma manca il
MagJack della revisione storica. La presenza del MAC nel Device Tree non
giustifica una voce Ethernet nella UI. Nessun percorso cablato qualificato.
Un eventuale adattatore [USB](linux-6.18/usb.md) richiederebbe prove di
driver, link, DHCP, DNS, traffico e rilascio senza interferire con gli altri client.

## Mappa delle periferiche

| Funzione        | Collegamento e stato hardware                                                              |
| --------------- | ------------------------------------------------------------------------------------------ |
| display         | LVDS channel 0 su J38; progetto corrente annota famiglia`T070102600`                     |
| touch           | I2C3, indirizzo`0x38`, famiglia FocalTech                                                |
| camera          | J56 DVP 8 bit, I2C1 `0x3c`, XCLK su GPIO_5/CLKO1; unita osservata OV5640; scene/barre VGA valide con HREF invertito al CSI; ripetibilita Runtime PM aperta |
| audio           | MAX98089 U32 a`0x10`, MCLK 12,288 MHz, SoM su porta fisica S2/AUD4                       |
| amplificatore   | TPA3116D2 U33, controllato da GPIO power/fault/mute e rele speaker                         |
| tuner           | T4B Z23 su J59/J60; UART attraverso R694/R695, opzione I2C non montata                     |
| antenna radio   | ingresso combinato FM/Band III`CON2`; collegamento seguito visivamente sull'unita        |
| Wi-Fi/Bluetooth | WL1837 U35; Wi-Fi su USDHC1, enable EIM_A18/GPIO2_IO20 e IRQ GPIO6_IO11; Bluetooth su UART3 e enable GPIO6_IO31; OE attivo basso dei traslatori su segnale SoM separato `TRASLATOR BT_3V3` |
| cellulare       | Telit LE910V2, USB/UART e SIM; non ancora collaudato nel nuovo Linux                       |
| microSD         | bridge USB; ram12 RO qualificata; scroll7 WAV/MP3 con limiti documentati                |
| RTC             | PCF85063 a`0x51`; comunicazione osservata, retention non qualificata                     |
| batteria        | LTC2944 a`0x64`; scaling e calibrazione ancora da verificare                             |
| monitor rail    | INA226: U7`0x40` sulla 3,3 V, U8 `0x44` sulla 5 V; vecchie etichette Android invertite |
| LED             | PCA9685 U44, indirizzo individuale previsto`0x60`                                        |

## Percorso FM e audio protetto

Riesame offline DAB del 4 novembre: foglio 24 e netlist V4 distinguono
`DAB_KEYST_PWRON` (ingresso POWER_ON attraverso Q68) dalle rail commutate
Q66/L87 e Q74, con bypass J55 e J63 distinti. Un readback GPIO non dimostra
power-cycle o tensioni effettive; nessuna nuova ispezione della popolazione
sulla radio. [Analisi e limiti](linux-6.18/dab.md#approfondimento-alimentazione-e-coda-uart-4-novembre).

Lo schema RN_BOARD, pp. 16-18 e 24, supporta il percorso poi verificato live:

```text
antenna -> CON2/T4B -> LOUT/ROUT -> MAX98089 INB1/INB2
        -> mixer -> TPA3116D2 -> rele -> speaker interni
```

La prova funzionale completa e in [Golden baseline antenna FM e speaker](linux-6.18/audio.md). Il risultato verifica il percorso pratico, non le prestazioni RF o audio assolute.

Per la Camera, i frame grigi ram17/ram19 sono superati dalla prova ram24:
HREF invertito al CSI produce scene e barre VGA valide. Sulla nuova radio
scroll7 foto e riapertura dopo POR sono riuscite, mentre una preview successiva
ha fallito Runtime PM/CSI. Rail e GPIO restano verifiche dei controller live,
non misure elettriche ai pin J56; prove e limiti in [Camera](linux-6.18/camera.md).

## Contraddizioni da mantenere visibili

- I DTB storici descrivono codec, display, touch e carrier differenti; un nodo DT non prova la popolazione hardware.
- Il pannello e il controller touch non sono stati identificati fotograficamente fino al codice esatto.
- J52 contraddice il campo NM della BOM principale.
- RN_CB etichetta OV5642 sul ramo parallelo, mentre CleO-CAM1 indica OV5640;
  la lettura live `0x300a/0x300b` identifica come OV5640 soltanto l'unita
  osservata e non riscrive la storia progettuale delle altre popolazioni.
- La posizione e l'efficienza RF dell'antenna in Band III non sono provate dalla ricezione FM.
- SoM schematico completo e parametri di calibrazione batteria non sono disponibili.
- Nel circuito Bluetooth `GPIO6_IO31` pilota soltanto `BT_EN_1V8` attraverso
  R322/R323. R328 collega invece il segnale SoM separato `TRASLATOR BT_3V3`
  (J43-18) all'OE attivo basso comune di U47/U65-U68; R329 lo porta basso.
  Lo schema completo del SoM non e disponibile, quindi l'origine di J43-18
  resta ignota, mentre la connettivita della carrier e confermata dal netlist.
