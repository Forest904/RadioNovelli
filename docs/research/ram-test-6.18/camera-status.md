# Camera OV5640: risultati e vincoli

## Percorso verificato

J56 ospita un sensore identificato live come OV5640. Il percorso DVP/CSI0
produce scene VGA 640x480 UYVY e barre colore corrette con **HREF invertito
solo al CSI**. La qualifica non si estende ad autofocus, 5 MP, video o altre luci.

| Bundle | Risultato acquisito | Limite |
| --- | --- | --- |
| ram24 | A/B/A nello stesso bind: HREF invertito produce scena/barre, normale torna grigio; sei export con hash concordi | Nessuna misura elettrica delle linee DVP |
| C1/C2 r8 | Candidata fissa da POR, 12 foto RAM e 24 persistenti integre dopo POR | Gate volontario C1 di 20 scatti non raggiunto |
| r12 | Autoboot, anteprima, uscita/rientro e due foto fino a 26 | Non qualifica da sola l'autoboot Bluetooth |
| C2 r16 | Tre stream da POR, verso orizzontale e movimento confermati, galleria/1:1/touch, Wi-Fi/Beats/FM e cleanup | Nessun nuovo scatto: quota quasi piena; CD e rollback non provati |

Il bundle r16 e stato selezionato temporaneamente in U-Boot; la selezione
persistente resta U27. Non considerarlo gia promosso come sistema di prodotto.
Le 26 foto occupano 33.061.392 su 33.554.432 byte: 493.040 liberi non bastano
per un RAW. Nessuna foto eliminata nel collaudo r16. Il messaggio UI di rifiuto
e ancora generico; la lentezza percepita della preview non e una misura FPS.

## Configurazione da preservare

- GPIO_5/CCM_CLKO1 a 24 MHz, non GPIO_0; PWDN GPIO5_IO20 alto attivo,
  RESET GPIO5_IO24 basso attivo.
- Rail 3,3 V GPIO1_IO08 e 5 V GPIO4_IO14, non `boot-on`; proxy dei rail del
  modulo, non tensioni interne del die. Attesa startup 10 ms per rail,
  cleanup 5 V prima di 3,3 V; PWM illuminazione non pilotato.
- Mainline `ov5640` come modulo, media i.MX6, mux parallelo e DVP 8 bit su
  DATA12..19. Identita `0x300a/0x300b=0x5640` prima delle tabelle sensore;
  ID diverso/errore ferma il probe e spegne le rail.
- Probe locale con sequenza NXP e letture SCCB separate da STOP; tre tentativi.
  `get_mbus_config()` espone i flag DT al CSI.
- Fix HREF circoscritto al CSI0 parallelo UYVY: `CSI_SENS_CONF=04008a02`.
  Non invertire anche DT/sensore e non cambiare insieme PCLK, VSYNC o bit order.

I tentativi con solo PCLK/ordine DVP non hanno prodotto immagini valide.
Il fan-out interno del die resta ignoto; il testgen CSI ram23 non e stato
avviato. Sono informazioni utili per evitare diagnosi gia superate, non gate
da ripetere prima di usare il percorso VGA valido.

## Ciclo di vita e archivio

Un solo bind per boot. Ram17 ha prodotto un Oops V4L2 `prepare_ext_ctrls`
al rebind: il problema non e dichiarato risolto. Fra scatti/preview usare
stream-off e runtime PM, senza ricreare il graph. Uscire dalla pagina non
esegue unbind. `Concludi test`, errore grave o timeout rendono definitiva la
chiusura fino al POR. La galleria resta consultabile a sensore spento.

Servizio proprietario di V4L2, richieste UI asincrone, nessun ioctl o storage
nel thread LVGL. Cattura Camera e audio si escludono; galleria non ferma
l'ascolto. Cleanup deve verificare helper/modulo assenti dopo chiusura finale,
rail inattive, p10 `ro` in C2 e `tainted=0`. Il check RAM richiede invece
eMMC non montata e non va indebolito per adattarlo a C2.

R16 separa limite setup 12 s dal primo frame 10 s dopo `STREAMON`;
lease client 3 s, stop preview 8 s, cleanup finale 10 s. Il precedente
watchdog includeva ~9,8 s di setup nei 10 s del primo frame. Le miniature
erano gia caricate: non erano la causa del blocco. Live r16: primo setup
9868 ms e primo frame 263 ms dopo stream-ready; due rientri ~4924/4944 ms.

C1: `/run/radio4g-camera/`, fino a 32 scatti, quota 32 MiB, dati volatili.
C2: `/persist/radio4g-data/camera/v1/`, stessa quota e riserva minima 64 MiB
per sistema/update. RAW, miniatura e metadati con dimensioni/formato/hash,
build e tempi; nessuna eliminazione automatica. Consultazione in sola lettura.
Salvataggio/eliminazione riusano lock U27, identita p10, temporanei, fsync,
rename, sync e ritorno `ro`; non alterano preferenze/reti/bond.

## Bundle e prove conservate

Build: `bash tools/prototype-ui/camera/build-bundle.sh /percorso/output-nuovo`.
Sorgenti: `tools/prototype-ui/camera/` e `tools/prototype-ui/ui/camera_view.c`.
Kernel, modulo OV5640, DTB, initramfs e app devono essere coerenti.
R16: `firmware/ui-prototype/camera-r16-complete/bundle/`, riproduzione
byte per byte in `repro/`; `ALL-SHA256SUMS` include archivio sorgenti.
Initramfs SHA-256 `b103117259e4467c86876947ccee726af7d1323dc49fc98700d362d9c830c637`.
Boot temporaneo `/bundles/camera-fc9a6e5ea60ec899/boot`, senza `saveenv`.
La suite offline r16 ha superato 43/43 test; non prova i gate non esercitati live.

Catture sotto `firmware/evidence/serial/`:

- `2026-09-28T-module6-ram17-camera-photo-final-live2/`: Oops al rebind.
- `2026-10-10T-module6-ram24-camera-href-live/`: confronto HREF e raw validi.
- `2026-10-10T-module6-c1-r8-live/` e `-resume/`: C1/C2, foto e POR.
- `2026-10-11T-module6-final-r12/`: preview e archivio fino a 26 foto.
- `2026-10-11T-module6-r15-preflight/` e `2026-10-11T-module6-r15-live/`:
  contengono anche diagnosi e collaudo r16; il nome della cartella non indica
  l'ultima versione provata. Manifesti verificati nella sessione originale.

## Limiti e prossimo test

Misurare FPS e latenza delle fasi V4L2/conversione/render/salvataggio prima
di ottimizzare; prima di un nuovo scatto serve quota adeguata preservando le
26 foto. Schermo intero, swipe, zoom e rotazione sono richiesti ma non
collaudati; Elimina esiste con conferma ma non e stato esercitato in r16.
Zoom/rotazione devono conservare RAW/metadati originali. Eventuale revisione
delle partizioni richiede inventario, recupero e migrazione espliciti.

Restano C1 20 scatti, altra luce/distanza, riavvii UI, arresto durante
acquisizione/salvataggio, rollback, CD e selezione persistente del bundle.
Confidenza alta sul percorso VGA/HREF e sui risultati r16 osservati;
prestazioni, autofocus, altre risoluzioni e retention sotto fault non qualificati.

## Hardware e autorita delle fonti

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


### Identita e contraddizioni

Il sensore live e OV5640. Il progetto Cadence RN_CB etichetta invece OV5642
sul ramo parallelo: non identifica il modulo montato. Il DT Android
`firmware/ram-test-6.18/android-original-audit.dts` descrive `ov564x@3c`,
alias accettato anche per OV5642: utile per pinctrl, non per identita.

Il riferimento locale `firmware/reference/camera/DS_CleO-Camera.pdf`
(SHA-256 `FCE123903245ED6EFDC3E06CCBC12AE54AB1E511140B2CC224E467728B31E3E6`)
descrive CleO-CAM1 OV5640 con pinout CN3 inverso a J56. E compatibilita di
progetto, non prova di popolazione. Nel riferimento 3,3 V alimenta regolatori
onboard, 5 V i LED; schema core 1,2 V e testo commerciale 1,5 V discordano.
Non imporre tensioni al die sulla base di questa divergenza. L'utente non
osserva LED flash; il percorso qualificato conserva entrambe le rail.

Modulo/flat osservati inseriti; INA226 mostra assorbimento sulla 3,3 V.
Mancano misure dirette di rail, XCLK e singole linee J56: la riuscita dei
frame non sostituisce una misura elettrica.
