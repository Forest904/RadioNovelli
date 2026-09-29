# Camera: ricerca e piano di collaudo

## Stato

Il boot RAM del 2026-09-28 con `ram16-camera-photo-dualrail-final` ha chiuso
l'identita hardware: la correzione CLKO1 da GPIO_0 a GPIO_5 ha ripristinato
SCCB, il chip ha risposto a `0x300a/0x300b` come OV5640 e il sensore e comparso
nel media graph. La prima cattura ha poi trovato due difetti software: il
driver OV5640 non esponeva `get_mbus_config()` richiesto da i.MX IPU e lo script
usava il comando `timeout`, assente dall'initramfs.

La candidata `ram17-camera-photo-mbus-final` conserva integralmente
kernel, DTB, rail, clock, SCCB e gate d'identita di ram16. Aggiunge soltanto la
propagazione dei flag del bus DT al CSI, un watchdog shell senza dipendenze e
il cleanup con unbind I2C prima di `rmmod`. Una prova incrementale live ha
acquisito dieci frame VGA UYVY, esattamente 6144000 byte, SHA-256
`e77d2752349f5111fd4d5efb581acc41b6a839b24c79bbf679b5087d4057d5d4`.
Il caricamento incrementale ha impostato il taint out-of-tree: questa prova
valida ID, negoziazione del graph e completamenti DMA, ma il successivo esame
del frame grigio impedisce di considerarla prova dei pixel DVP corretti.

Il 2026-09-28 la candidata ram17 completa e stata inoltre trasferita e avviata
da POR. I tre CRC U-Boot hanno coinciso con il manifesto; Linux 6.18.52 ha
avviato l'initramfs senza mount eMMC, con modulo OV5640 in-tree e
`tainted=0`. `camera-preflight.sh` e `camera-safe-check.sh` hanno confermato
CMA 128 MiB, rail camera non richieste e GPIO enable bassi. La radio e stata
spenta prima di `camera-start.sh`: questo boot chiude il gate di integrita e
stato iniziale, ma non aggiunge una foto ne sostituisce il gate end-to-end.

Nel boot successivo ram17 ha superato nuovamente CRC, preflight, identity gate e
ha catturato dieci frame freschi. L'export del decimo frame e arrivato fino al
marker finale con cleanup riuscito, ma il decoder host lo ha correttamente
rifiutato: il printk asincrono `random: crng init done` si era inserito nel mezzo
di una riga base64. Un retry nello stesso boot, dopo unbind/rebind, ha poi
prodotto un Oops nel core V4L2 `prepare_ext_ctrls`; quel boot e stato invalidato
e richiede POR, non ulteriori retry.

Il payload della prima cattura ram17 e stato recuperato forensicamente dal
transcript eliminando esclusivamente la riga printk osservata: lunghezza e
SHA-256 coincidono con quelli dichiarati dal target. Il PNG e stato realmente
aperto sul PC, ma non mostra una scena: e quasi uniforme grigio, con soli sette
valori byte fra 123 e 129 e leggere bande orizzontali. E quindi una foto
autentica ma non valida per il collaudo. I dieci completamenti DMA non bastano
a dimostrare che i pixel del sensore abbiano attraversato correttamente DVP/CSI.

La candidata `ram19-camera-photo-pattern-final` mantiene byte-identici kernel,
DTB e modulo OV5640 di ram17/ram18 e cambia soltanto l'initramfs. Integra il fix
seriale ram18 e, nello stesso bind, acquisisce prima dieci frame della scena e
poi dieci frame con le barre colore generate internamente dall'OV5640. Esporta
gli ultimi due frame con hash indipendenti, apre entrambi i PNG e conclude con
un solo cleanup. Il confronto e discriminante: barre corrette con scena grigia
localizzano il problema nel ramo ottico/configurazione sensore; entrambe grigie
localizzano il problema nel percorso DVP/CSI. Il decoder resta fail-closed.
Ram19 e riproducibile byte-per-byte. Il test da POR ha verificato entrambi gli
export e aperto i PNG: la scena contiene cinque valori fra 125 e 129 e il
pattern e interamente 128. Anche le barre generate dentro il sensore si perdono,
quindi ottica ed esposizione sono escluse e il difetto resta nel
trasferimento/configurazione DVP/CSI. Il cleanup ha rimosso il modulo, lasciato
entrambe le rail a zero consumer, eMMC non montata e `tainted=0`. Non eseguire
unbind/rebind nello stesso boot.

Nella precedente fase ram15 la diagnosi live aveva usato, soltanto in `/tmp`,
un modulo con la sequenza GPIO dei driver NXP legacy, tre letture ID e una pausa
limitata per misure. Il log aveva
confermato XCLK 24 MHz nel clock framework, PWDN fisico basso e RESETn fisico
alto; tutte e tre le letture di `0x300a` hanno ricevuto NACK. Anche la prova con
5V_CAM contemporaneamente alta non ha cambiato il risultato. Una lettura
forzata `I2C_RDWR` a `0x3c` ha fallito e la scansione alimentata non ha trovato
indirizzi camera alternativi. Ogni prova si e conclusa con entrambe le rail
basse, modulo rimosso e `tainted=0`.

La candidata integra la sequenza legacy, il minimo `t4` di 20 ms, tre tentativi
e letture SCCB separate da STOP, ma nessun codice diagnostico. Seleziona
esplicitamente `CKO2 <- OSC24M` nel DT. Non e una camera USB/UVC: usa DVP/CSI.

La ricerca ha chiuso interfaccia e modello del sensore sull'unita osservata:

```text
OV564x DVP 8 bit @ 0x3c -> J56 -> IPU1 CSI0 -> V4L2
```

CleO-CAM1 indica OV5640, mentre il riferimento RN_CB etichetta OV5642 per il
ramo parallelo. La lettura live `0x300a/0x300b` ha risolto la discordanza per
questa radio: il sensore montato risponde come OV5640. La conferma precedente
di modulo, flat e orientamento non era da sola sufficiente a identificarlo.

## Evidenze separate

### Progetto elettrico

Lo schema `hardware/10. Board/10.4 rn_board.pdf`, foglio 23, e la netlist
`hardware/3. DOC_17LK10401B_RN_BOARD_V4/OTHER/NEUTRAL-RN_BOARD_04.txt`
dimostrano J56 Molex `52437-2471`, FFC 24 vie 0,5 mm bottom-contact, due rail
commutate e il bus parallelo:

| J56 | Segnale | J56 | Segnale |
| ---: | --- | ---: | --- |
| 1-2 | GND | 13 | CAM_XCLK |
| 3 | CAM_SDA | 14 | CAM_DOUT6 |
| 4 | 5V_CAM | 15 | GND |
| 5 | CAM_SCL | 16 | CAM_DOUT5 |
| 6 | CAM_RESET# | 17 | CAM_PCLK |
| 7 | CAM_VD/VSYNC | 18 | CAM_DOUT4 |
| 8 | CAM_PWDN | 19 | CAM_DOUT0 |
| 9 | CAM_HD/HREF | 20 | CAM_DOUT3 |
| 10-11 | 3V3_CAM | 21 | CAM_DOUT1 |
| 12 | CAM_DOUT7 | 22 | CAM_DOUT2 |
| 23 | 5V_CAM | 24 | CAM_PWM0 |

Q71/Q72 commutano `3V3_CAM`; Q69/Q70 commutano `5V_CAM`. Le resistenze di
pull-down sugli enable e la topologia MOSFET dimostrano rail spente con enable
basso e abilitate con enable alto. I 100 uF sono a monte dei MOSFET,
sui rail di ingresso, non sulle uscite commutate.

### Descrizione firmware legacy

Il DT Android recuperato in
`firmware/ram-test-6.18/android-original-audit.dts` contiene, diversamente da
quanto indicava il primo handoff, `ov564x@3c` su I2C1, CSI ID 0, clock CKO a
24 MHz, PWDN GPIO5_IO20 e reset GPIO5_IO24. Il pinctrl seleziona esattamente
CSI0 DATA12...19, PIXCLK, VSYNC, HSYNC e il tuple raw `0x230/0x600`, che su
i.MX6DL e `GPIO_5/CCM_CLKO1`. RN_BOARD foglio 7 collega CAM_XCLK a J42-99.
`ov564x` non identifica
il modello: nei driver NXP 4.1.15 sia OV5640 sia OV5642 accettano quell'alias.

Il binario U-Boot
`u-boot.imx.emmc_LNK001-R3-LLAD00A1-devel-md_d455535600`, estratto dal locale
`firmware/UBOOT.zip`, contiene la stringa `Cleo-Camera Module TURN OFF ...`.
SHA-256 del binario: `368E093DB404F4DF61EF9378F07C40DB255B89A242D49FBC591D517C07BD6110`.
La stessa routine porta bassi legacy GPIO 8 e 110, cioe GPIO1_IO08 e
GPIO4_IO14: sono i due enable camera descritti dal progetto.

### Identita del modulo: evidenze discordanti

Il datasheet FTDI `FT_001308`, conservato localmente come
`firmware/reference/camera/DS_CleO-Camera.pdf` con SHA-256
`FCE123903245ED6EFDC3E06CCBC12AE54AB1E511140B2CC224E467728B31E3E6`,
identifica `CleO-CAM1`, OV5640 5 MP e FFC 24 vie 0,5 mm. Il pinout CN3 del
modulo corrisponde esattamente a J56 in ordine inverso: CN3 pin 1 e J56 pin 24
sono PWM0, fino a CN3 pin 24 e J56 pin 1 GND. Non e una semplice somiglianza
di famiglia, ma prova la compatibilita del progetto, non quale modulo sia stato
effettivamente montato.

Il sorgente Cadence `hardware/10. Board/10.5 RN_CB.DSN` contiene invece le
etichette `CSI CMOS Sensor OV5642 5M Pixel` per il ramo parallelo e
`MIPI CMOS Sensor OV5640 5M Pixel` per il ramo MIPI. J56 espone il ramo
parallelo. Il BOM disponibile riguarda RN_CB e non identifica il modulo camera
installato; l'etichetta di progetto non basta quindi a dichiarare OV5642 sulla
radio osservata.

Lo schema del modulo di riferimento CleO dimostra inoltre che:

- `CAM_3V3` alimenta i regolatori onboard: lo schema etichetta le uscite
  CAM_2V8 e CAM_1V2; il testo commerciale cita un regolatore core 1,5 V.
  Questa contraddizione vendor non autorizza a imporre tensioni sul sensore;
- su CleO-CAM1 `CAM_5V` alimenta il driver dei quattro LED bianchi;
- PWDN e attivo alto, RESETn attivo basso, HD e VD attivi alti;
- PWM0 controlla l'illuminazione.

Questa descrizione del modulo CleO non prova la popolazione dell'unita osservata.
Lo schema RN_BOARD aggiornato porta sia `3V3_CAM` sia `5V_CAM` direttamente a
J56 e l'operatore non osserva LED flash. La candidata ram17 tratta quindi
entrambe come ingressi del modulo; `CAM_PWM0` resta non pilotato. Sul riferimento
CleO il segnale entra nell'EN del driver RT9300A, il cui datasheet ammette il
floating per disabilitare i LED.

### Unita osservata

L'operatore ha confermato modulo e flat inseriti correttamente, rail spente e
nessuna illuminazione visibile prima del probe. La telemetria INA226 prova un
nuovo assorbimento sulla 3,3 V quando GPIO1_IO08 e alto. Le prove ram15 sul pad
GPIO_0 non produssero ACK; ram16 sul GPIO_5 corretto ha invece letto OV5640,
completato il media graph e, con la patch bus caricata in RAM, acquisito dieci
frame VGA. Non sono disponibili
misure dirette ai pin J56 o una forma d'onda XCLK: 3V3_CAM, XCLK, PWDN, RESETn,
SCL e SDA non sono misurabili direttamente perche non sono disponibili
multimetro o oscilloscopio. Il successo SCCB e video live rende non piu attuale
l'ipotesi di un guasto elettrico sul percorso camera.

## Implementazione Linux 6.18

La candidata usa il driver mainline `ov5640` e il media driver i.MX5/6 ancora
in staging nel kernel 6.18.52:

- `CONFIG_MEDIA_SUPPORT=y`, controller/V4L2 e supporto camera;
- `CONFIG_VIDEO_MUX=y` e `CONFIG_MUX_MMIO=y` per il mux parallelo descritto
  da `ipu1_csi0_mux` e il relativo provider IOMUXC;
- `CONFIG_VIDEO_IMX_MEDIA=y` per IPUv3 CSI0;
- `CONFIG_VIDEO_OV5640=m` per impedire qualsiasi power-on automatico;
- endpoint DVP 8 bit verso `ipu1_csi0_mux`;
- DATA12...19, PCLK, HSYNC e VSYNC identici al pinctrl Android;
- XCLK CKO a 24 MHz sul pad GPIO_5/CCM_CLKO1 coerente con il DT Android e
  J42-99; le precedenti candidate usavano erroneamente GPIO_0;
- PWDN GPIO5_IO20 attivo alto e RESET GPIO5_IO24 attivo basso, come nel DT
  Android recuperato;
- regolatore 3,3 V su GPIO1_IO08 e regolatore 5 V su GPIO4_IO14, entrambi non
  `boot-on` e consumati esclusivamente dal nodo camera;
- `DOVDD` e `DVDD` sono proxy del rail modulo 3,3 V; `AVDD` e proxy del rail
  modulo 5 V. Non descrivono le tensioni interne del die. Il bulk abilita i
  consumer in parallelo ma attende che entrambi i rail abbiano completato i
  rispettivi 10 ms di startup prima della sequenza GPIO; il cleanup spegne 5 V
  prima di 3,3 V;
- GPIO5_IO20 e unicamente PWDN; il precedente doppio uso hog/PWDN e stato
  eliminato.
- patch locale del probe OV5640: abilita solo XCLK, alimentazione, PWDN e RESET,
  riproduce la sequenza GPIO dei driver NXP OV5640/OV5642, tenta tre volte la
  lettura di `0x300a/0x300b` e poi spegne; la lettura usa due trasferimenti con
  STOP come i driver NXP OV5640/OV5642, non il repeated-start del mainline.
  Nessuna funzione di scrittura dati SCCB e raggiungibile nell'helper d'identita;
- soltanto dopo ID `0x5640` il probe esegue la normale inizializzazione OV5640.
  ID `0x5642` o lettura fallita causano stop, rail off e nessuna cattura.
- `get_mbus_config()` restituisce i flag paralleli gia analizzati dal DT; questo
  soddisfa il requisito esplicito di `imx-media-csi` senza codificare una seconda
  copia delle polarita nel driver;

L'initramfs aggiunge `ov5640.ko`, `media-ctl`, `v4l2-ctl` e sei script.
Non esiste un loader automatico: al prompt iniziale sensore, XCLK e rail
restano spenti. `camera-start.sh` richiede il token esplicito
`CAMERA_PREFLIGHT_OK`.

## Artefatti candidati

La candidata corrente e conservata nella directory locale esclusa da Git
`firmware/ram-test-6.18/artifacts-ram19-camera-photo-pattern-final/`. Kernel,
DTB e modulo OV5640 sono byte-identici a ram17/ram18; cambia soltanto
l'initramfs.

| Artefatto | Byte | CRC U-Boot | SHA-256 |
| --- | ---: | --- | --- |
| `zImage` | 5076648 | `de5eada5` | `7f361bce25ad3ccaa622d4c42a373d0ef57ae2b93afedadfcb0e5b6087d4d0f4` |
| `initramfs.cpio.gz` | 17985028 | `aa298df9` | `f63bad03e9c71421ac56f4c2dc2b89b5a7242b53ae06102e687ed64132480591` |
| `board.dtb` | 40072 | `c310b81b` | `ccc6f7bae2b6bb48e47f3199f1a5da9eefdf5d1bfd516459ad4e539a0b8f4606` |

Comando previsto dopo trasferimento e CRC:

```text
crc32 0x12000000 0x004d76a8
crc32 0x12c00000 0x01126e04
crc32 0x18000000 0x00009c88
setenv bootargs 'console=ttymxc3,115200n8 earlycon rdinit=/init'
bootz 0x12000000 0x12c00000:0x01126e04 0x18000000
```

## Procedura live, ciclo minimo

1. Avviare esclusivamente la candidata ram19 completa. Il modulo OV5640
   impacchettato e in-tree, ha vermagic del kernel e SHA-256
   `2a923fa09f99998c8463f92c0b8d993c317abc4a3eee07ce7ae5aaac48428cd3`.
2. Avviare questa candidata ram19 da POR con cattura seriale, senza eMMC, e
   lanciare `camera-preflight.sh`. Senza strumenti, `camera-safe-check.sh` deve
   confermare bassi entrambi i GPIO enable; questo prova lo stato dei controller,
   non la tensione fisica su J56. Questo passo e gia riuscito una volta sulla
   candidata ram17; dopo ogni spegnimento va comunque ripetuto, perche il
   sistema e gli artefatti risiedono esclusivamente in RAM.
3. Solo se il preflight e coerente:

   ```text
   camera-start.sh CAMERA_PREFLIGHT_OK
   ```

   Il log deve contenere `identity module rails requested: 3V3_CAM + 5V_CAM`,
   seguito da XCLK 24 MHz, PWDN basso e RESETn alto. Il marker prova che entrambe
   le richieste regolatore sono riuscite e hanno completato lo startup; senza
   strumenti non prova le tensioni fisiche su J56. Il driver usa runtime
   PM: circa un secondo dopo il probe puo spegnere rail e clock; questo e
   normale. Non forzare power/control per aggirare il driver. Se l'ID e
   `0x5642`, registrare `CAMERA_ID=0x5642` e fermarsi: il vecchio driver NXP
   non e stato portato alla cieca nello stack 6.18. Se l'ID e `0x5640`, il bind
   deve creare il subdevice `ov5640 ...-003c`.
4. Nel controller seriale host `plink-session.mjs`, eseguire:

   ```text
   {"op":"capture-camera"}
   ```

   Lo script acquisisce dieci frame scena, abilita `test_pattern=1` sul
   subdevice OV5640 senza unbind, acquisisce dieci frame di barre colore e
   ripristina `test_pattern=0`. Trasferisce gli ultimi due frame UYVY da 614400
   byte via base64 seriale, con token e SHA-256 indipendenti, poi esegue cleanup
   automatico. Il computer verifica lunghezza/hash/stato cleanup, conserva i
   raw, converte entrambi in PNG tramite FFmpeg, registra range e numero di
   valori byte e richiede l'apertura nel visualizzatore Windows.
5. Aprire/ispezionare effettivamente `camera-<token>-scene.png` e
   `camera-<token>-pattern.png`. Il primo deve mostrare la scena reale e il
   secondo barre colore riconoscibili. L'evento `camera-viewer-requested`
   prova solo la richiesta al sistema operativo: non dimostra visualizzazione.
   Registrare la conferma visiva nella sessione e in questo documento.
   Il collaudo funzionale camera e concluso soltanto quando la scena e
   realmente aperta e riconoscibile e il pattern conferma il percorso digitale.
6. Non ripetere unbind/rebind nello stesso boot: ram17 ha provocato un Oops
   V4L2 in questa condizione. Se l'export fallisce, verificare il cleanup,
   spegnere e ripartire da POR con ram19. Risoluzioni superiori, orientamento/QR
   e regressioni delle altre periferiche restano verifiche successive di
   qualifica/integrabilita;
   non sono ulteriori condizioni del collaudo funzionale della foto.

## Gate e incognite

La camera passa a `verificata: foto VGA via seriale` soltanto con scena e pattern
interno riconoscibili. Ram19 ha gia chiuso acquisizione fresca, doppio
trasferimento integro, apertura sul computer e cleanup pulito, ma entrambi i
frame sono uniformi. Il prossimo test discriminante piu semplice e verificare
nel datasheet/sorgenti vendor quali uscite OV5640 portano gli otto bit del bus e
che il driver 6.18 abiliti D[9:2] in modalita DVP 8 bit; soltanto dopo vengono
polarita e timing del ricevitore CSI. Non cambiare piu variabili insieme.

## Risultato live 2026-09-28/29

Ram19 e stata trasferita integralmente da POR e i CRC U-Boot `de5eada5`,
`aa298df9`, `c310b81b` hanno coinciso col manifesto. Preflight, doppia rail,
XCLK 24 MHz, SCCB split/STOP, ID OV5640 e graph unico sono riusciti. Nello stesso
bind sono stati acquisiti ed esportati due frame UYVY da 614400 byte; l'host ha
verificato separatamente lunghezza e SHA-256, creato i PNG e li ha aperti.
L'ispezione mostra scena quasi uniforme 125..129 (cinque valori) e pattern
interno completamente uniforme 128. Il cleanup ha confermato modulo rimosso,
rail a zero consumer, nessun mount eMMC e `tainted=0`. Questa prova localizza il
difetto ma non qualifica i pixel camera.

La sessione piu recente e
`firmware/evidence/serial/2026-09-28T-module6-ram17-camera-photo-final-live2/`.
Ram17 ha superato i CRC `de5eada5`, `904a3b18`, `c310b81b`, boot RAM, preflight
e safe-check con `tainted=0`, quindi ha identificato OV5640 con rail doppia,
XCLK 24 MHz e SCCB split/STOP. La prima esecuzione ha catturato dieci frame
UYVY, 6144000 byte, ed esportato un frame da 614400 byte con digest dichiarato
`ddf8c4efa15cedde1e21267176f59f969b1b277b2c6e77351907c34a4e2b565b`.
Il target ha concluso `status=0`, rail a zero consumer, modulo rimosso e
`tainted=0`; l'host non ha creato raw/PNG perche il printk
`random: crng init done` aveva contaminato il base64 ed e stato rifiutato.
Una ricostruzione forense successiva ha rimosso solo quella esatta riga dal
transcript e ha prodotto
`camera-bdf172f413da7846-forensic-recovered.uyvy/.png`; i 614400 byte hanno lo
stesso digest dichiarato dal target. L'immagine aperta e quasi uniforme: range
123..129, sette valori unici, media 126,704 su entrambi i byte pari/dispari e
solo 618 variazioni fra byte adiacenti. Non rappresenta una scena e non supera
il gate fotografico.

Dopo questo cleanup, un secondo `camera-start.sh` nello stesso boot ha creato
un ulteriore media graph. Il successivo `v4l2-ctl` e terminato con Oops NULL in
`prepare_ext_ctrls`; il marker finale non e arrivato e il controller e scaduto.
La shell non ha poi risposto agli interrupt, quindi non esiste cleanup formale
per il retry: lo spegnimento fisico e obbligatorio. Questo esito non regredisce
il primo percorso di cattura, ma dimostra che il rebind nello stesso boot non e
un percorso supportato per il collaudo.

Ram18 incorpora i due fix emersi: mascheramento/ripristino del console loglevel
nel solo blocco dati e scelta dell'ultimo media graph. I due script sono stati
anche trasferiti in RAM e verificati con SHA-256 `09e7030a...` (export) e
`ded4f84c...` (capture); il retry non puo pero qualificarli perche il kernel era
gia passato attraverso unbind/rebind. Il frame grigio ha reso insufficiente una
semplice ripetizione ram18: ram19 aggiunge la coppia scena/pattern interno nello
stesso bind e un solo cleanup.

La precedente sessione di solo preflight e
`firmware/evidence/serial/2026-09-28T-module6-ram17-camera-photo-final-live/`.
La candidata ram17 completa ha superato i CRC U-Boot `de5eada5`, `904a3b18` e
`c310b81b` ed e stata avviata con `rdinit=/init`. Il preflight osservato live ha
confermato Linux 6.18.52, modulo OV5640 SHA-256
`2a923fa09f99998c8463f92c0b8d993c317abc4a3eee07ce7ae5aaac48428cd3`,
CMA 128 MiB, nessun mount eMMC, rail disabilitate, GPIO enable bassi e
`tainted=0`; ha concluso con `RAM17_PREFLIGHT_PASS`. La radio e stata spenta
prima del probe e dell'export, quindi non esistono una foto ram17 o un cleanup
post-cattura da promuovere. Il ledger `commands.jsonl` conserva trasferimenti e
comandi, ma `rx.bin` e `readable.log` di questa sessione sono vuoti: al prossimo
boot la cattura seriale deve conservare anche l'output ricevuto.

Poiche lo spegnimento perde il contenuto RAM, ogni nuova prova riparte dal
trasferimento degli artefatti. Non ripetere ram19 invariata: il prossimo ciclo
deve cambiare una sola ipotesi sul bus DVP dopo la verifica offline della
mappatura dati e della configurazione di uscita 8 bit.

La sessione ram16/patch bus e
`firmware/evidence/serial/2026-09-28T-module6-ram16-camera-dualrail-gpio5-live/`.
Kernel, initramfs e DTB ram16 hanno superato i CRC U-Boot e il boot non ha
montato eMMC. Il probe ha riportato XCLK 24 MHz, superato il gate d'identita e
registrato `ov5640 0-003c`. La cattura iniziale si e fermata per
`get_mbus_config()` mancante; il modulo corretto trasferito in RAM ha eliminato
l'errore e acquisito dieci frame VGA UYVY, 6144000 byte, SHA-256 `e77d2752...`.
Il cleanup aggiornato con unbind ha spento entrambe le rail e rimosso il modulo.
Il taint 4096 deriva esclusivamente dal caricamento incrementale del modulo non
impacchettato, quindi impone il reboot ram17 prima del collaudo finale.

La cattura canonica e
`firmware/evidence/serial/2026-09-28T-module6-ram15-camera-photo-final-live3/`;
il boot completo e nella sessione `...-final-live/`. Evidenze osservate:

- artefatti caricati con CRC U-Boot corretti; Linux 6.18.52 interamente in RAM;
- preflight completo, CMA 128 MiB, quattro nodi video, rail off e nessun mount
  eMMC;
- sequenza finale: `xclk=24000000`, `pwdn_raw=0`, `reset_raw=1`, tre NACK su
  `0x300a`;
- `i2ctransfer -f` a `0x3c` senza ACK; scansione alimentata con soli dispositivi
  preesistenti `0x40`, `0x44`, `0x51` (`UU` a `0x3c` indica soltanto il client
  riservato dal driver);
- 5V_CAM alta contemporaneamente non cambia il risultato;
- tutte le quattro combinazioni raw di PWDN/RESET sono rimaste senza ACK e
  senza indirizzi camera alternativi; la 3,3 V assorbe circa 28 mA in ogni stato;
- il modulo finale `d9014e73...` con letture SCCB separate da STOP e attesa
  `t4` di 20 ms e stato trasferito e provato isolatamente: tre NACK anche qui;
- una diagnostica del GPIO1_PSR durante CKO ha campionato solo livello basso.
  Poiche il pad e muxato come uscita CLKO e non come GPIO/SION, questo non prova
  da solo l'assenza della forma d'onda; ha motivato il parent clock esplicito;
- cleanup finale riuscito, rail basse, modulo assente e `tainted=0`.

Non e stata acquisita ne trasferita una foto. La periferica resta non
collaudata; l'esito localizza il problema prima del media graph, del DMA e del
formato immagine.

La candidata successiva `ram15-camera-photo-sccb-clockfix-final` e stata poi
caricata integralmente in RAM con CRC U-Boot `de5eada5`, `be5b62a5` e
`30e951c2`. Il boot ha confermato Linux 6.18.52, CMA 128 MiB, nessun mount eMMC,
rail camera inattive e il parent esplicito OSC24M -> CKO2 -> CKO a 24 MHz.
Il modulo impacchettato ha dichiarato `SCCB split transfers with STOP`, ma tutte
le tre letture ID sono rimaste NACK. Il cleanup automatico ha lasciato entrambe
le rail spente, modulo rimosso e `tainted=0`. La correzione clock/SCCB e quindi
validata come eseguita, ma non risolve l'assenza di risposta elettrica.

Una successiva finestra diagnostica limitata a tre secondi ha verificato il
clock mentre il probe era ancora alimentato: `cko`, `cko2`, `cko2_podf` e
`cko2_sel` mostravano tutti contatori prepare/enable pari a 1, frequenza
24 MHz e consumer `0-003c`; il regolatore 3,3 V mostrava tre consumer attivi.
Il framework prova dunque che il gate clock e abilitato durante il NACK, anche
se senza oscilloscopio non puo provare la forma d'onda sul pin J56-13. Cleanup
ancora riuscito con rail spente e `tainted=0`; il build offline e stato poi
ripristinato al modulo finale SHA-256 `d9014e73ec3fff28d2d255145887c9ed7ecdab79ed264ec1a41fb0df16557c2b`.

Il nodo `camera@21` comparso nel log del rescue 6.6 non e la webcam J56: il DTB
locale decompilato lo identifica come decoder analogico `adi,adv7180` dietro il
mux della carrier RN_CB. Non costituisce quindi un indirizzo alternativo
OmniVision e non modifica l'evidenza del DT Android `ov564x@3c` su I2C1.

## Revisione offline dello stack

- Kernel: VIDEO_MUX richiede V4L_PLATFORM_DRIVERS; MUX_MMIO implementa
  il provider `mmio-mux`. Entrambi devono essere built-in. Il precedente
  boot senza provider e conservato nella cattura locale
  `firmware/evidence/serial/2026-09-27T-module6-ram15-camera-live/`.
- DMA: `imx-media-capture.c` usa `vb2_dma_contig_memops`. CMA/DMA_CMA
  con 128 MiB riduce il rischio di fallimento dei buffer contigui, soprattutto
  ad alta risoluzione. Verificare CmaTotal/CmaFree live e regressione display.
- Power/PWDN: il DT Android usa GPIO5_IO20 come PWDN. Il precedente hog sullo
  stesso pin avrebbe impedito il percorso completo ed e stato rimosso insieme
  al gruppo pinctrl duplicato. Entrambi i rail J56 sono ora consumer del nodo
  camera e devono essere verificati bassi prima e dopo il test.
- Clock: il nuovo DT seleziona esplicitamente CKO2 da OSC24M e instrada CKO a
  CKO2; GPIO_5/CLKO1 espone questo mux come nel tuple Android `0x230/0x600` e
  nel percorso J42-99 -> CAM_XCLK. La frequenza assegnata resta 24 MHz. Il
  precedente GPIO_0 spiegava perche il clock framework risultava attivo senza
  provare una forma d'onda sul pin J56-13.
- Driver: il mainline `ov5640.c` originale inizializza registri prima del chip
  ID; la patch locale sposta una lettura fail-closed davanti a ogni tabella e
  viene verificata staticamente durante la build. Dopo ID valido il driver
  gestisce reset attivo basso/PWDN attivo alto, DVP UYVY e autosuspend. Le tre
  supply modellano i due enable del modulo (due handle condividono 3V3_CAM e uno
  usa 5V_CAM): non dichiarano le tensioni interne del die. Il driver non imposta
  tensioni.
- Scripts: preflight e cleanup controllano gli enable nei rispettivi GPIO
  controller; il cleanup esegue unbind prima di `rmmod`. Errori/segnali tentano
  cleanup e ne riportano l'esito. Un watchdog shell limita la cattura a 30 s
  senza dipendere dall'applet `timeout`, risultata assente live. Ram19 richiede
  due batch esatti da 6144000 byte e conserva l'ultimo frame di ciascuno;
  imposta il test pattern tramite il controllo V4L2 del subdevice e lo
  ripristina prima del cleanup.
- Builder: estrae solo APK elencati e verificati, in una directory temporanea
  nuova; non cancella ricorsivamente un percorso derivato dal workspace.
- Il reboot software ha terminato con `Reboot failed -- System halted`:
  pianificare POR fisico e ritrasferimento completo; non presumere DRAM
  conservata dopo spegnimento.

Fonti pubbliche confrontate con il sorgente locale Linux 6.18.52:

- [Datasheet ufficiale Bridgetek CleO-CAM1](https://brtchip.com/wp-content/uploads/2021/09/DS_CleO-Camera.pdf)
- [Driver OV5640 NXP 4.1.15](https://raw.githubusercontent.com/nxp-imx/linux-imx/imx_4.1.15_2.0.0_ga/drivers/media/platform/mxc/capture/ov5640.c)
- [Driver OV5642 NXP 4.1.15](https://raw.githubusercontent.com/nxp-imx/linux-imx/imx_4.1.15_2.0.0_ga/drivers/media/platform/mxc/capture/ov5642.c)
- [Driver OV5640 mainline Linux 6.18](https://raw.githubusercontent.com/torvalds/linux/v6.18/drivers/media/i2c/ov5640.c)
- [CSI i.MX media di Linux 6.18](https://raw.githubusercontent.com/torvalds/linux/v6.18/drivers/staging/media/imx/imx-media-csi.c)
- [API V4L2 subdevice di Linux 6.18](https://raw.githubusercontent.com/torvalds/linux/v6.18/include/media/v4l2-subdev.h)
- [Binding DT OV5640 di Linux 6.18](https://raw.githubusercontent.com/torvalds/linux/v6.18/Documentation/devicetree/bindings/media/i2c/ovti,ov5640.yaml)
- [Datasheet ufficiale RT9300A/B](https://www.richtek.com/assets/product_file/RT9300A%3DRT9300B/DS9300AB-05.pdf)

Verifica ripetibile del pacchetto:

```text
python3 tools/ram-test-6.18/camera/verify-artifacts.py firmware/ram-test-6.18/artifacts-ram19-camera-photo-pattern-final
```

Eseguire anche `common/check-dt.sh` sul build corrispondente. La candidata
non puo essere dichiarata finale di produzione o priva di bug prima dei gate live.

Verifiche offline eseguite su `ram19-camera-photo-pattern-final`: modulo in-tree
con vermagic corretto, simbolo `ov5640_get_mbus_config`, schema e asserzioni
del DTB impacchettato inclusi entrambi i
rail, controllo statico dell'ordine power -> ID -> power-off -> init,
assenza di primitive di scrittura nell'helper ID, sintassi shell/Python, fixture
GPIO, test seriale e conversione FFmpeg, hash manifest, opzioni kernel,
identita byte-per-byte degli script impacchettati e riproducibilita completa del
payload. Il verificatore rifiuta esplicitamente il marker del hold diagnostico.
Ram19 e il suo rebuild sono byte-identici per tutti gli artefatti e payload.
Il test host copre entrambi i frame, contaminazione, truncation, token, cleanup
e conversione FFmpeg (9/9); `check-dt.sh` passa sul DTB invariato. Gli ioctl
V4L2, SCCB, completamenti DMA, coppia scena/pattern, doppio export, apertura PNG
e cleanup sono stati osservati live su boot pulito ram19. Restano invalidi i
pixel ricevuti, uniformi anche con il pattern interno.
