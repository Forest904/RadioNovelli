# Camera OV5640

Foto riaperte dopo riavvio su altra unità. Ripetere preview, scatto, spazio insufficiente e galleria.

## Consolidamento archivio offline del 19 dicembre

La candidata `consolidation-1` costruisce l'indice dalla dimensione e dai
metadati dei file. Il daemon verifica i RAW e la miniatura un record per
volta quando è inattivo, esclude record corrotti e rivede l'indice dopo
un'eliminazione. L'apertura della foto conserva la verifica completa;
la miniatura usa il file RGB565 già salvato tramite capacità opzionale
del protocollo, con fallback alla lettura completa per helper precedenti.
Scatto, formati v1, orientamento e controllo quota restano compatibili.
[Contratto p4](emmc.md#consolidamento-transazioni-offline-del-19-dicembre).

Misura host su tmpfs, archivio artificiale da 128 foto: indice metadati
1,05–1,69 ms, scansione completa 285–286 ms, singola foto 2,87–3,10 ms,
miniatura 0,007–0,014 ms. La prova misura il percorso software, non il
tempo di accesso sulla eMMC. R07/R06 PASS; i test incrociati di client e
helper precedente coprono anteprima, scatto, rotazione, corruzione,
annullamento e cleanup. Il gate integrato conferma il precedente bilancio
di scrittura del fixture. [Gate e prova live discriminante](application.md#consolidamento-offline-del-19-dicembre-2026).

## Scatto con diretta continua e galleria avanzata

La candidata `camera-portal-1` seleziona il RAW dopo la richiesta durante la
diretta VGA. Il worker salva la coppia di RAW in background mentre il servizio
continua a distribuire i frame dell’anteprima. È ammesso uno scatto in corso.
Il riscontro sul display precede la conferma di salvataggio, che arriva dopo
verifica e ritorno di p4 in sola lettura. Il servizio indicizza il solo record
appena verificato dopo uno scatto riuscito.

Nella vista foto si passa alla foto successiva con swipe a sinistra e alla
precedente con swipe a destra. **Ruota** salva un passo di 90° in senso orario
e aggiorna foto e miniatura. L’orientamento è associato al record in
`/data/radio4g/v1/camera-orientation`, incluso nell’export Camera. I RAW,
le miniature su disco e il formato record v1 restano leggibili dalle release
precedenti. Se il servizio Camera espone soltanto v1, la UI usa il percorso
compatibile e la rotazione non viene mostrata.

Il bundle offline `p4-ac3045b1c62ea098` abbina UI, daemon, programma di
anteprima e helper. Due build ARM e due payload sono identici.
SHA-256 del payload `b0c53817094941808f0029660345b7c8616f1460c93d9d335825b7259f97a05e`.
Diretta continua e rotazione richiedono i componenti Camera abbinati alla UI.
Il bundle documenta la verifica offline. Il collaudo sulla radio è rinviato
alla pubblicazione del prossimo bundle cumulativo.
Per il collaudo con galleria popolata, confrontare almeno 20 scatti sulla stessa
unità, distinguendo scelta del frame, intervallo massimo fra aggiornamenti
del pannello, verifica del record e ritorno RO. Gli obiettivi sono p95 entro
300 ms alla scelta del frame, nessuna pausa oltre 500 ms e p95 del salvataggio
inferiore del 20% rispetto alla baseline. Tempi e orientamento dopo POR
restano da verificare sulla radio.

## Stato corrente

**PASS mirato sul candidato Browser/MMC `p4-2437d4cf858088d6`: dieci cicli
su due boot il 3 novembre**, cinque per boot, con anteprima, scatto, Galleria,
uscita/rientro confermati. Record `00000005`-`00000014`, quattro file ciascuno;
p4 tornata RO, `tainted=0`, nessun `3503`, CSI failure o PM underflow osservato.
Dopo il primo ritorno R07, i 20 file dei record 5..9 avevano SHA invariati;
dopo il secondo, 14 record riletti e zero corrotti. Il backup del 4 novembre
include i 14 record: i precedenti avvisi di backup incompleto sono superati.

Le prove scroll7 VGA/foto/WAV dopo POR restano valide. Il guasto storico
SCCB `3503`/CSI e la sua causa non sono dichiarati risolti in generale:
la ripetibilita su altre varianti e il cleanup durante acquisizione realmente
pendente hanno gate distinti. Nessun retry/rebind indiscriminato introdotto.
Il 29 ottobre erano riusciti scatti e galleria, seguiti da errore post-POR;
il 3 novembre con app `62d79ae7...` era riuscito il record 4 (p4 RO, safe).

Catture: `firmware/evidence/serial/r07-browser-mmc-followup-20261103-01/`,
`r07-prototype1-live-20261029/` e [dossier candidato](application.md#correttivo-browsermmc-del-3-novembre-2026-offline).
L02 tratta la ripetibilita Linux; F03 galleria/acquisizione; oltre VGA richiede
qualifica propria. Nessuna prova sulla vecchia unita promuove quella nuova.

<a id="follow-up-live-candidato-secondo-boot-del-3-novembre-2026"></a>
<a id="live-browsermmc-del-3-novembre-2026"></a>
<a id="collaudo-del-3-novembre-e-prossimo-contratto"></a>
<a id="live-correttivo-del-30-ottobre-2026"></a>
<a id="prototype-1-r07-live-29-ottobre-2026"></a>
<a id="stato-corrente-e-lavoro-di-prodotto"></a>
## Correttivo Runtime PM offline

Il callback originale `s_stream(0)` eseguiva put anche senza stream attivo:
off ripetuto o unwind dopo start fallito sbilanciano il contatore. La patch
`tools/ram-test-6.18/camera/patch-runtime-pm.py` serializza la transizione,
usa control setup gia locked e mantiene un riferimento per stream; stop
fallito conserva ownership. Test sul callback estratto: originale FAIL,
corretto PASS host/ARM-QEMU, 100 cicli, sei fault start e stop fallito.
Due build modulo identiche, zImage invariato; nuovo initramfs necessario.
La scrittura SCCB `3503` che precede l'underflow non e spiegata da questo
test: causa BLOCCATO fino alla riproduzione target; nessun retry applicativo.
Preview/scatti/Cancel/rientro e POR con SHA/rilettura/p4 RO NON ESEGUITO sul
[bundle](application.md#bundle-correttivo-successivo-al-live-del-29-ottobre-solo-offline).

## Percorso verificato

Il blocco iniziale v15 dovuto all'UUID p4 della radio precedente e superato
sulla nuova unita dalle prove scroll7: foto `00000001`, SHA verificato e
riapertura dopo POR. Il successivo errore `Runtime PM usage count underflow`
e `pipeline start failed -6` mantiene aperto il lifecycle Camera.
[Prove scroll7 e recupero](application.md#youtube6-con-barra-laterale-scroll7-offline).
Le prove ram24/C1/C2/r12/r16 e v14/v15 sotto appartengono alle rispettive
sessioni precedenti; quote e selezioni di boot non descrivono la nuova unita.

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

La [candidata integrata v1](application.md#candidata-integrata-v1-per-la-nuova-radio)
documenta la preparazione del fix d'identita comune Camera/UI/Microfono;
non e piu il prossimo test. Il prossimo gate live, dopo il refactoring, e la
ripetibilita preview/scatto/Stop da POR, preservando foto e metadati esistenti.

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

La candidata p4 offline usa `/data/radio4g/v1/camera/`, quota 256 MiB e
massimo 128 foto, lasciando almeno 512 MiB non riservati liberi sul volume.
Il bundle v14 `p4-fd3aaafab6c748fc` e stato avviato dopo POR.
Le 26 foto/104 file sono stati
inventariati in lettura e hanno hash nel manifesto
`firmware/evidence/serial/p4-storage-inventory-live/camera-p10.sha256`.
Restano su p10 anche dopo la copia locale su p4. L'utente ha
rinunciato all'esportazione seriale delle vecchie foto; il preflight del
12 ottobre ha riconfermato 26 directory, 104 file e gli hash precedenti.
La copia p10->p4 e stata autorizzata, verificata file per file e completata;
gli originali restano su p10. La galleria p4 ha mostrato 26 miniature e una
foto vecchia si e aperta a schermo intero, anche dopo il blocco Camera.
L'anteprima live ha funzionato (sequenza 202), ma lo scatto v14 e fallito
dopo aver acquisito 10 frame UYVY/6.144.000 byte: il controllo finale
cercava `CSI_SENS_CONF:` nel log kernel, che conteneva solo
`CSI_HREF_FIXED expected=00008a02 actual=00008a02`. Cleanup confermato
sicuro, nessun secondo bind nel boot e nessuna 27a foto. La causa del log
assente e da confermare; il valore CSI finale dopo `set_dest` non e provato.
La v15 `p4-e49c0872ee18733a` e stata preparata offline e poi provata live: se l'audit CSI
e disponibile lo verifica, altrimenti registra esplicitamente l'assenza
e conserva check HREF, impostazione UYVY e controllo dei 10 frame. Corregge il testo UI
rimasto a 32 foto/32 MiB in 128 foto/256 MiB. Il risultato live e sotto;
non promuovere il fix solo dai test PC.
La quota nuova non si applica al bundle r16 gia provato. Un rollback del vecchio
bundle non legge i nuovi scatti p4: esportarli prima di commutare.

Live v15: dopo staging/attivazione autorizzati e POR, un solo bind ha
prodotto anteprima e tre nuovi record p4: 27 e 28 scena, 29 barre.
Ogni record ha RAW, primo frame, miniatura e metadati; la scansione riporta
29 validi, zero corrotti. L'utente ha visto una nuova foto in galleria.
Per il record 27 il RAW e `58961cd80d2e5ed485081707ffb86040f0e110c9bebc249263211809886ea018`
e il primo frame e `20138fb10b51f0e7510efae1a63cf25d9d5a791f6991ffda1765a65a97e6fa1e`;
entrambi coincidono con i campi del record. `CSI_HREF_FIXED` e passato;
`CSI_SENS_CONF` manca ancora, e il record annota
`csi_sens_conf_audit=unavailable; href_readback=00008a02`. Il valore CSI
dopo `set_dest` resta non attestato. Finish sicuro, nessun secondo bind.
La scansione successiva dopo POR ha trovato 29 record validi; la riapertura
visiva di una nuova foto dopo POR resta da fare. Cattura e manifesto in
`firmware/evidence/serial/2026-10-13-p4-v15-live/`.

## Bundle e prove conservate

Build: `bash app/components/camera/build-bundle.sh /percorso/output-nuovo`.
Sorgenti: `app/components/camera/` e `app/src/ui/screens/camera_view.c`.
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
di ottimizzare; prima di un nuovo scatto verificare quota e inventario reali.
Le 26 foto citate nei test r16 appartengono alla vecchia unita. Schermo intero, swipe, zoom e rotazione sono richiesti ma non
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

## Percorso di regressione

Sul boot temporaneo L01-L04 del 21 novembre 2026, l'utente ha completato
cinque cicli preview/scatto/ritorno alla Home. I nuovi record 16..20 su p4
contengono ciascuno `first.uyvy` e `raw.uyvy` da 614.400 byte e miniatura
RGB565 da 38.400 byte; dopo il quinto scatto p4/p10 RO e `tainted=0`.
La ripetizione sul secondo boot, la revisione visiva dei frame esportati e
shutdown con acquisizione pendente restano da eseguire.

Ripartire da ram24/C1/C2 per isolare sensore/CSI dalla persistenza: identita
0x5640, clock e rail documentati, HREF invertito solo al CSI, scena e barre
con lunghezza/hash e ispezione visiva. Non riprendere i raw grigi come baseline.
Per un errore p4 verificare identita e transazione separatamente dal frame.
Per Runtime PM/CSI conservare log e stato del primo errore; non tentare rebind
ripetuti, dato l'Oops storico. Il successivo gate e POR/preview/scatto/Stop
ripetibile dopo R07, non nuovi tentativi sulla radio in questa fase.

## Latenza del modulo applicativo (candidato offline)

Il produttore campiona direttamente 320x240 dalla sorgente VGA UYVY.
Produttore e client usano un intervallo minimo di 65 ms. Durante lo stream
il client trasferisce tra i propri buffer solo i pixel di anteprima e LVGL
invalida il widget immagine quando la pagina e lo stato sono stabili.
Prima del salvataggio il controllo quota conta i byte anche degli elementi
parziali; verifica gli hash preesistenti se il numero di candidati raggiunge
il limite. La scansione completa dopo il salvataggio resta attiva.

La prova discriminante e misurare sul display i frame distinti al secondo e
separare pressione, scelta del RAW nello stream, arresto preview, commit e
visualizzazione della foto, con galleria vuota e popolata. Il periodo software
non misura la cadenza effettiva del display.

La preparazione del grafo riusa la topologia letta nella stessa invocazione.
Salvataggio e verifica generano la miniatura 160x120 campionando direttamente
il raw con gli stessi pixel e coefficienti RGB565. Il caricamento della foto
converte il buffer appena verificato. I dieci frame sono una baseline di
acquisizione; i record archiviano il primo e il decimo. Per qualificare un
conteggio inferiore occorre confrontare anche i frame intermedi di una scena
fissa in condizioni di luce diverse, distinguendo una riapertura dello stream
da uno scatto durante un'anteprima gia stabile.

### Scatto scena dalla diretta

Requisito: con la sessione di anteprima attiva, Scatta usa lo stesso STREAMON
e salva un buffer VGA UYVY successivo alla richiesta. L'assestamento iniziale
conta dieci buffer validi dall'apertura, inclusi quelli gia passati prima del
tocco. Il primo frame valido resta in RAM per il record diagnostico. Il
timestamp monotono di inizio esposizione, quando disponibile, deve superare
quello della richiesta. Con timestamp EOF o ignoto viene atteso un buffer
rimesso in coda dopo la richiesta. I buffer con flag ERROR sono esclusi.
Test barre e scatto senza sessione attiva conservano il percorso dedicato.

Il worker segnala i due RAW completi prima di uscire. Il servizio attende
STREAMOFF, audit CSI e conferma di idle dal processo hardware prima di avviare
la transazione. Il log CAM_STREAM_SHOT distingue timestamp del buffer, scelta
del RAW e accettazione. CAM_CHILD identifica completamento hardware e storage.
La prova live deve includere tocco all'ingresso, anteprima a regime, scena
in movimento, annullamento, barre e riapertura di una foto preesistente.

Il candidato per il collaudo e il payload Camera (`firmware/ui-prototype/camera-stream-20261123-01/payload.tar.gz`, archivio locale)
da 37.146.909 byte, SHA-256
`764ee960636289ceac0afed6c62fb75a61d3b1c1c5bdbbc397cc5774a04cacb8`.
Slot candidato `p4-c498aa7ca5960137`, predecessore e rollback manuale
`/bundles/p4-bb4720d565220646/boot` (LTE). Il pacchetto comprende lo script
di staging per uno slot separato. Mantiene il riferimento al runtime Browser
dello slot LTE e verifica sul target app corrente, boot precedente e runtime.
Due build ARM e due archivi confrontati, simulazione dello staging con fault
e selezione dei RAW su host e ARM/QEMU.

La suite host completa del candidato ha superato 99/99 test. La UI della
build LTE di riferimento, dopo strip, coincide con l'app installata
(`bc03aba1d243b54d982ae616e1fff3350fc9bbf7cec7b565dd54b3389cd30d20`).
Il confronto degli oggetti ARM applicativi comuni mostra differenze nel
modulo Camera e nei consumatori delle strutture client e vista condivise
(capture runner, main, viste Camera e Microfono). Il delta initramfs e
limitato a UI, daemon, acquisitore, helper Camera e identificativo di boot.

### Collaudo live del 24 novembre 2026

L'utente ha accettato il modulo Camera VGA sul boot temporaneo di
`p4-c498aa7ca5960137`: anteprima fluida sul pannello e scatto abbastanza
rapido. Resta percepibile l'attesa prima di poter inquadrare di nuovo.
Trasferimento via hotspot, SHA-256 verificato sulla radio, staging concluso
con `V1_STAGED` e codice 0. Dopo POR la console ha confermato la UI dello
slot Camera. Il percorso U-Boot salvato resta quello LTE.

Quattro acquisizioni completate: tre scene dalla diretta e una con barre.
La galleria e passata da 20 a 24 record, zero corrotti. La lettura finale
mostrava anteprima attiva, p4 e p10 RO e kernel con `tainted=0`. Nel record
21 entrambi i RAW misurano 614.400 byte e la miniatura 38.400 byte.

| Misura sulla radio | Esito |
|---|---|
| Prima apertura, richiesta di anteprima al primo frame consegnato al client | 6,47 s |
| Campionamento del file di anteprima | 38 frame distinti osservati in 3,79 s, circa 10/s lato produttore. La fluidita sul pannello e confermata dall'utente. |
| Richiesta accettata dal servizio alla scelta del RAW, tre scatti scena in ordine | 158, 134 e 140 ms |
| Stessa richiesta alla conferma del salvataggio, stessi scatti | 1,949, 2,003 e 2,006 s |
| Primo scatto, richiesta accettata al primo frame della diretta successiva | 9,41 s complessivi, di cui 7,46 s dopo la conferma del salvataggio |

Il ritardo post-scatto resta il prossimo intervento: verificare se la diretta
puo continuare mentre un worker salva la copia del RAW. Per confrontare i
risultati, ripetere la misura fino al primo frame successivo con galleria
popolata. La sessione copre il boot di prova e la verifica dei record prima
di un ulteriore riavvio. Cattura COM8 (`firmware/evidence/serial/camera-stream-live-20261124-02/readable.log`, archivio locale).
