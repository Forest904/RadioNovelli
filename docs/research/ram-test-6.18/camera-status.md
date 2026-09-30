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
pattern e interamente 128. Anche il frame richiesto come pattern e grigio: una spiegazione solo ottica
e insufficiente. Il successivo ram20 ha confermato il registro pattern ma non
i pixel, come descritto sotto. Il cleanup ram19 ha rimosso il modulo, lasciato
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

## Risultato live ram20 e candidata ram21

La sessione live e in
`firmware/evidence/serial/2026-09-30T-module6-ram20-camera-register-audit-live-transfer2/`.
Da POR i CRC U-Boot kernel `b1bc4719`, initramfs `0d8cab36` e DTB
`c310b81b` hanno coinciso. Preflight e safe-check sono passati con rail
spente, 128 MiB CMA, nessun mount eMMC e `tainted=0`. Il probe ha letto
OV5640 con XCLK 24 MHz e il media graph ha avuto un solo bind.

Nello stesso bind la scena e le barre interne sono state acquisite ed esportate
come due UYVY da 614400 byte; lunghezze e SHA-256 host coincidono col target.
La scena e una trama di bande orizzontali e due regioni, senza oggetti
riconoscibili; range byte 103..138, 35 valori. Il pattern e interamente `0x80`.
Il fatto piu discriminante e che **tutti** i 153600 gruppi UYVY della scena
contengono quattro byte uguali. Y, U e V hanno distribuzioni identiche: non e
un'immagine UYVY credibile, anche se la sola variazione di range aveva
inizialmente superato il filtro host. Quel filtro ora respinge anche quartetti
sempre identici; il raw ram20 riprodotto passa al nuovo esito
`FAIL_IDENTICAL_UYVY_LANES`.

Il readback sotto runtime PM durante entrambi gli stream conferma
`300e=18`, `3017=7f`, `3018=fc`, VGA, `4300=3f`, `4730=00`, `4740=22`,
`501f=00`, e `503d=00` per scena / `84` per barre. Il driver riferisce bus 8,
shift 0, flags `0x55`; CSI `SENS_CONF=04008a00` e `TST_CTRL=00000000` in
entrambe le catture. Il test pattern e dunque stato programmato e letto, ma
non compare nella memoria. Questo esclude una mancata scrittura del controllo
come causa sufficiente. Non distingue ancora tra pin DVP non corrispondenti,
campionamento e trattamento dei componenti nell'IPU. Il cleanup ha lasciato
modulo rimosso, rail a zero consumer, eMMC non montata, safe-check riuscito e
`tainted=0`.

La [logica `requires_passthrough()` di Linux 6.18](https://raw.githubusercontent.com/torvalds/linux/v6.18/drivers/staging/media/imx/imx-media-csi.c)
fa elaborare l'UYVY parallelo a 8 bit dall'IPU prima della scrittura IDMAC.
**Ram21** cambia soltanto questo ramo: con lo stesso stream UYVY usa il
passthrough CSI/SMFC verso IDMAC e chiede `UYVY8_2X8` al pad di uscita CSI.
Sensore, rail, pinmux, clock, formato d'ingresso e polarita restano quelli
collaudati da ram20. Se barre/scena diventano leggibili, il trattamento IPU e
la differenza discriminante; se rimangono grigie, cercare prima dei buffer
nella connessione DVP o nel campionamento. Un errore di graph/formato e un
terzo esito, da diagnosticare nel transcript, non prova alcuna ipotesi fisica.

Ram21 e in
`firmware/ram-test-6.18/artifacts-ram21-camera-csi-passthrough/`; build
`bash tools/ram-test-6.18/camera/build-ram21.sh`. Config e DTB sono identici
a ram20; nell'initramfs cambia solo `camera-capture.sh`. Il modulo OV5640 e
identico al ram20. La build ARM, `check-dt.sh`, hash, verifica payload e 12
test host passano; un rebuild indipendente e byte-identico.

| Artefatto | Byte | CRC U-Boot |
| --- | ---: | --- |
| zImage | 5076752 | 2b556a00 |
| initramfs.cpio.gz | 17985192 | 95ec5922 |
| board.dtb | 40072 | c310b81b |

Sequenza usata nel boot ram21, dopo **POR fisico** e trasferimento della terna
con i tre CRC verificati:

```text
crc32 0x12000000 0x004d7710
crc32 0x12c00000 0x01126ea8
crc32 0x18000000 0x00009c88
setenv bootargs 'console=ttymxc3,115200n8 earlycon rdinit=/init'
bootz 0x12000000 0x12c00000:0x01126ea8 0x18000000
```

Sono seguiti un solo `camera-preflight.sh`, `camera-start.sh
CAMERA_PREFLIGHT_OK` e `capture-camera` host, con graph, due frame,
visualizzazione e cleanup verificati.
Ram21 e stata poi trasferita da POR: tre CRC coincidenti, Linux RAM, preflight
e safe-check riusciti, ID OV5640 e graph negoziato. Dieci frame scena e dieci
barre interne sono stati acquisiti in un solo bind e i due raw da 614400 byte
sono stati esportati con SHA-256 coerente. Le barre restano uniformi: con il
passthrough, U e sempre `0x00` e Y/V sono sempre `0x80`. Nella scena U resta
`0x00` e Y/V coincidono (114..129). I PNG aperti mostrano verde uniforme/bande,
non una foto o barre. Questo **non** corregge il guasto e l'uscita non e un
UYVY credibile: puo essere un effetto dell'impacchettamento generic CSI/IDMAC.
`503d=84` e ancora confermato. Cleanup, safe-check, rail e taint sono corretti;
eMMC non montata. Nessun rebind in questo boot. La stessa directory di evidenza
contiene la nuova coppia con token `d773ea1ef4b2a93e`.

### Candidata ram22: matrice DVP in un solo boot

Le considerazioni successive al frame ram20 mettono in priorita il confronto
fra fronte PCLK del sensore e CSI e l'ordine dati DVP. Sono ipotesi, non una
diagnosi provata: `4740=22` segnala PCLK attivo alto nel sensore, mentre
`CSI_SENS_CONF=04008a00` ha il bit PIX_CLK_POL a zero; il codice i.MX
[associa quel bit al campionamento su fronte di discesa](https://codebrowser.dev/linux/linux/drivers/gpu/ipu-v3/ipu-csi.c.html).
Il [datasheet OV5640](https://s1-dl.theimagingsource.com/api/2.5/packages/publication/sensor-omnivision/ov5640/98284436-e865-5de5-a517-7a514df571b6/ov5640_1.0.en_US.pdf)
documenta `4740[5]` per la polarita PCLK e `4745[2:0]` per ordine del bus e
inversione dei bit. Il rapporto elettrico effettivo fra i fronti non e stato
misurato; un byte identico su quattro lane UYVY potrebbe ancora derivare dalla
gestione del formato nell'IPU. Ram21 discrimina prima quel ramo.

La candidata `ram22-camera-dvp-diagnostic` e costruita offline sul percorso
CSI originale ram20, con kernel e DTB byte-identici. Ram21 ha acquisito frame
ma il generic passthrough ha imposto U sempre a zero: non offre un riferimento
UYVY interpretabile per la matrice. Ram22 mantiene quindi il formato CSI/IDMAC
originale e cambia solo il comportamento DVP del sensore fra gli stream.

Il modulo OV5640 espone `dvp_diag_mode` (0..4) in sysfs. A ogni stream-on, con
runtime PM e mutex del driver, cambia solo `4740[5]` o `4745[2:0]`, legge
entrambi i registri e interrompe la cattura se il readback diverge. Sei batch
da dieci frame ciascuno usano lo stesso bind, lo stesso graph e le barre
interne: riferimento normale, PCLK invertito, `4745=02`, `4745=04`, bit order
invertito (`4745=01`), e infine riferimento ripristinato. Il test modifica il
fronte relativo sul lato sensore; non equivale a una misura della forma d'onda
su J56. Ogni ultimo frame viene esportato con SHA-256, conservato come raw e
PNG, analizzato per componenti e ispezionato visivamente. Il confronto
iniziale/finale rileva anche effetti persistenti. Un solo cleanup chiude il
bind e spegne entrambe le rail; niente retry dopo unbind nello stesso boot.

La prova e discriminante solo se ogni stream completa, il pattern `503d=84`
e i registri DVP sono riletti correttamente. Se un'unica variante mostra barre
leggibili, ripetere quel modo e cercare una configurazione stabile; se nessuna
lo fa, indagare con misura elettrica PCLK/HREF/VSYNC e continuita/fan-out
D[9:2], senza reinterpretare i nomi `CAM_DOUTx` come pin die. L'assenza di
barre in tutte le varianti non dimostra da sola un difetto hardware.

Build: `bash tools/ram-test-6.18/camera/build-ram22.sh`. Il pacchetto e in
`firmware/ram-test-6.18/artifacts-ram22-camera-dvp-diagnostic/`. Il comando
host previsto, dopo preflight e start, e `capture-camera-diagnostic`. La build
usa zImage ram20 byte-identico e DTB invariato. CRC previsti: kernel
`b1bc4719` (5076712 byte), initramfs `2775a326` (17986587 byte), DTB
`c310b81b` (40072 byte).

Il test live ram22 e stato eseguito da POR con tutti e tre i CRC coincidenti.
Preflight e safe-check iniziale sono passati, con rail non richieste e CMA
128 MiB; l'OV5640 e stato identificato prima delle tabelle. `dvp_diag_mode`
era presente e inizialmente zero. Sei batch da dieci frame hanno completato
nello stesso bind, con readback e `503d=84` durante le barre. I sei raw da
614400 byte sono stati esportati con SHA-256 coerente, convertiti in PNG e
ispezionati. Ogni byte di ciascun frame e identico:

| Modo | `4740` / `4745` letti | Byte raw | Esito |
| --- | --- | --- | --- |
| baseline | `22` / `00` | `80` | uniforme |
| pclk_flip | `02` / `00` | `80` | identico alla baseline |
| order_02 | `22` / `02` | `20` | uniforme |
| order_04 | `22` / `04` | `00` | uniforme |
| bit_reverse | `22` / `01` | `00` | uniforme |
| restored | `22` / `00` | `80` | identico alla baseline |

L'evidenza e in
`firmware/evidence/serial/2026-09-30T-module6-ram22-camera-dvp-diagnostic-live/`.
Il gate host ha respinto tutti i frame per uniformita. Il cleanup target e
riuscito, `SAFE_STATUS=0`, `TAINT=0`, rail senza consumer ed eMMC non montata.
La differenza `80`/`20`/`00` prova che `4745` influenza il byte catturato,
mentre il solo cambio di polarita `4740[5]` non ha effetto visibile. Nessuna
variante produce il pattern; non e dimostrato se l'ingresso CSI vede dati DVP
statici, se il sensore emette un valore statico oppure se il percorso IPU
maschera i pixel. Il prossimo test discriminante richiede osservare PCLK,
HREF, VSYNC e piu linee DVP su J56 durante il pattern, oppure un controllo
positivo con generatore interno CSI nel kernel, prima di cambiare ancora
polarita o `data-shift` per ipotesi.

### Candidata ram23: controllo positivo interno al CSI

Non e disponibile un oscilloscopio o analizzatore logico per J56. La candidata
`ram23-camera-csi-internal-testgen` e pronta offline per un controllo a valle.
Mantiene DTB, configurazione kernel, initramfs, modulo OV5640, media graph e
script byte-identici a ram20; cambia solo `ipu-csi.c` nel kernel. Durante i
due stream scena/pattern abilita su CSI0 il generatore interno con due valori
RGB alternati e divisore del clock IPU per 24 MHz. Legge `CSI_TST_CTRL` dopo
la scrittura e disabilita il generatore a ogni stream-off. Registro, campi RGB
e divisore seguono
[l'implementazione NXP legacy di `ipu_csi_set_test_generator()`](https://coral.googlesource.com/linux-imx/+/refs/tags/4-2/drivers/gpu/imx/ipu-v3/ipu-csi.c#481).
Il generatore nasce nel CSI, dopo l'ingresso DVP: raw diversi fra i due
stream sarebbero un controllo positivo del percorso CSI/IPU/DMA. Un output
ancora uniforme e identico non prova da solo un difetto IPU, poiche il
generatore emette RGB mentre il graph resta UYVY; occorrerebbe considerare
anche la conversione di formato e i vincoli del testgen. E una prova
diagnostica RAM, non una configurazione camera da promuovere.

Build `bash tools/ram-test-6.18/camera/build-ram23.sh`; artefatti locali in
`firmware/ram-test-6.18/artifacts-ram23-camera-csi-internal-testgen/`.
La build ARM, verifica del pacchetto e rebuild byte-identico passano. CRC
previsti: kernel `7648fe3e` (5076816 byte), initramfs ram20 `0d8cab36`
(17985239 byte), DTB `c310b81b` (40072 byte). Richiede nuovo POR fisico e
`capture-camera` con lo stesso gate e cleanup ram20; **non e ancora live**.

## Audit hardware e progetto ram20

All'inizio del progetto ram20, ram19 era l'ultima baseline live con trasporto,
export e cleanup riusciti;
nessuna baseline ha ancora prodotto una foto valida. La candidata **ram20**
ha aggiunto osservabilita, senza cambiare pinmux, rail, clock, polarita o formati.
Non e una correzione dimostrata delle immagini grigie.

La revisione di RN_BOARD fogli 7/23, netlist e schema CleO pagina 8 conferma
il pinout J56 e i collegamenti seguenti. Le resistenze sono da schema;
continuita e popolazione della radio non sono state misurate in questa sessione.

| Bit modulo | J56 | Resistenza | J43 |
| --- | ---: | --- | ---: |
| CAM_DOUT0 | 19 | R681 | 82 |
| CAM_DOUT1 | 21 | R680 | 80 |
| CAM_DOUT2 | 22 | R687 | 89 |
| CAM_DOUT3 | 20 | R684 | 88 |
| CAM_DOUT4 | 18 | R683 | 86 |
| CAM_DOUT5 | 16 | R686 | 85 |
| CAM_DOUT6 | 14 | R685 | 81 |
| CAM_DOUT7 | 12 | R682 | 84 |

Il DT Android e la candidata selezionano CSI0 DATA12...19. I nomi
CAM_DOUT0...7 del modulo **non identificano** automaticamente D0...7 del die:
lo schema CleO mostra i connettori, non il fan-out interno del sensore. Il
[driver OV5640 Linux](https://raw.githubusercontent.com/torvalds/linux/v6.18/drivers/media/i2c/ov5640.c)
richiede D[9:2] per otto bit e abilita gia le linee con `3017=7f`, `3018=fc`.
L'aggiunta cieca di `data-shift=2` non rimappa i fili: il percorso IPU CSI
esaminato non usa quel campo per effettuare uno shift. La relazione interna
flat/die del modulo montato resta un'incognita, non un errore provato.

Il [datasheet OmniVision, tabella 7-15](https://files.waveshare.com/upload/d/da/OV5640_DataSheet.pdf)
indica sia `4300=32` sia `4300=3f` come UYVY; non c'e motivo documentale per
sostituire il valore mainline. Il formato interno CSI `AYUV8_1X32` e previsto
per la conversione del flusso UYVY a otto bit, non prova un bus fisico a 32 bit.
La [patch upstream DVP](https://www.spinics.net/lists/devicetree/msg208656.html)
documenta la mappatura e le polarita; le
[note applicative OmniVision](https://www.arducam.com/downloads/modules/OV5640/OV5640_Software_app_note_parallel.pdf)
richiedono coerenza dei segnali tra sensore e ricevitore.

La ricerca di casi simili ha trovato un
[OV5640/ADV212 con immagine grigia](https://ez.analog.com/video/f/q-a/7126/adv212-encoding-the-whole-image-is-gray/17463)
in cui il supporto ADI richiama il framing dei sincronismi. Il ricevitore e
pero diverso dall'IPU. Un caso
[NXP RAW8 con DMA attivo e immagini corrotte](https://community.nxp.com/t5/i-MX-Processors/RAW8-GREY-image-from-MIPI-CSI-sensor-has-displacements-to-right/td-p/925849)
riguarda MIPI e stride, non questo DVP UYVY. Nessuno dei due dimostra una
correzione applicabile alla radio: giustificano verificare configurazione e
pixel oltre ai completamenti DMA.

La conclusione ram19 va qualificata: il pattern grigio rende insufficiente
una spiegazione solo ottica, ma senza readback di `503d` e dei registri DVP
non prova che il pattern richiesto sia effettivamente uscito dal sensore.
Confidenza alta su identita, trasporto seriale e valori dei file; bassa sulla
causa dei pixel uniformi. I raw ram19 rianalizzati hanno statistiche Y/U/V
identiche: scena 125..129, pattern 128 su tutte le componenti.

Ram20 legge i registri dopo ripristino di modo/formato/controlli, prima dello
stream-on, con alimentazione runtime PM attiva e mutex del driver. Usa SCCB
split/STOP gia verificato. Registra uscite DVP, PLL, dimensioni/timing,
formatter, ISP e `503d`; un errore di lettura o pattern diverso dal controllo
richiesto ferma la cattura. Espone anche il dump CSI gia esistente, inclusi
`CSI_SENS_CONF` e `CSI_TST_CTRL`, senza scritture aggiuntive. Il driver conserva
il gate ID prima di ogni tabella specifica. Il graph negoziato e il formato
video effettivo entrano nel transcript.

Il controller host conserva raw, PNG e JSON con range, media, valori distinti
e otto bande verticali separati per Y/U/V. Un range <=8 in tutte le componenti
produce `FAIL_NEAR_UNIFORM` **dopo** export e cleanup: l'integrita SHA-256 non
puo essere confusa con il successo fotografico. Superare questo filtro
richiede comunque ispezione visiva; non certifica automaticamente le barre.

Il test discriminante ram20 e stato un solo POR, preflight, bind e
`capture-camera` con scena illuminata e contrastata. Attesi nel readback:
`300e=18`, `3017=7f`, `3018=fc`, `4730=00`, `4740=22`, `4300=3f`,
`501f=00`, VGA `3808..380b=02 80 01 e0`, e `503d=00`/`84` per scena/barre.
Sono attese derivate dal codice, non misure live. Se divergono, investigare
inizializzazione/SCCB/runtime PM prima del cablaggio. Se coincidono ma i frame
restano grigi, controllare dump CSI e poi una sola ipotesi di campionamento
PCLK; eventuali modifiche richiedono una nuova candidata, senza rebind nello
stesso boot. Un'analisi elettrica D[9:2] richiede lo schema del modulo effettivo
o misure strumentali, non e sostituibile dal solo DT.

### Pacchetto ram20 e boot

Directory locale: `firmware/ram-test-6.18/artifacts-ram20-camera-register-audit/`.
Build ripetibile da WSL: `bash tools/ram-test-6.18/camera/build-ram20.sh`.
Kernel config e DTB sono byte-identici a ram19; nell'initramfs cambiano solo
`modules/ov5640.ko` e `usr/bin/camera-capture.sh`. Il kernel aggiunge il dump
CSI. OV5640 e in-tree, vermagic `6.18.52-radionovelli-ram6-time32`, SHA-256
`932a3998dc06834696b9547959a8d8cf94ecdfeb90d0c1a4476dbaa3eabe2d49`.

| Artefatto | Byte | CRC U-Boot |
| --- | ---: | --- |
| zImage | 5076712 | b1bc4719 |
| initramfs.cpio.gz | 17985239 | 0d8cab36 |
| board.dtb | 40072 | c310b81b |

Dopo trasferimento ai tre indirizzi del contratto comune:

```text
crc32 0x12000000 0x004d76e8
crc32 0x12c00000 0x01126ed7
crc32 0x18000000 0x00009c88
setenv bootargs 'console=ttymxc3,115200n8 earlycon rdinit=/init'
bootz 0x12000000 0x12c00000:0x01126ed7 0x18000000
```

Usare la sequenza preflight/start/export/cleanup sotto descritta sostituendo
ram19 con ram20 e verificando il nuovo manifesto. Verificati offline: build
ARM, modulo in-tree/vermagic, manifesti, confronto
delle entry initramfs, schema/assert DTB, sintassi shell/Python e 11 test host.
La seconda build ha riprodotto byte per byte kernel, DTB, initramfs e payload.
Il filtro host respinge anche i due raw autentici di ram19. Questi controlli offline precedevano il test live, il cui risultato e sopra. Niente flash, `saveenv` o mount
interni; nessuna regressione delle altre periferiche e stata collaudata qui.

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

## Baseline ram19 conservata

La baseline live ram19 e conservata nella directory locale esclusa da Git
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

## Procedura live ram19, conservata come baseline

1. La prova storica ha usato ram19 completa, con modulo in-tree e manifesto
   riportati sopra.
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
   spegnere e ripartire da POR con una nuova candidata. Risoluzioni superiori, orientamento/QR
   e regressioni delle altre periferiche restano verifiche successive di
   qualifica/integrabilita;
   non sono ulteriori condizioni del collaudo funzionale della foto.

## Gate e incognite

La camera passa a `verificata: foto VGA via seriale` soltanto con scena e pattern
interno riconoscibili. Ram19 ha gia chiuso acquisizione fresca, doppio
trasferimento integro, apertura sul computer e cleanup pulito, ma entrambi i
frame sono uniformi. Il test discriminante e stato il readback ram20 descritto sopra: il codice
abilita gia D[9:2] e il valore `503d=84` e confermato live. Manca la prova
del fan-out interno del modulo e del dato prima del trattamento IPU.
Non cambiare piu variabili elettriche insieme.

## Risultato live 2026-09-28/29

Sessione canonica ram19:
`firmware/evidence/serial/2026-09-29T-module6-ram19-camera-photo-pattern-final-live/`.
Ram19 e stata trasferita integralmente da POR e i CRC U-Boot `de5eada5`,
`aa298df9`, `c310b81b` hanno coinciso col manifesto. Preflight, doppia rail,
XCLK 24 MHz, SCCB split/STOP, ID OV5640 e graph unico sono riusciti. Nello stesso
bind sono stati acquisiti ed esportati due frame UYVY da 614400 byte; l'host ha
verificato separatamente lunghezza e SHA-256, creato i PNG e li ha aperti.
L'ispezione mostra scena quasi uniforme 125..129 (cinque valori) e pattern
interno completamente uniforme 128. Il cleanup ha confermato modulo rimosso,
rail a zero consumer, nessun mount eMMC e `tainted=0`. Questa prova localizza il
difetto ma non qualifica i pixel camera.

La sessione precedente ram17 e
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
trasferimento degli artefatti. Ram20 ha misurato la configurazione effettiva;
ram21 e ram22 hanno poi isolato passthrough, PCLK e ordine dati. Non cambiare
piu variabili elettriche insieme.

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
python3 tools/ram-test-6.18/camera/verify-artifacts.py firmware/ram-test-6.18/artifacts-ram20-camera-register-audit --audit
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
