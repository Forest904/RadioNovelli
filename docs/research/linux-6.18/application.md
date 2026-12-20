# Sistema e applicazione Radio4G

## Collaudo audio di consolidation-3

Sul pannello sono stati confermati lettura e comandi del CD audio,
equalizzazione con effetto percepito come lieve e riconoscimento FM.
La ricerca YouTube ha composto «titolo artista» e riprodotto il video
atteso. DAB come sorgente di riconoscimento e DVD restano da verificare.

Per il CD la seriale ha registrato HTTP 503. Nei log del servizio
AudD ha restituito un esito senza corrispondenza e l'indice locale
era assente. La correzione risponde 204 in questa combinazione e
acquisisce il PCM CD prima dell'attenuazione e dell'EQ di uscita.
Il range EQ della candidata passa a ±8 dB, mantenendo la lettura
delle curve e dei preset esistenti. Riconoscimento CD con un brano
noto e nuovi estremi EQ restano da verificare sulla radio.


## Prima identificazione dell'unità di sviluppo del 19 dicembre 2026

Autoboot fermato via seriale. U-Boot identifica la scheda LINK con
i.MX6DL rev1.3, 2 GiB di RAM e seriale `0x090C59D4EA9AE1F4`. La eMMC
su `mmc1` è una 8GSD4 con settori da 512 byte e tabella DOS
`8318d797`. p10 parte da LBA 3272704 e misura 716800 settori,
p4 parte da LBA 3997696 e misura 10883072 settori, p6 parte da LBA
2183168 e misura 1048576 settori. U-Boot segnala CRC ambiente non valido,
usa i valori predefiniti e indica `bootcmd=boota mmc1`. Il sistema
presente su eMMC resta da identificare. Il rescue Linux 6.18 avviato da
RAM via YMODEM ha confermato CID `150100384753443452137c5b58fd3400`,
15269888 settori, p4 UUID `436b6660-170a-4ad0-b345-cf950b83b59f` e
p10 UUID `0d52e73e-cf1f-43d0-a574-ae29aab6fb90`. L'hash dei sette
settori MBR/EBR coincide con la tabella legacy usata dal pianificatore.
I volumi eMMC erano smontati, boot0/boot1 in sola lettura e `tainted=0`.
La tabella p10 da 2,5 GiB derivata dalla lettura reale coincide nei
tre settori modificati con il riferimento di dicembre e supera
`sfdisk --verify` su immagine sparsa.
Provisioning autorizzato senza backup. La sessione RAM ha applicato i
tre settori della tabella, verificato la nuova geometria e ricreato p4 e
p10 con gli UUID documentati. Installato lo slot `p4-51c560ed21a04df6`
con due ELF ARM identici `openssl-pthread-2` (SHA-256 `737279f2…`),
helper Camera abbinati e runtime Browser video. Verifiche del payload,
del gate geometria in fixture, rilettura su p10 RO e `e2fsck -f -n` su
entrambi i volumi riuscite. La suite offline R07 ha superato 107/107
test host senza fallimenti. `PROVISION_RESULT rc=0`, p4/p10 smontate.
Il primo POR ha raggiunto U-Boot e letto kernel, initramfs e DTB dallo
slot p10. Il comando manuale `bootz` ha passato a U-Boot la dimensione
decimale dell'initramfs (`30031319`), interpretata come esadecimale:
Linux ha rifiutato la regione sovrapposta e si e fermato al panic per
rootfs assente. Nessuna scrittura o `saveenv` in questo boot. Ripetere
il boot temporaneo con dimensione esadecimale `0x1ca3dd7`; il collaudo
live dell'app e il salvataggio dell'ambiente restano da eseguire. Al POR
successivo l'interruzione autoboot non era armata: il `bootcmd` originale
ha avviato Android da immagine raw e ha montato p4 come `/data` in RW.
Questa e prova che l'immagine Android originale persiste fuori da p4/p10;
richiede nuova verifica dell'integrita p4 prima di promuovere Linux.
L'interruzione del prossimo autoboot e stata armata sulla seriale.
Il terzo POR e stato fermato al prompt e il boot temporaneo con initramfs
`0x1ca3dd7` e riuscito: Linux 6.18 ha montato p10 e p4 RO e verificato
l'ELF dell'app. Il primo `radio4g-app start` ha fallito perche
`/etc/radio4g-device-identity` nell'initramfs conteneva ancora il CID
dell'unita precedente, mentre i tre ELF riportavano quello nuovo.
Corretto il file solo in RAM, `radio4g-app start` ha dato rc=0 e la Home
e stata confermata sul pannello. Il packager canonico ora sostituisce e
verifica anche questa identita; il bundle corretto offline e
`p4-c83dc08d2a0bc106`, con gate payload e geometria PASS. Questo nuovo
slot deve ancora essere trasferito, avviato e collaudato dal vivo; il
boot persistente non e stato selezionato.
Il payload corretto e stato poi trasferito in RAM via Wi-Fi con SHA-256
`35490d8e4c5f451dab5be05ae809e5ff45c7fb0643b9b587fdf755130f3945f3`,
estratto e verificato per file. Il nuovo slot e stato scritto su p10,
con runtime video condiviso via hard link, riletto integralmente con
`STAGE_FIXED_PASS` e p10 tornata RO. `radio4g-app shutdown` ha dato rc=0,
liberato Browser/Camera/Bluetooth e smontato p4 e p10. Il precedente boot
Android aveva popolato p4 con directory `/data` Android: prima della
promozione occorre ricreare p4 in rescue RAM e ripetere il boot del bundle
corretto. Non e stato eseguito `saveenv`.
Il rescue RAM e stato ricaricato via YMODEM (11.616.088 byte, CRC32
`67e2a647` come manifesto), usando kernel e DTB del nuovo slot verificati
con CRC in U-Boot. Il preflight ha confermato CID, geometria, tabella,
boot0/boot1 RO, `tainted=0` e p10 integro. p4 e stata ricreata con il suo
UUID e le sole directory RadioNovelli Camera/Microfono; `e2fsck -f -n`
su p4 e p10 e passato. Completato `app/current` dello slot corretto e
verificati i file su p10 RO. `RESCUE_FINISH_PASS`, volumi smontati.
Serve ancora il boot temporaneo di questo slot, poi la selezione
persistente se il collaudo live riesce.
Al POR seguente U-Boot ha caricato lo slot `p4-c83dc08d2a0bc106`:
kernel 5.245.792 byte, initramfs 30.031.306 byte e DTB 40.185 byte.
`bootz` con dimensione esadecimale `0x1ca3dca` ha raggiunto Linux 6.18;
p10 e p4 sono RO, verifica ELF `radio4g-ui: OK`, runtime Browser
`confirmed=1`, servizio Camera inizializzato senza errore di identita.
Wi-Fi si e associato e p10 e tornata RO dopo la scrittura preferenze.
Utente conferma Home, anteprima e Wi-Fi connesso sul pannello. Scatto,
registrazione e altre funzioni non sono qualificati da questa prova.
Selezione U-Boot persistente ancora aperta.
«Arresta» sul bundle corretto ha confermato cleanup audio, Bluetooth e
controlli, GPIO sicuri, `tainted=0`, sync e smontaggio di p4/p10. Linux ha
riportato `Power off not available: System halted instead`, quindi il
distacco elettrico resta non qualificato. Il prossimo POR serve a salvare
e poi verificare la selezione U-Boot di Linux.
Un successivo ciclo di alimentazione riferito dall'utente non ha prodotto
un nuovo banner seriale: la cattura e rimasta a `System halted`. In
quell'istante non e stato eseguito `saveenv`.
Un secondo distacco con attesa ha prodotto `Reset cause: POR` e il prompt
U-Boot. Ambiente precedente registrato: CRC non valido, valore predefinito
`bootcmd=boota mmc1`, `bootdelay=3`, nessuna variabile RadioNovelli.
Impostati `radio4g_path=/bundles/p4-c83dc08d2a0bc106/boot`, i tre load
e il `bootcmd=run bootcmd_radio4g`, con controllo `filesize=1ca3dca`
prima di `bootz`; il fallback stampa `RADIO4G_BOOT_FAIL` e lascia il
prompt, senza avviare Android. I load e il controllo della dimensione
sono riusciti al prompt. Un solo `saveenv`: `Writing to MMC(1)... done`.
Il comando U-Boot `reset` ha prodotto `Reset cause: WDOG`: senza
intervento seriale, l'ambiente e stato letto senza errore CRC, ha caricato
i tre file del nuovo slot e avviato Linux. p4/p10 RO, hash ELF OK,
runtime Browser `confirmed=1`, servizio Camera inizializzato. Manca
ancora il riscontro visivo sul pannello di questo reset automatico.
Nel checkout i builder ora accettano entrambi i CID di sviluppo con il
profilo da 2,5 GiB; il packager genera e controlla l'identita del
file initramfs e gli helper della stessa build. Per ricostruire per
questa unita passare `-DRADIO_STORAGE_LAYOUT=proposed-2p5gib`,
`-DRADIO_DEVICE_CID=150100384753443452137c5b58fd3400` e
`-DRADIO_MEDIA_UUID=436b6660-170a-4ad0-b345-cf950b83b59f` al
builder ARM canonico; usare `RADIO_R07_CID` con lo stesso CID per R07.
Build e verifica offline del packager sono passate per entrambi i CID.
L'output di verifica del checkout aggiornato non e lo slot installato.

Cattura `serial-new-radio-UoDKuEYG/readable.log` nella build root locale.


## Offerta OTA pilota consolidation-2 del 19 dicembre 2026

Il commit applicativo `02dba7b` contiene i sorgenti della candidata R07.
La release app-only `consolidation-2` è pubblicata su
`radio.radionovelli.app` per `openssl-pthread-2` e la sola coorte 91
(filtro server `22aa813`). L'ELF di 9.226.520 byte coincide con quello
del gate. La firma Ed25519 è verificata con la chiave pubblica ufficiale;
il manifesto e il bundle riletti via HTTPS coincidono con gli originali.
Un primo trasferimento HTTP/2 si è interrotto lato server; riletture
complete in HTTP/1.1 e HTTP/2 hanno poi restituito gli stessi byte.
Il test host del nuovo client con il servizio Camera precedente è passato.
L'OTA aggiorna l'ELF UI e usa gli helper già presenti nel sistema.

Via seriale, l'unità CID `150100384753443452137c5b58fd3400` aveva
`openssl-pthread-2` (`737279f2…`), p10 da 2,5 GiB, p4/p10 RO e
`tainted=0`. La riconnessione Wi-Fi ha ripristinato la route.
L'utente ha scaricato e installato dal pannello via Wi-Fi. Il file
scaricato aveva lo SHA-256 previsto. Dopo il ritorno alla Home, la
seriale ha confermato `UI_READY`, il processo attivo dalla release
`a2e19442…`, `previous=737279f2…`, Wi-Fi connesso, p4/p10 RO e
`tainted=0`. L'utente conferma audio FM e visualizzazione del nome
quando trasmesso. La seriale conferma 98,7 MHz e sei campioni RDS validi
con PI `5241` e nome `VIRGIN`. Un ciclo precedente riporta
`PLAYER_RELEASE`; la cattura RDS è avvenuta durante un nuovo ascolto.
L'utente conferma Stop FM e riproduzione e Stop Web. Dopo le prove
la seriale registra `PLAYER_RELEASE`, `WEB_CLEANUP safe=1 failed=0
cancelled=1`, mute attivo, amplificatore e alimentazione DAB spenti,
fault alto, p4/p10 RO e `tainted=0`. Dopo arresto da pannello con
`U24_STORAGE_UNMOUNTED` e `System halted`, il distacco e ripristino
dell'alimentazione ha prodotto `Reset cause: POR`. Il boot automatico
ha caricato Linux 6.18 e verificato l'ELF. La seriale conferma
`UI_READY`, SHA-256 `a2e19442…` del processo, p4/p10 RO,
`tainted=0` e riconnessione Wi-Fi con route attiva. Un secondo ciclo di alimentazione riferito dall'utente ha confermato
la stessa release, p4/p10 RO e `tainted=0`. L'RTC inizialmente
segnalava perdita di alimentazione e l'ora era al 1970. Dopo
l'associazione Wi-Fi, il recupero automatico NTP è riuscito con
`rtc_os_match=1 https_trusted=1`. Questo esito conferma il ripristino
della fiducia HTTPS dopo il boot; la tenuta dell'RTC a radio spenta
resta da qualificare. La prova rollback è rinviata.
Evidenze in `RADIONOVELLI_BUILD_ROOT/consolidation-2-20261219/ota-consolidation-2/`.

## Secondo consolidamento architetturale offline del 19 dicembre 2026

La candidata `consolidation-2` estende `consolidation-1` sul checkout
`c40a48c`, con profilo `proposed-2p5gib` e CID
`150100384753443452137c5b58fd3400`. Gate R07 PASS sui sorgenti congelati;
108/108 test host, 61/61 verifiche R06, ASan/UBSan, QEMU, due build ARM
e due payload identici, controllo dei lock pthread OpenSSL e transazioni
del gestore release.

- ELF UI `a2e19442a06ef0ca25f0e97a4295f607379489bedbf14a83ebc9ab1aecf0dca5`
- Payload `15bdee0c05e3b26f182fec80e5ffa901e9455fcde368e9da62f37d0071515fd9`,
  slot `p4-0054570c905fe50a`

Il coordinatore registra ID, generazione e profondità delle code possedute
dai runner. Stop è prioritario; gli annullamenti locali hanno slot
indipendenti e conservano le richieste degli altri servizi. L'accettazione
del dispatch, il completamento osservato e il rilascio sono distinti.
Il runtime espone snapshot e intenzioni per player, CD, SD, impostazioni,
preferiti, cattura e ciclo Browser/YouTube. La vista conserva navigazione
e dati di presentazione; il runner di cattura non dipende più dalla UI.
La composizione Linux e simulatore mantiene le porte verso i servizi.
Il controllo R01 rileva anche accessi diretti della vista ai campi del
runtime. Rimangono osservazioni e collegamenti espliciti nel composition
root, da mantenere coerenti quando si aggiungono funzionalità.

Il runner connesso ha worker distinti per scoperta, cataloghi, directory,
riconoscimento musicale, aggiornamento, supporto e YouTube. Gli errori e
i ritardi del catalogo sono separati dalla disponibilità delle release.
Il retry del catalogo usa attesa crescente per errori di rete o contesa
prima della transazione; l'esito di commit resta vincolato al contratto
di persistenza. Un fixture tiene bloccati catalogo e directory mentre
partono download OTA e riconoscimento; verifica inoltre la generazione
del risultato directory e il mantenimento dell'offerta aggiornamento.
Il test aggiuntivo YouTube con Chromium ha superato ricerca, riproduzione,
ritorno, inattività, crash simulato e Stop.

Le evidenze sono archiviate in
`RADIONOVELLI_BUILD_ROOT/consolidation-2-20261219/consolidation-2-qualified/`,
con report R07/R06, hash dei sorgenti e artefatti, log, ELF e payload
riletti e verificati dopo la copia. I budget R06 host/app e gli audit
scritture risultano PASS; i byte dei fixture Camera, Microfono e Web
sono rispettivamente 3.814.776, 11.523.186 e 2.266.800.
Queste misure sono offline. Nessuna connessione alla radio o scrittura
eMMC durante il consolidamento; la release installata resta da identificare
sull'unità prima di ogni prova autorizzata. Il successivo test
discriminante è un ciclo RAM con FM/Stop, alternanza delle sorgenti,
annullamenti concorrenti, rete e cattura, seguito dalle prove di
persistenza autorizzate con osservazione di lock, RO e cleanup.

## Consolidamento offline del 19 dicembre 2026

Riferimento storico: `openssl-pthread-2` del 6 dicembre, ELF
`09ba3349a021fd004dbbd5bb720f1ce7c18549684114adf456bfdbe424320154`.
Le 535 impronte dei sorgenti e strumenti applicativi del gate archiviato
corrispondono a `8ff38ba`; sette test host già compilati sono stati
rieseguiti con esito positivo. La nuova unità ha un ELF specifico per il
proprio CID (`737279f2…`, stesso nome di release). Vedere le rispettive
prove live; il nome di release da solo è insufficiente per identificare
l'artefatto.

La baseline del checkout `c40a48c` e la candidata offline
`consolidation-1` (snapshot sorgenti delle modifiche locali sullo stesso
commit) hanno entrambe R07 PASS, 107/107 host, due build ARM concordi,
R06 61/61, ASan/UBSan, QEMU, verifiche e fault dei payload e del gestore
release. Gate baseline con profilo standard da 2 GiB; candidata con
`proposed-2p5gib`, CID `150100384753443452137c5b58fd3400`, runtime video.
Hash candidata:

- ELF UI `60845a21aea62e621241fb2071c6ad47d7c1b18035d7ddeda4b50ca7fb52fe6d`
- Payload `463c1a9db47cd763cfc5cb5bd23ccfdc9cfe66b35bd6162e84ec016a0766c2e6`, slot `p4-a2e453c7b7dcfeb2`

Le prove salvate in `RADIONOVELLI_BUILD_ROOT/consolidation-20261219/`
includono i report `baseline-isolated-final/report.json` e
`candidate-isolated-final/report.json`, snapshot sorgenti e hash, log
R06, componenti ARM e payload verificati. Gli output dei gate erano su
tmpfs e sono stati riletti dopo la copia su disco. Gli avvii di gate
precedenti erano OPEN per spazio host esaurito, percorsi temporanei fuori
dal perimetro di audit R06 e concorrenza sul lock Microfono dei fixture.
Le riesecuzioni complete hanno usato `/tmp` privati, mantenendo UID host
e percorsi attesi dagli audit.

Interventi: [transazioni p4/p10](emmc.md#consolidamento-transazioni-offline-del-19-dicembre),
[indice e miniature Camera](camera.md#consolidamento-archivio-offline-del-19-dicembre)
e stato delle richieste di cattura nel runtime. Camera e Microfono
condividono le transizioni con generazione, parametri immutabili,
annullamento delle intenzioni pendenti e attesa del rilascio; le viste
leggono lo stato e i runner adattano i comandi al servizio. Il worker
preferenze conserva esiti distinti dei record preferenze ed EQ e il
debounce di due secondi. Rimossa l'API orfana
`radio_wifi_secret_forget`; il formato Wi-Fi v1 resta leggibile.

R06 misura nei fixture gli stessi byte di scrittura della baseline:
Camera 3814776, Microfono 11523186. Le prove incrociate nuovo client
Camera/helper precedente e viceversa sono passate. Per il percorso
accelerato delle miniature e la nuova chiusura p4 occorrono gli helper
Camera abbinati; il nuovo client conserva il percorso compatibile con
la release precedente. Un aggiornamento della sola UI non sostituisce
il daemon Camera installato.

Prossimo test live, previa autorizzazione, sulla stessa unità e con
identità verificata: confrontare baseline/candidata misurando apertura
Galleria, risposta a Stop e finestra RW→RO di p4 con archivio vuoto e
quasi pieno, durante salvataggio preferenze p10. Provare Camera, Microfono,
FM e standby/wake con Home silenziosa e confermare la rilettura dei
record dopo POR. Durabilità e prestazioni della eMMC restano aperte.
Nessuna connessione alla radio, installazione, POR o scrittura eMMC è
stata effettuata durante il consolidamento offline.

## Stato corrente della radio di sviluppo, 6 dicembre 2026

Unica unità di sviluppo: CID `150100384753443452137d1358903400`,
slot di boot salvato `p4-aa3e6c84d2ac3793`, p10 da 5242880 settori.
App installata via OTA `openssl-pthread-2`, SHA-256
`09ba3349a021fd004dbbd5bb720f1ce7c18549684114adf456bfdbe424320154`;
`previous` conserva `openssl-pthread-1` (`53446e7c…`) per rollback manuale.
Il boot dopo POR ha raggiunto `UI_READY`, Wi-Fi/NTP/HTTPS riusciti, p4/p10
in sola lettura e `tainted=0`. FM udibile e Stop confermati dall'utente.
L'offerta OTA resta pilota al 1% per coorte 0 e richiede come sorgente
`openssl-pthread-1`. Il rollback dell'intero sistema è distinto da quello
della sola app. [Prove, artefatti e arresto](#ota-app-only-openssl-pthread-2-installazione-e-por).

## Aggiornamento firmato dal pannello del 2 dicembre 2026

Avvio normale sullo slot LTE `p4-bb4720d565220646`. L'app installata
`8cbedb59…` dichiarava `connected-4`. Dopo l'associazione all'hotspot,
NTP ha recuperato l'ora e la radio ha raggiunto lo staging PostgreSQL
isolato sul PC Ubuntu. L'endpoint HTTPS, la CA e la chiave pubblica di
staging sono stati configurati in RAM per questa sessione.

Lo staging ha offerto `connected-8` alla radio di prova. Da Diagnostica
l'utente ha scaricato e installato via Wi-Fi l'ELF ARM con manifesto
Ed25519 e SHA-256
`f0c519c4b8f53da913e280f872e56fb09769716cce177c53cce97f6955acf879`.
Il server ha registrato il download e il sync HTTPS della nuova versione.
ELF attivo e `current` concordi, `previous=8cbedb59…`, `UI_READY`, p4/p10
RO e `tainted=0`. La copia locale del catalogo contiene Radio Easy
Network. Web Radio udibile e Stop con cleanup sicuro. FM sintonizzata a
98,7 MHz, ascolto non conclusivo in ambiente interno. L'utente ha
confermato anteprima dopo lo scatto, apertura ed eliminazione della foto
25. Il primo riavvio ha segnalato un reconnect Bluetooth ancora attivo,
poi rilasciato. L'ascolto Bluetooth non è stato provato.

Il rollback manuale via console ha riavviato `connected-4` con `UI_READY`,
catalogo locale leggibile, 24 foto e hash invariato sullo scatto di
controllo. La foto 25 è rimasta eliminata. p4 e p10 RO, `tainted=0`.

Seconda installazione dallo stesso staging e sullo stesso hotspot,
con solo Wi-Fi e seriale fisicamente scollegata secondo l'utente.
Lo staging ha registrato un nuovo download del medesimo ELF (HTTP 200,
9.118.880 byte) e il successivo sync HTTP 200 da `connected-8`.
L'utente ha confermato il ritorno alla Home. Ultima app osservata dal
server `connected-8` in questa fase. La prova da reti separate è
riportata di seguito.

Il gate offline ha passato 101/101 test host, riproducibilità ELF ARM,
QEMU e transazioni del gestore. R07 nel complesso resta OPEN perché
manca la baseline storica necessaria al packaging integrato sul PC
Ubuntu. Evidenza live in `serial-remote-update-ZRP5udRJ/readable.log` e
gate in `firmware/ui-prototype/r07-remote-update-20261202/report.json`,
entrambi sotto `RADIONOVELLI_BUILD_ROOT`.

### Avvio a freddo e aggiornamento da reti separate

Seconda fase nella stessa giornata. PC su Roma 3, radio sull'hotspot
mobile. Staging PostgreSQL isolato esposto via HTTPS con un tunnel
temporaneo, con offerta `connected-9` per `connected-8`. Due build ARM
identiche, identità e API Camera/Browser verificate in QEMU, manifesto
Ed25519 e download HTTPS verificati. SHA-256 ELF
`56c716e2f80e53bb855c1c6fee62a1867e395916d0467c956196230fcc22ea91`.

Sync riuscito con profilo di prova in RAM, poi profilo salvato su p10
con copia del precedente e ritorno RO. Arresto dal pannello con p4/p10
smontate e `System halted` osservato. L'utente ha staccato la seriale,
riacceso la radio e confermato Home e hotspot associato. Lo staging ha
registrato sync `connected-8` alle 14:46, richiesta dell'ELF alle 14:48
e sync `connected-9` alle 14:48:56, tutti HTTP 200 (ora italiana).
L'utente ha confermato l'installazione da Diagnostica, il ritorno alla
Home, l'ascolto Web e lo Stop. Il tunnel resta un endpoint di collaudo temporaneo.
Retention RTC e recupero da interruzioni durante la transazione restano
da qualificare.

### Aggiornamento OTA dal dominio definitivo

Sul medesimo target, la sessione `serial-production-Yn5cEo` ha
verificato CID, UUID, ELF `connected-9` e spazio prima del provisioning
del dominio `https://radio.radionovelli.app`. Profilo di produzione su p10
con token dedicato, chiave pubblica Ed25519 della VPS, coorte 0 e
diagnostica disattivata. Il profilo precedente è in
`connected.pre-production.json`. Dopo il primo sync HTTPS, la radio
ha salvato `catalog-production.v1` (105.484 byte) con l'hash della
pubblicazione Web 2 e gli snapshot Web e FM. Per il contratto di
`connected-9` è servito uno snapshot FM vuoto, senza dati editoriali.
p4 e p10 RO, `tainted=0`. L’arresto da pannello ha prodotto
`U24_STORAGE_UNMOUNTED` e `System halted`. Al riavvio a freddo con
seriale scollegata, la VPS ha registrato il sync HTTP 200 alle 17:16
(ora italiana), seguito da dieci download HTTP 200 per due snapshot
e otto loghi. L’utente ha confermato l’ascolto Web, la visualizzazione
dei loghi e lo Stop su `connected-9`.

L’aggiornamento dalla VPS ha usato il candidato app-only
`connected-10` da `connected-9`, con due build ARM identiche e controllo
QEMU di versione, identità, Camera e Browser. Firma Ed25519 verificata
con la chiave definitiva. Manifesto e bundle riletti via HTTPS.
SHA-256 ELF `8d918fa2a6305210386b18685c0f1e07b766651c01399281d6a55fcbe6f4894c`.
Rollout 1% con offerta verificata alla coorte 0. L’utente ha confermato
download e installazione da Diagnostica con radio su hotspot e seriale
scollegata. Nei log VPS (ora italiana) download HTTP 200 alle 17:21:18
e nuovo sync HTTP 200 alle 17:21:54, seguito dai dieci download degli
snapshot e dei loghi. I log aggregati per endpoint non includono il
parametro della versione o l'hash richiesto. La versione installata
risulta dalla conferma sul target. Il percorso ordinario app-only
sul dominio definitivo è verificato su questa unità.
Dalla stessa VPS è in offerta pilota `connected-11` per
`connected-10`. Aggiunge Impostazioni → Aggiornamenti con versione attuale,
versione precedente letta dallo slot del gestore, offerta firmata,
verifica manuale, download e installazione. Due build ARM identiche,
identità e API Camera e Browser verificate in QEMU. Firma e artefatti
riletti dal dominio HTTPS prima di attivare il rollout 1% (coorte 0).
SHA-256 ELF `69b52e697542e84ea6f7165893e4fd455b2a21a4b9855ea79da41d3ecc08cd48`.
L’utente ha installato `connected-11` via hotspot con seriale
scollegata, partendo da Diagnostica su `connected-10`. Il primo tentativo
di download ha mostrato «Aggiornamento non riuscito». La VPS ha
registrato HTTP 200 e il file riletto da PC aveva lo SHA-256 atteso.
Al secondo tentativo la radio ha verificato il download e completato
l’installazione. La causa del primo errore resta indeterminata.
Sul pannello, Impostazioni → Aggiornamenti mostra `connected-11`
come attuale e `connected-10` come precedente. Il controllo manuale
ha mostrato «Nessun aggiornamento disponibile».

Il 3 dicembre 2026 la VPS ha pubblicato `connected-12` dal commit
`1fa87ce`, come aggiornamento app-only da `connected-11`, rollout 1%
per la coorte 0. La pagina HTTPS del player YouTube è stata verificata
prima dell'offerta. Riletti via HTTPS il manifesto Ed25519 e tutti i
9.338.520 byte dell'ELF, SHA-256
`f4262c4186a08187a759543869177b630412e79ad643219a66a57b4610dac754`.
Verificati offerta dalla versione compatibile, esclusione della coorte 1
e assenza di una nuova offerta per `connected-12`.

Evidenze offline in `r07-connected-12` e `r06-connected-12` sotto la
build root. Superati 103 test host, due build ARM concordi, QEMU,
sanitizer e 60 controlli R06. La parte di R07 dedicata al payload
integrato resta aperta per il manifesto storico mancante. L'OTA
distribuisce il solo ELF della UI. Il test sul pannello deve ancora
confermare installazione, fluidità YouTube e ritorno all'ascolto radio.

Nel primo riscontro utente, dopo l'installazione di `connected-12` l'UI
era inizialmente poco responsiva. Dopo spegnimento e riaccensione
l'utente conferma versione, touch e ascolto FM. La ricerca YouTube si
apre subito e FM si ferma all'invio, seguito da «Player non disponibile.
Riprova». Nella finestra dei due POST di ricerca risulta HTTP 200
(327–364 ms), senza richieste a `/youtube/player/` registrate nello
stesso intervallo. Il prossimo discriminante è la traccia locale del
Browser e il montaggio effettivo del runtime, prima di riprovare il video.

[Cataloghi della VPS](../../../server/README.md#cataloghi-sync-e-release)

Arresto e provisioning in `serial-internet-update-eUPszqQe/readable.log`
sotto il build root. Richieste HTTP in
`~/radio4g-server-build/internet-update-vnpsVCJc/http.log` sul PC.

## Aggiornamento app-only del 1 dicembre 2026

Sulla stessa unita il gate
`firmware/ui-prototype/r07-media-audio-underrun-20261201/report.json` e
`PASS` senza failure: 101/101 test host, due build ARM concordi, QEMU e R06.
Pacchetto app SHA-256 `796443974e284be54908fc56f50f30e41f8141c80f4d899e64ad0cb6ed9e5f4a`.
Preflight live: CID `150100384753443452137d1358903400`, boot
`p4-bb4720d565220646`, UUID p4 `436b6660-170a-4ad0-b345-cf950b83b59f`,
ELF precedente `8a2e84b7...`, p10 con 232339 KiB liberi, p4/p10 RO e
`tainted=0`. Trasferimento LAN e hash verificati. Il manager RAM ha installato
ELF `8cbedb59492d0f4ee39e68ad2d7a3b953bc3b4c2d61b2bd3143b706c470aed5b`:
`current` e questo ELF, `previous` e `8a2e84b7...`; dopo la transazione
p4/p10 sono RO, `tainted=0` e l'app e stata avviata. Ricollaudo live:
CBR 44,1 kHz arriva alla fine ma con pause udibili e molti
`WEB_PCM_UNDERRUN_RECOVER`; VBR 48 kHz e Stop riusciti. La correzione e
parziale e il difetto resta aperto. Runtime e boot non modificati. Evidenza COM8:
`firmware/evidence/serial/media-audio-20261130-raw.log`.

## Baseline media/audio live del 30 novembre 2026

Aggiornamento app-only sulla stessa unità: gate R07 finale `PASS`, 101/101
host, due ELF ARM identici, QEMU e R06; archivio SHA-256
`35b7e2588b858cb41b7e3a1fc5c499b80b72b941301d876034b06daec031caec`.
ELF SHA-256 `8a2e84b788da5b1ec8a12cced5cea299b9ab9733b58e978442e06ab77a8bae8c`
e gestore RAM `c91536185f4b1fb2ce28cabf5254a511a8dd6a8df5783cc8ab5f54775cf18af3`
trasferiti via LAN e verificati sulla radio. Identità e API Browser/Camera
concordi prima dell'update. Il gestore RAM ha concluso con codice 0:
`current` seleziona `8a2e84b7...`, `previous` conserva `99d082e8...`
(`connected-7`); hash installato corretto, p4/p10 RO e `tainted=0`.
Riavvio della sola app riuscito con `UI_READY`. Ricollaudi MP3 44,1 kHz e
FM→Bluetooth ancora aperti. Il runtime CSS e lo slot di sistema non sono
stati modificati. Cattura COM8:
`firmware/evidence/serial/media-audio-20261130-raw.log`.

Il pacchetto di sistema CSS documentato contiene ELF `7ff07d...`, diverso
dal nuovo current `8a2e84...`: prima di proporre il boot del candidato serve
ribasare app, manifesto e initramfs e ripetere i controlli offline. p10
disponeva di 235,6 MiB, meno del solo runtime CSS da 278,9 MB; nessuna
pulizia di release o staging e stata eseguita.

Su COM8, POR della nuova radio con CID eMMC
`150100384753443452137d1358903400`. `/run/radio4g-app-root` punta a
`/persist/bundles/p4-bb4720d565220646/app`; `current` e
`99d082e8712142f16364a004575d58e654a7b1ec7c29d940c7643ce00a61a3f8`
(`connected-7`), `previous` e `544709bd...` (`connected-6`). p4/p10 e
runtime squashfs sono RO, `tainted=0`. Il runtime montato e
`7687a1f2906e2cd5d638703323d70b24db733d302b8ebb6a5a511d5bbf5d9f56`,
diverso dal CSS del candidato `p4-40dc53dec70b3bd2`
(`dfa64c76c92e55cbf0aee1927eec7234d9740578ec307bea73da9b9f0b3129a0`).
Kernel e DTB del predecessore coincidono con il manifesto candidato, mentre
initramfs differisce. p10 aveva 235,6 MiB liberi, meno dei 278,9 MB del
solo nuovo runtime: staging di sistema e recupero richiedono un piano
esplicito prima di un cambio slot. Nessun aggiornamento o cambio boot in
questa sessione. Cattura `firmware/evidence/serial/media-audio-20261130-raw.log`.

La selezione U-Boot corrente della radio punta allo slot LTE persistente
`p4-bb4720d565220646`. Avvio automatico e checksum verificati dopo reset.
[Installazione e percorso di rollback](cellular.md#installazione-persistente-sulla-radio).

### Player locale microSD e DVD-Video

Il candidato usa lo stesso profilo DRM/YUYV e ALSA del player Browser. La
riproduzione locale apre il descrittore microSD o il titolo DVD nel runtime
ARM isolato. Il demuxer FFmpeg dvdvideo riceve il numero fisico del titolo
scelto con libdvdnav. Con un DVD sintetico a due titoli, mpv in QEMU ha
decodificato il secondo film MPEG-2/AC3 e la durata PCM attesa. Il percorso
generico dvd:// del runtime aveva incluso anche il titolo breve.

Il runtime richiesto ha SHA-256
`fdfc5576e3907255afba5b527909f56af0a7e49aae1445cea001f24849ea92fa`.
Il nome dello slot LTE e la precedente prova del player online non confermano
la presenza di questo componente sul sistema attivo. Prima del collaudo
confrontare il runtime montato con quello del candidato.
[MicroSD](microsd.md) e [lettore ottico](optical.md).

### Correttivo video locale del 3 dicembre 2026

Il candidato di sviluppo `local-video-1` ha slot `p4-bcb3580829ac8f35`
e predecessore LTE `p4-bb4720d565220646`. Il pacchetto sotto
`RADIONOVELLI_BUILD_ROOT/firmware/ui-prototype/radio4g-local-video-1.zip`
pesa 328.905.540 byte e ha SHA-256
`f0caa5958131a90d639b48ec69d577d10c397e38ab6c85999e9143a2336b77c5`.
Il manifesto abbina app, boot e runtime in sola lettura
`dfa64c76c92e55cbf0aee1927eec7234d9740578ec307bea73da9b9f0b3129a0`.

Gate R06/R07 PASS, 106 test host e due ELF ARM identici. Verificati
hash dell'archivio, compatibilità del predecessore e riferimenti
dell'initramfs. L'app ARM ha segnalato il runtime assente in QEMU.
Il Chromium ARM del runtime candidato ha aperto una pagina locale in
QEMU headless, in un namespace senza accesso alla rete. Restano aperti
KMS e riproduzione sul pannello.

Il runtime pesa 278.904.832 byte (266 MiB). La misura di p10 del
30 novembre aveva rilevato 235,6 MiB liberi. Il successivo
[audit al banco](#audit-p10-e-p4-del-4-dicembre-2026) ha misurato
147,5 MiB liberi. La [pulizia](#pulizia-p10-del-4-dicembre-2026) ha
portato lo spazio disponibile a 331,4 MiB.
Il collaudo del 3 dicembre è offline.
[MicroSD](microsd.md#correttivo-video-offline-del-3-dicembre-2026) e
[lettore ottico](optical.md#correttivo-dvd-offline-del-3-dicembre-2026).

### Spazio p10, verifica al banco

Riprendere con la seriale collegata e la cattura attiva. Iniziare con
l'[audit in sola lettura](../../../tools/prototype-ui/persistent/releases/audit-disk.sh)
e verificare CID, geometria e UUID di p4 e p10, mount, boot salvato in
U-Boot e rescue RAM indipendente da p10. Rilevare lo spazio utilizzabile
sulle due partizioni. Per il video calcolare l'ingombro dei componenti
da aggiungere dal manifesto, dei temporanei e della riserva di
transazione, considerando i componenti condivisi per hash.

1. **Pulizia delle vecchie app.** Inventariare `app/releases/<sha256>`
   nel percorso indicato da `/run/radio4g-app-root`. Risolvere `current`
   e `previous`, verificare l'ELF in esecuzione e i riferimenti dei
   bundle di boot e recupero. Preparare un elenco esplicito delle sole
   release obsolete senza riferimenti, con dimensioni e spazio
   recuperabile, tenendo conto dei file condivisi. Con approvazione
   eseguire la pulizia sotto lock, verificare gli hash dei riferimenti
   conservati, sincronizzare, riportare p10 in RO e misurare di nuovo.
   Il gestore release host riguarda il proprio store. Per le directory
   app installate fa fede l'inventario sul target.
2. **Espansione di p10 a carico di p4.** Valutarla se dopo la pulizia
   manca spazio per lo staging o per il margine di aggiornamento.
   Dimensionare p4 in base a dati presenti, metadati ext4 e spazio
   futuro per foto e WAV. Acquisire backup esterni verificati della
   tabella MBR/EBR, delle aree di avvio, dei dati di p4 e di p10.
   Provare il ripristino su immagine e il rescue RAM prima di approvare
   una geometria. Il [resize storico a 2 GiB](#spazio-p10-e-gestore-delle-release-preparazione-offline)
   ha spostato l'inizio di p4 e l'ha ricreata. Valutare sulla geometria
   rilevata se occorra ripetere lo spostamento e la ricreazione con
   ripristino dei dati. La migrazione richiede una procedura verificata,
   bundle e rollback compatibili con la nuova geometria, approvazione
   esplicita e rescue RAM con p4/p10 smontate. Preservare bootloader e p6,
   poi verificare tabella, UUID, hash dei dati ripristinati e boot/rollback.

### Audit p10 e p4 del 4 dicembre 2026

Seriale J62 a 115200 8N1 aperta prima dell'accensione. Autoboot
interrotto. U-Boot indicava ancora `/bundles/p4-bb4720d565220646/boot`
e nessun `bootcmd_rescue`. Il percorso di rollback documentato
`p4-e49c0872ee18733a` era presente e ne sono stati calcolati gli hash.
Kernel, initramfs e DTB del rescue nativo sono entrati via YMODEM in RAM,
con CRC `b1bc4719`, `dbba2ee6`, `c310b81b`. Il rescue è partito
con i soli bootargs temporanei della console e con l'eMMC smontata.

CID e UUID concordano con il target. I sette settori MBR/EBR letti
corrispondono a `fdisk -l` e alle partizioni dati in sysfs. `p10`
parte da LBA 3272704 e misura 4194304 settori. `p4` parte da LBA
7475200 e misura 7405568 settori. Il settore logico è 512 byte.
Il kernel ha confermato entrambi i mount `ro,norecovery`, poi
`session_write_kbytes=0` su p4 e p10, boot0/boot1 in `force_ro=1`,
smontaggio completo, `tainted=0` e `System halted`.

| Volume | Dimensione partizione | Spazio usato da ext4 | Spazio disponibile da `df -k` |
| --- | ---: | ---: | ---: |
| p10 | 2048 MiB | 1760114 KiB | 150992 KiB (147,5 MiB) |
| p4 | 3616 MiB | 42300 KiB | 3328048 KiB (3250,0 MiB) |

Su p4 Camera occupa 30052 KiB e Microfono 11308 KiB. Sullo slot
salvato `current` è `favorites-eq-1` (`4309d39b…`) e `previous`
è `connected-14` (`9dd2831c…`), con hash verificati. L'inventario
ha confrontato i 28 link `current` e `previous` dei 14 bundle, gli
inode e i link dei file. Le 28 directory app da esaminare per la pulizia
occupano 188335 KiB (183,9 MiB), di cui 146022 KiB nello slot salvato.
Il totale teorico dopo pulizia è 339327 KiB (331,4 MiB). L'elenco
contiene percorsi e hash completi e va ricontrollato prima di ogni
rimozione. I tre runtime Browser più grandi hanno dimensione
identica e SHA-256 diversi. Il runtime dello slot salvato ha nove
hard link. Questi file restano fuori dalla stima di pulizia app.

Per `local-video-1` kernel e DTB coincidono con lo slot salvato.
Il fabbisogno per lo staging è stimato in 432,6–437,7 MiB, a seconda
del riuso effettivo, con 128 MiB di riserva e 1 MiB di margine
transazionale. L'archivio di ingresso resterebbe fuori da p10.
I 331,4 MiB stimati dopo la pulizia lasciano un deficit di 101,2–106,3 MiB.
Con un ulteriore bundle di sistema di dimensione comparabile, l'obiettivo
sale a 741,3–746,3 MiB utilizzabili prima dello staging.

Prima ipotesi da simulare dopo la pulizia, **p10 a 2,5 GiB e p4 a
3104 MiB grezzi**. Su un'immagine verificare almeno 746,3 MiB utilizzabili
su p10 e lo spazio residuo su p4 dopo il ripristino dei dati, con la
riserva effettiva di ext4. Confrontare con 3 GiB per p10 e 2592 MiB
grezzi per p4 se serve più margine. Entrambe le ipotesi richiedono
lo spostamento dell'inizio di p4 e l'adeguamento del contenitore p3.
Backup completi, prova di ripristino e verifica dei bundle compatibili
con la nuova geometria restano da eseguire.

Cattura, settori e lista `old-app-review.tsv` sotto
`RADIONOVELLI_BUILD_ROOT/serial-p10-audit-20261204.ucQ1Vc/`.
SHA-256 del manifesto `SHA256SUMS`
`3f399743bfb80299bcc889b7eedf851bfb70d441de011332030b286baee0c003`.

### Pulizia p10 del 4 dicembre 2026

Dopo POR e stop dell'autoboot, U-Boot ha caricato in RAM kernel,
initramfs e DTB dallo slot salvato `p4-bb4720d565220646`. I CRC
`50d436c2`, `70b8a139` e `aa56399d` coincidevano con la consegna LTE.
Il boot temporaneo senza UUID ha lasciato l'app spenta e l'eMMC smontata.
Sotto lock di manutenzione, il controllo in sola lettura ha verificato
geometria, UUID, link, inode e hash dei binari. La pulizia ha poi
rimosso esattamente le 28 directory dell'inventario approvato. Lo spazio
libero è passato da 150992 a 339327 KiB, con **188335 KiB (183,9 MiB)**
recuperati.

Gli hash dei 28 riferimenti app e dei sei file di boot dello slot salvato
e di quello di rollback coincidono con l'audit. p10 è tornata RO.
La tabella MBR/EBR riletta ha lo stesso SHA-256 dell'audit, UUID
concordanti, p4 e p10 smontate, `tainted=0` e `System halted`.

Su immagini locali, `sfdisk --verify` ha accettato p10 da 2560 MiB e
p4 da 3104 MiB. La prova ext4 ha conservato un file su p10 dopo la
crescita e ha ricreato p4 con l'UUID atteso. L'incremento netto
sull'immagine è 478,3 MiB. Applicato alla misura live dopo pulizia,
proietta circa 809,7 MiB liberi rispetto ai 746,3 MiB di budget.

La migrazione sul target resta sospesa. Nell'initramfs LTE
`radio4g-boot` rifiuta la nuova geometria prima del mount di p10.
Anche i profili di Camera, Microfono, UI e recovery fanno riferimento
alla geometria da 2 GiB. Servono boot, rollback e ripristino di p10
verificati per la geometria da 2,5 GiB. L'utente ha autorizzato la
perdita delle foto e dei WAV di collaudo di p4 durante la futura
migrazione. In questa sessione p4 è rimasta smontata.

Cattura, script con elenco fisso e prove su immagine sotto
`RADIONOVELLI_BUILD_ROOT/serial-p10-cleanup-20261204.6UsF6e/`.
SHA-256 del manifesto `SHA256SUMS`
`56c128ac5a466b418af81cff79a16d903a1aec649462ccf9a8d45998c41c4aa9`.

### Coppia di avvio e recupero per p10 da 2,5 GiB

Pronta offline la consegna
`RADIONOVELLI_BUILD_ROOT/firmware/ui-prototype/storage25-delivery-20261204/`.
Il manifesto SHA-256 di consegna è
`feed252fba37526f71ca4928e9c64ded426c35102d85487df9933031fecae6c3`.
`p4-aa3e6c84d2ac3793` contiene `local-video-1` con il runtime video.
`p4-26e9cafa59fd5836` è il rollback di sistema con `favorites-eq-1`
ricompilata dai sorgenti archiviati e con il runtime Browser LTE.
Entrambi usano il profilo `proposed-2p5gib` e hanno superato R06/R07.
Le prove hanno esercitato il rifiuto della geometria vecchia o mista,
lo staging dei due slot su fixture con ritorno RO e il rifiuto per
spazio insufficiente. Il minimo prima dello staging è 797633 KiB
disponibili su p10, inclusi il prossimo bundle e la riserva.

Il rescue è caricabile via seriale con dimensioni, indirizzi e CRC in
`rescue/manifest.json`. Usa gli strumenti ext4 ARM statici e una LAN
di banco con HTTPS e certificato client. Le prove ARM/QEMU hanno
verificato trasferimento, hash, rifiuto del client senza certificato,
backup a segmenti, crescita e ripristino di un'immagine p10, ricreazione
di p4 e rilegatura delle cache FM/DAB alla nuova geometria conservando
le voci. Il player ARM ha riprodotto H.264/AAC e il titolo atteso di
un DVD PAL sintetico con verifica del caricamento di libdvdcss.

Sul PC, dalla radice del repository, usare la consegna verificata
e una directory privata nuova per i certificati. Sostituire
`IP_PC` con l'indirizzo della rete autorizzata.

```sh
tool=tools/ram-test-6.18/system-contract/storage25_lan.py
python3 "$tool" credentials "$PKI" "$IP_PC"
python3 "$tool" serve --bind "$IP_PC" --backup "$BACKUP" \
  --artifacts "$DELIVERY/lan-artifacts.json" --cert "$PKI/server.pem" \
  --key "$PKI/server.key" --ca "$PKI/ca.pem"
```

Il PC deve disporre di almeno 2 GiB più 128 MiB liberi per il backup.
Caricare il rescue da PC via YMODEM, fermare l'autoboot e controllare i
tre CRC prima del boot temporaneo con `rdinit=/init` e console
`ttymxc3,115200n8`. Nel rescue predisporre in RAM `/run/wpa.conf`
privato e `/run/storage25-net/` con `ca.pem`, `client.pem`,
`client.key` e `origin` contenente `https://IP_PC:9443`. Verificare
l'ora del kernel per TLS e correggerla in RAM se serve. Dopo
`storage25-wifi`, eseguire `storage25-maintenance probe` e
`storage25-maintenance backup` con eMMC smontata. Conservare la ricevuta
e richiedere `STORAGE25_BACKUP_VERIFIED` prima di passare alle scritture.

Le fasi successive sono `storage25-maintenance reshape discard-test-media`
e `storage25-maintenance stage`. Per recuperare la geometria precedente
dal rescue utilizzare la stessa ricevuta e
`storage25-maintenance restore restore-original-p10`. Al termine
dello staging, dopo lo smontaggio e il rilascio del Wi-Fi, eseguire da
U-Boot il ciclo temporaneo video, rollback, video. Verificare p4/p10
in RO, preferiti, play/Stop da microSD e dal lettore, FM e arresto.
L'eventuale selezione persistente richiede i risultati live e
approvazione esplicita. Le prove sulla radio sono registrate
[nella sessione di migrazione](#migrazione-p10-da-25-gib-sulla-radio).

### Migrazione p10 da 2,5 GiB sulla radio

Sessione del 4 dicembre 2026 via J62. L'initramfs del rescue è stato
caricato via YMODEM, con CRC `f92b9585`. Kernel e DTB sono stati
letti dallo slot LTE e verificati con CRC `50d436c2` e `aa56399d`.
Il profilo Wi-Fi e i certificati client sono stati caricati in RAM.
L'hotspot di banco ha consentito HTTPS autenticato in entrambe le
direzioni. Prima delle scritture il PC ha salvato i sette settori
MBR/EBR e tutti i 2 GiB di p10 smontata. Lo SHA-256 integrale
`05320350a98318d701433e0633c902e208e1999c52a9b6237c43246366c03721`
coincide fra radio e PC. Sull'immagine ricostruita sono riusciti
controllo ext4, lettura dei file di boot LTE, crescita e ripristino
con lo stesso hash.

La tabella riletta riporta p10 da 5242880 settori e p4 da 6356992
settori con inizio a 8523776. p10 è cresciuta a 2621440 blocchi da
1 KiB e ha superato `e2fsck`. p4 è stata ricreata con il suo UUID
e le directory di Camera e Microfono. Foto e WAV di prova sono stati
rimossi come autorizzato. Il file storico `.storage-check-20261019`
è stato copiato e riletto con lo stesso hash.

Il rescue ha richiesto il riconoscimento delle sottodirectory Camera
e del file storico, l'uso esplicito di `/usr/bin/mke2fs` dopo la
crescita di p10 e l'estrazione con `gzip -dc` e `tar -xf -`.
Il primo staging si è fermato prima della pubblicazione. Al secondo
tentativo sono stati verificati e pubblicati gli slot
`p4-aa3e6c84d2ac3793` e `p4-26e9cafa59fd5836`. Lo spazio
utilizzabile su p10 è passato da 820952 KiB prima dello staging a
471466 KiB dopo. Il rescue ha riportato p10 RO, smontato entrambe le
partizioni e rilasciato il Wi-Fi con `tainted=0`. Il riavvio
da Linux è terminato con `System halted`, in attesa di POR.
La selezione salvata in U-Boot punta ancora al vecchio slot da 2 GiB.
Dopo POR, `run bootcmd_radio4g` ha letto per entrambi gli slot il
kernel in meno di un secondo e l'initramfs in circa 94 secondi.
Lo slot video ha raggiunto `Starting kernel`; un nuovo POR è arrivato
prima della verifica dell'app. Il rollback è arrivato a `UI_READY` con
`favorites-eq-1`, SHA-256 dell'eseguibile conforme al manifesto, p10 e
p4 in sola lettura, Browser montato e `tainted=0`. L'utente ha
confermato Preferiti, FM e Stop. La seriale ha registrato FM a
101,9 MHz, rilascio del tuner e ritorno di p10 in sola lettura.
Durante la chiusura `favorites-eq-1` è terminata con `double free`
(codice 134) dopo la fase audio worker. Il servizio ha trattenuto
il lock e interrotto l'arresto. Dalla console sono stati verificati
il rilascio di Browser, Camera e audio, poi smontati entrambi i
volumi e raggiunto `System halted` con `tainted=0`.
Il POR successivo ha portato `local-video-1` a `UI_READY` con hash
dell'eseguibile conforme al manifesto, p10 e p4 in sola lettura,
runtime video montato e `tainted=0`.
Il CD audio ha superato Play, Stop ed Espelli. Su microSD, l'MP4
1080p è partito con audio sincronizzato e circa 8 fps stimati sul
pannello. Il MKV HEVC ha mostrato «Errore riproduzione video».
Il Pioneer ha respinto il DVD commerciale prima del probe DVD-Video.
Le prove sulla radio si riferiscono a `local-video-1`. La build
diagnostica è stata verificata offline. Prima della selezione di avvio
persistente restano il confronto dei supporti e la verifica dell'arresto.
[Prove microSD](microsd.md#prova-video-al-banco-del-4-dicembre-2026) e
[DVD](optical.md#prova-dvd-al-banco-del-4-dicembre-2026).

Il seguito per l'OTA resta sulla sola app. La misura in decodifica
del film H.264 originale ha raggiunto al massimo 10,01 fps nelle
varianti provate, sotto la soglia per il rilascio. Il DVD continua
a essere espulso prima del probe e il confronto su PC resta aperto.
La modifica offline corregge lo stato di avvio del player SD ed è
stata verificata con una build ARM, contratti host e mpv ARM/QEMU.
Dopo l'arresto manuale e il POR richiesto, lo slot temporaneo
`local-video-1` ha raggiunto `UI_READY` con p4/p10 in sola lettura.
La UI è poi terminata con codice 134 e messaggio
`free(): unaligned chunk detected in tcache 2` dopo la connessione
Wi-Fi e `UI_TIME_NETWORK started=1`. Il log identifica la sequenza
temporale. La causa della corruzione di memoria resta aperta.
Linux è rimasto raggiungibile da seriale con p4/p10 in sola lettura
e `tainted=0`. Il crash della baseline è un ulteriore blocco per l'OTA.

### Diagnosi di stabilità per il prossimo OTA

L'ELF installato ha completato la raccolta NTP in un processo isolato
con `/dev/rtc0` sostituito da `/dev/null` nel suo namespace. Ha quindi
restituito il previsto errore RTC senza cambiare l'ora di sistema.
Il test isolato non ha riprodotto l'abort della UI. Il codice ora
sincronizza l'accesso al messaggio di errore condiviso tra lettori e
worker, rende atomici fuso e validità RTC e impedisce il doppio avvio
del worker NTP. Il contratto host include due produttori concorrenti
di messaggi e la lettura delle copie pubblicate. La build ARM e i
contratti host di orologio e update sono riusciti. Il server ha superato
il test locale di offerta firmata, compatibilità, rollout e integrità.

### Trasferimento LAN della diagnostica prima del POR

Ripresa della stessa sessione Plink: Linux risponde, il gestore
riporta `UI cleanup failed: 134` e la UI è assente. La verifica
seriale ha confermato il CID `150100384753443452137d1358903400`,
lo slot attivo `p4-aa3e6c84d2ac3793` e p4/p10 in sola lettura
prima e dopo il trasferimento. Durante la riassociazione precedente
il driver Wi-Fi ha registrato un watchdog e completato il recupero.
Il valore di `tainted` alla ripresa è 512, successivo allo 0
rilevato dopo l'abort della UI.
[Traccia Wi-Fi](wifi-network.md#riassociazione-e-trasferimento-lan-del-4-dicembre-2026).

Scaricati via hotspot 9.366.560 byte dell'ELF strumentato in
`/run/radio4g-diag-d368bbc1c05f0279` sul rootfs in RAM. SHA-256
verificato sul PC e riletto sulla radio:
`7d9fc6d89f18f0a2df4a4910fb205e7b85141992c8eb9be3eda5009a85220f4e`.
La prima esecuzione in RAM, con privilegi di mount e regolazione
dell'ora limitati, è rimasta attiva ma ha perso la rete. Questo
risultato ha richiesto una riprova dopo POR.

### Crash intermittente e ricostruzione OpenSSL con pthread

Il 4 dicembre la UI diagnostica ha completato l'arresto con codice 0,
cleanup confermato e rilascio del runtime Browser. p4/p10 smontate e
`System halted` acquisito prima del POR richiesto dall'utente.
La cattura Plink ha interrotto l'autoboot. Il boot temporaneo con
`radio4g_path=/bundles/p4-aa3e6c84d2ac3793/boot` e
`run bootcmd_radio4g` ha raggiunto Linux con CID atteso, p4/p10 RO
e `tainted=0`. La selezione salvata punta ancora allo slot della
geometria precedente `p4-bb4720d565220646`.

L'ELF installato `7732ffcb8ca8ade2a50e0412c256fc4098628a027ac4b52b7dac85d8b49eb024`
ha riprodotto il codice 134 con
`malloc(): unaligned tcache chunk detected` dopo Wi-Fi e avvio NTP.
La sua ricostruzione dai file oggetto conservati ha dato lo stesso
SHA-256 prima dell'aggiunta della cattura dei segnali. L'originale
strumentato ha anche terminato con codice 139. In una serie successiva
tre avvii hanno completato NTP e arresto con codice 0; il quarto ha
prodotto l'abort 134, sempre con `tainted=0`.
Gli indirizzi catturati indicano `__libc_malloc`, `CRYPTO_malloc`,
`CRYPTO_zalloc` e gestione delle cache/metodi OpenSSL. Individuano
il rilevamento della corruzione; la scrittura responsabile resta da provare.

Nella libreria ARM installata, `CRYPTO_THREAD_lock_new` è definita
da `libcrypto-lib-threads_none.o`. I worker HTTPS concorrenti
dell'app possono quindi usare OpenSSL senza sincronizzazione interna.
Il builder Wi-Fi introdotto da `75e08fc` il 16 ottobre passa
`-static` a Configure: nella ricostruzione OpenSSL 3.5.8 questa
opzione disabilita i thread anche con `threads` esplicito.
Il client HTTPS connesso compare in `0bc95a1` del 29 novembre.
Queste date delimitano l'introduzione del rischio; il primo crash
causato da questa configurazione richiede ancora attribuzione.

Il builder ora richiede `threads no-shared`, omette `-static`
da Configure e rifiuta il riuso della libreria se il simbolo del lock
non proviene da `threads_pthread.o`. La libreria ricostruita sul PC
definisce effettivamente il simbolo in quel modulo. Le librerie
`.a` restano disponibili per il link statico dell'app.
Il programma CLI OpenSSL prodotto da questa configurazione e gli helper
Wi-Fi richiedono ancora verifica del link e del runtime.

Il disco del PC si è esaurito durante l'estrazione. La compilazione
OpenSSL riuscita, inclusi i temporanei del compilatore, è sotto
`/dev/shm/radio-threaded-build.oWNbtyCR/firmware/ui-prototype/wifi-r7/`;
il percorso è anche in `/dev/shm/radio-threaded-build-path`.
La libreria canonica sotto il build root conserva ancora i lock inattivi.
La prima app di prova chiamata `radio4g-threaded` è stata collegata
prima della verifica definitiva e usa ancora quella configurazione:
serve un nuovo link alle librerie pthread appena costruite.

Prossimo test discriminante: collegare lo stesso codice dell'originale
alle nuove librerie, verificare i simboli nell'ELF e confrontare avvii
ripetuti con Wi-Fi, HTTPS e NTP, arresto ordinato e prova prolungata.
La variante con correzioni dell'orologio ha completato NTP e cleanup;
anche una variante con il vecchio orologio e altri oggetti aggiornati
ha superato una prova. Il rapporto causale con la correzione
dell'orologio resta aperto. Installazione persistente, gate del nuovo
payload e OTA sono in attesa di questo confronto.

Chiusura della sessione del 4 dicembre: UI assente dopo l'abort della
quarta ripetizione, processi Wi-Fi orfani terminati dopo verifica
dell'identità e del parent, Bluetooth quiescente, Camera in stato
sicuro e runtime Browser rilasciato. GPIO di amplificatore, tuner e
lettore spenti, fault amplificatore alto e `tainted=0`.
Sincronizzazione e smontaggio di p4/p10 completati, poi
`System halted` acquisito. Plink chiuso e porta seriale rilasciata.
La cattura finale è in `serial-storage25-20261204.FX82bv/close-final/`
sotto il build root. Diagnostica, librerie OpenSSL pthread e oggetti
ARM conservati dalla RAM del PC in
`RADIONOVELLI_BUILD_ROOT/stability-20261204/`, con `SHA256SUMS`.
La libreria pthread è costruita e verificata per simbolo; il confronto
live dell'app collegata a quella libreria resta da eseguire.
Al prossimo avvio intercettare U-Boot per la selezione temporanea dello
slot compatibile con p10 da 2,5 GiB, come descritto sopra.

### Confronto live del 6 dicembre: candidata OpenSSL pthread

Sulla stessa unità (CID `150100384753443452137d1358903400`) è stato
avviato temporaneamente `p4-aa3e6c84d2ac3793`; il percorso U-Boot salvato
resta `p4-bb4720d565220646`, p4/p10 sono RO e non è stato usato `saveenv`.
Il gate R07 finale di `openssl-pthread-1` è PASS, senza failure: due ELF ARM
identici SHA-256 `53446e7cacc2488e525c79e340b63f1f4537b2333c916e0c53e70ed716433d4e`,
payload riproducibili e R06 completo PASS. Report sotto
`RADIONOVELLI_BUILD_ROOT/openssl-stability-20261206/r07-final/`.

Nel confronto RAM l'ELF di controllo installato ha completato quattro cicli
Wi-Fi/NTP/HTTPS/cleanup, poi è uscito con codice 139 al quinto avvio dopo
circa due secondi. La candidata ha completato sette cicli con Wi-Fi, NTP,
HTTPS, cleanup e `tainted=0`; nell'ottavo ha restituito codice 1 per un
salvataggio preferenze non confermato (`U27_PREFERENCES_SAVE committed=0`,
`UI_STORAGE_CLEANUP confirmed=0`). La variante con soli lock pthread ha
mostrato lo stesso difetto al sesto ciclo dopo cinque successi. Il Wi-Fi e
l'audio vengono rilasciati nei due casi, p10 torna RO e `tainted=0`.
L'app di controllo lascia una directory Wi-Fi vuota in `/run` dopo il crash;
è stata rimossa solo dopo verifica che non vi fossero processi proprietari.
Il primo tentativo della candidata con tale directory presente non prova la
rete; la serie valida è quella successiva alla rimozione.

La candidata è stata poi avviata per 612 secondi in RAM senza crash e con
`tainted=0`. L'utente conferma FM udibile e Stop efficace; la traccia registra
sintonia 102,5 MHz e RDS `RTL102.5`. Il cleanup finale non è stato confermato
per lo stesso salvataggio preferenze fallito.

La diagnosi ha isolato il banco prova: la shell seriale PID 1 tratteneva
aperti i descrittori 8 e 9 con lock esclusivi su
`/run/radio4g-data.lock` e `/run/radio4g-media.lock`. Il lock dati rimaneva
in `/proc/locks` con proprietario originario PID 504 anche dopo l'uscita
di quel processo, perché il descrittore era ancora aperto nella shell.
`radio_persist_begin()` restituiva false con `errno=11`. Dopo Stop della
diagnostica e verifica di p4/p10 RO, i due descrittori sono stati chiusi:
il lock dati è scomparso. Senza quel lock esterno la candidata ha salvato
profilo Wi-Fi e cambio di volume (`committed=1`), riportato p10 RO e
completato il cleanup con tutte le fasi confermate. Otto ulteriori cicli
su otto hanno avuto Wi-Fi, NTP, HTTPS, codice 0, cleanup e `tainted=0`.

Revisione generale dei lock, senza modifiche al codice: i writer preferenze
e cache trattano un `radio_persist_begin()` fallito come blocco definitivo
del writer; il salvataggio profilo Wi-Fi segnala il fallimento ma non blocca
lo shutdown. `radio_media_begin()` usa lo stesso schema non bloccante per p4,
con impatto potenziale su Camera e Microfono. I `trylock` per snapshot
CD/SD evitano blocchi del passo UI; il Bluetooth rifiuta una richiesta
quando il mutex è occupato. Il caso live è attribuito ai descrittori del
banco prova, non dimostra un difetto in questi altri percorsi. Un futuro
test discriminante deve distinguere contesa temporanea, lock esterno e
commit incerto senza riprovare alla cieca una transazione pubblicata.

L'app `openssl-pthread-1` è stata installata nello slot attivo
`p4-aa3e6c84d2ac3793`: `current=53446e7c...`, `previous=7732ffcb...`,
entrambi verificati con `SHA256SUMS`. Dopo l'installazione il gestore ha
avviato la nuova UI, Wi-Fi/NTP/HTTPS sono riusciti, p10 è RO e `tainted=0`.
I log selezionati sono conservati in
`RADIONOVELLI_BUILD_ROOT/openssl-stability-20261206/openssl-proof.tar.gz`
con SHA-256 `202c403d03ab93f2cf7b250c97f02a8d390fc8813e6d8508827c9b500bcea25a`.
Prima del cambio, il boot U-Boot salvato puntava a
`p4-bb4720d565220646`, incompatibile con la nuova geometria.
L'artefatto OTA e il manifesto di questa prima release sono conservati
sotto `openssl-stability-20261206/ota-openssl-pthread-1/`; non furono
firmati né pubblicati perché la stessa release era già installata.

Dopo autorizzazione esplicita, l'app è stata fermata con
`U24_STORAGE_UNMOUNTED` e `System halted`; al POR U-Boot ha confermato il
vecchio `radio4g_path` e ha letto i tre file del nuovo slot. Registrato il
valore precedente, è stato eseguito un solo `saveenv` con
`radio4g_path=/bundles/p4-aa3e6c84d2ac3793/boot`, concluso da
`Writing to MMC(1)... done`.

Secondo POR completato: U-Boot ha riletto
`radio4g_path=/bundles/p4-aa3e6c84d2ac3793/boot` dall'ambiente salvato.
`run bootcmd_radio4g` ha caricato kernel, initramfs e DTB del percorso
salvato; Linux ha verificato l'ELF e raggiunto `UI_READY` con app
`openssl-pthread-1` SHA-256
`53446e7cacc2488e525c79e340b63f1f4537b2333c916e0c53e70ed716433d4e`.
CID e p10 da 5242880 settori concordano, p4/p10 sono RO e `tainted=0`.
La RTC ha segnalato perdita di alimentazione; successivamente Wi-Fi, NTP
e attestazione HTTPS sono riusciti (`rtc_os_match=1`, `https_trusted=1`)
e p10 è tornata RO. Il boot persistente compatibile con p10 da 2,5 GiB
è dunque verificato su questa unità. La vecchia variabile U-Boot è nella
cattura seriale precedente; il rollback di sistema disponibile è
`p4-26e9cafa59fd5836`, distinto dal rollback della sola app.

Catture ed evidenze locali in
`RADIONOVELLI_BUILD_ROOT/serial-storage25-20261204.FX82bv/`.
La stessa directory contiene il rescue aggiornato con le correzioni
della sessione, con CRC dell'initramfs `67e2a647` e relativo
`rescue/manifest.json`. La copia p10 e il file storico p4 sono
conservati nella sottodirectory privata.

### OTA app-only `openssl-pthread-2`: installazione e POR

Il 6 dicembre il correttivo app-only `openssl-pthread-2` ha aggiunto una
breve attesa limitata per il mutex e il lock dati occupati, prima di ogni
remount o transazione. Se il lock resta occupato, il salvataggio fallisce
senza iniziare il commit. Test host di contesa temporanea e timeout superati.
Il gate R07 definitivo è PASS con 107/107 test host, due ELF ARM identici,
payload e R06 superati. Il primo tentativo del gate era aperto soltanto
perché `qemu-arm` mancava da `PATH`; ripetuto con il tool disponibile.
ELF SHA-256 `09ba3349a021fd004dbbd5bb720f1ce7c18549684114adf456bfdbe424320154`.
In RAM sulla radio, volume salvato (`committed=1`), Wi-Fi/NTP/HTTPS riusciti
e cleanup confermato per audio, controlli e Bluetooth; p10 RO, `tainted=0`.
La versione installata `openssl-pthread-1` è stata riavviata prima dell'OTA.

Manifesto e firma Ed25519 verificati con la chiave pubblica configurata
sulla radio; manifesto e ELF riletti via HTTPS con hash identici.
Pubblicazione iniziale a rollout zero, poi offerta pilota 1% per coorte 0
e sola versione sorgente `openssl-pthread-1`. L'utente conferma download,
installazione OTA, FM udibile e Stop funzionante. La seriale conferma
`current=09ba3349…`, `previous=53446e7c…`, `UI_READY`, Wi-Fi/NTP/HTTPS,
p4/p10 RO e `tainted=0`. Dopo Stop FM, mute e alimentazione amplificatore
sono bassi, fault alto e alimentazione DAB bassa. Evidenze in
`RADIONOVELLI_BUILD_ROOT/openssl-stability-20261206/r07-pthread-2-pass/`,
`ota-openssl-pthread-2/` e `serial-pthread-2/`.
Arresto da pannello con cleanup confermato, `U24_STORAGE_UNMOUNTED` e
`System halted`; al POR successivo il boot salvato ha caricato Linux 6.18
e `openssl-pthread-2` con lo stesso SHA-256. CID
`150100384753443452137d1358903400`, p10 5242880 settori,
`previous=53446e7c…`, `UI_READY`, Wi-Fi/NTP/HTTPS riusciti, p4/p10 RO e
`tainted=0`. Cattura `serial-pthread-2-por/` nella stessa build root.

### Ricerca YouTube nativa e preavvio del player

Il candidato separa la ricerca LVGL dal player Chromium. Da Impostazioni →
Cerca su YouTube il campo è subito disponibile. In parallelo la radio
rilascia l'audio, prepara il FIFO e apre la pagina HTTPS `/youtube/player/`
del portale. Il client invia la query all'API con bearer mentre Chromium si
prepara. La pagina crea l'iframe ufficiale soltanto quando riceve l'ID del
primo risultato. Se l'autoplay è bloccato si tocca Play nel player.
Indietro conserva la query e riusa Chromium per un minuto di inattività.
Stop, uscita e standby cancellano la ricerca e rilasciano il processo e
l'audio. Pubblicare la pagina su staging prima di provare l'app.

Il riferimento per il 10× è **Cerca → riproduzione stabile sulla radio**.
Confrontare la versione attuale e il candidato alternando le prove, con le
stesse query, clip e rete. Includere il tocco su Play quando serve.
Correlare `YOUTUBE_TIMING`, `YOUTUBE_WARM`, `YOUTUBE_PLAYER`,
`BROWSER_PCM_FIRST_WRITE` e la durata di `youtube_upstream` sul server.
`first_playing_refresh` è il primo refresh osservato nello stato Playing.
Il primo write PCM è riportato una volta per acquisizione audio. Per
verificare continuità, scatti e inizio video/audio usare il pannello e
l'uscita audio sullo stesso tratto dei video. Registrare anche i tentativi
che non raggiungono una riproduzione stabile e distinguere invio rapido,
digitazione e ricerca da riconoscimento.

Con `RADIO_BROWSER_DIAGNOSTICS=1` il launcher diagnostico espone gli eventi
e le misure del player. Per il confronto isolato, `RADIO_BROWSER_PROBE_MODE=pipe`
esclude la cattura JPEG. Se le pause permangono, confrontare con la clip
locale e correlare buffer e cadenza prima di intervenire sul renderer.
Chromium host e simulatore hanno verificato ricerca con runtime freddo,
Play esplicito, ritorno con query conservata, Stop con risposta tardiva,
scadenza del preavvio e crash con rilascio audio simulato. La misura del
10× e la fluidità restano da verificare sul target.

Il candidato `youtube-fast-1` ha superato 103 test host, le due build ARM
identiche e i contratti QEMU. Il confezionamento R07 è aperto per assenza del
manifesto storico `v1-browser-r8-scroll7-2gib-reviewed/SHA256SUMS`. La verifica
R06 eseguita senza payload ha passato 59 controlli su 60. L'audit delle
scritture Camera supera il budget anche sulla build precedente.

### YouTube con audio separato dal preavvio e frame RGB565

In `youtube-fast-2` il runner prepara il FIFO in RAM e avvia Chromium
mentre la sorgente corrente suona. Il tocco su Cerca invia la query e
richiede il passaggio audio in parallelo. L'iframe parte dopo risultato,
pagina e acquisizione audio. Il test host verifica anche lo scarto del PCM
residuo, Stop, risposta tardiva, crash e scadenza del preavvio.

Il worker decodifica i JPEG YouTube in RGB565 con tre buffer riutilizzabili.
Il bridge tiene il frame compresso più recente. Il worker pubblica un solo
frame pronto e LVGL rilascia il buffer precedente a refresh terminato.
`RADIO_YOUTUBE_CAPTURE` seleziona `1024x480` (predefinito),
`854x480` o `640x360`. `RADIO_YOUTUBE_FRAME_MS` imposta l'intervallo
minimo del profilo adattivo (50 ms di default). Con la diagnostica,
`YOUTUBE_DECODE`, `BROWSER_FRAME` e `BROWSER_FB_COPY` separano decodifica,
trasporto e copia nel framebuffer. Il refresh LVGL resta un riferimento
applicativo.

Il confronto offline con una clip sintetica H.264/Opus di 4 s a 15 fps
ha decodificato 60 frame senza scarti in Chromium PC, senza cattura e
con ciascuna geometria. Il CDP ha trasportato circa il 29% di dati Base64
in meno a 640×360 rispetto a 1024×480. La prova Chromium/Weston host
con renderer software ha riprodotto la clip senza screencast e ha
verificato il ciclo del player simulato. Il percorso selezionato nell'app
usa JPEG. Wayland resta un prototipo host. L'integrazione con la barra
LVGL, il passaggio DRM/touch e le prove Etnaviv, DMA-BUF e CODA960
restano aperti. Il builder Wayland richiede il sorgente Chromium ARM
predisposto con la procedura canonica.

Build e verifica offline di `youtube-fast-2` in
`$RADIONOVELLI_BUILD_ROOT/firmware/ui-prototype/r07-youtube-fast-2/`.
Superati 103 test host, due build ARM identiche, contratti QEMU e
sanitizer. Il confronto dei due decoder JPEG è eseguibile su ARM con
`youtube-jpeg-probe`; i tempi emulati non decidono il decoder per il
target. R07 resta aperto per il manifesto storico mancante. Il prossimo
test discriminante sulla radio è la stessa clip con e senza screencast,
seguita da un confronto end-to-end con l'iframe su rete stabile.

### Assistenza remota per il collaudo YouTube

L'aggiornamento app-only firmato `connected-13` (commit `80f557d`) è in
offerta pilota dal 3 dicembre 2026 per le radio con `connected-12` nella
coorte 0. Manifesto, firma e bundle sono stati verificati via HTTPS.
L'offerta è stata verificata anche su versioni e coorti escluse.

`connected-13` chiede un consenso di 30 minuti da
Impostazioni → Aggiornamenti. Annotare l'ID breve della radio, riprodurre
il problema YouTube e richiedere il report dalla scheda Dispositivi del
portale mentre la radio è accesa e connessa. Per diagnosticare l'avvio,
correlare `BROWSER_RUNTIME_STATE`, `BROWSER_SEARCH_PREPARED`,
`BROWSER_YOUTUBE_NAVIGATE`, `BROWSER_YOUTUBE_DOCUMENT_READY` e
`BROWSER_EXIT`. Per `BROWSER_YOUTUBE_NAVIGATION_FAILED` i codici di
causa 1, 2 e 3 indicano rispettivamente TLS, DNS e altro errore di rete.

Il report include eventi selezionati dai log in RAM della UI corrente e
precedente, del runtime Browser e dell'avvio Bluetooth, più un riepilogo
del kernel. L'app deve essere viva e raggiungere il portale. Per guasti
prima dell'avvio dell'app o della rete serve la console di recupero.
[Operazioni sul portale](../../../server/README.md#pubblicazione-e-staging).

Offline sono passati 104 test host, 60 controlli R06 e lo scambio del
report tra il runner C e Django. Le due build ARM sono identiche e QEMU
conferma la versione. R07 resta aperto per il manifesto del payload
storico mancante. Sulla VPS sono confermate la migrazione
`0014_support_report` e la risposta 401 senza credenziali. La VPS rimuove
ogni ora i report scaduti da almeno sette giorni.

Nel collaudo del 3 dicembre l'utente ha confermato `connected-13`,
Wi-Fi e consenso. Il primo report remoto è arrivato circa 14 s dopo la
richiesta. Il portale ha risposto alla ricerca in 308 ms e ha servito
la pagina player con HTTP 200 in 4 ms circa 38 s più tardi. Il secondo
report conferma runtime disponibile e montato, poi
`BROWSER_YOUTUBE_NAVIGATE`, `BROWSER_YOUTUBE_FAILURE phase_code=1
reason_code=1 code=0` e uscita del bridge. Il bridge ha atteso per 2 s
la risposta DevTools di `Page.navigate` e ha chiuso la sessione prima
di confermare il documento. Il test successivo deve coprire una risposta
DevTools tardiva e misurare separatamente il preavvio, la navigazione e
la riproduzione stabile.

Nella riprova sulla stessa radio, l'utente ha confermato che il player si
è aperto e che, dopo il tocco su Play, sono partiti audio e video. La
ricerca nativa è sembrata nettamente più rapida del vecchio percorso
Browser. Il portale ha risposto alla ricerca in 313 ms e, circa 9,5 s
dopo, ha servito la pagina player con HTTP 200 in 9 ms. Questa misura
si ferma alla pagina del portale. Il tempo fino alla riproduzione
stabile e il confronto quantitativo con il Browser restano aperti.

Durante l'ascolto l'utente ha osservato blocchi di buffering e audio e
video a scatti. Al tocco nel player per interrompere la visione, il
riquadro è diventato nero ed è comparso «Video non disponibile».
Il terzo report è arrivato circa 18 s dopo la richiesta. I suoi 40
eventi UI erano tutti periodici e il report non conteneva più gli eventi
YouTube della riprova. La pagina del player inoltre riduce `onError`
a uno stato generico e scarta il codice numerico. La causa del
buffering e della schermata nera resta da identificare.

Nel prossimo collaudo, acquisire un report mentre si manifesta il
buffering e uno subito dopo il tocco che provoca la schermata nera.
Conservare nel report le transizioni del player e il codice numerico
dell'iframe. Confrontare sulla stessa clip avanzamento e buffer
del media, continuità PCM e cadenza dei frame presentati. Verificare
separatamente pausa/ripresa nel player, Stop e Indietro dell'app.

### Correttivo YouTube connected-14

Il bridge tratta una risposta DevTools tardiva a `Page.navigate` come
navigazione pendente. Entro 20 s dall'invio verifica URL e interfaccia del
documento principale. La pagina mantiene il contratto di `connected-13`
e invia campioni numerici solo quando il nuovo bridge li richiede. Il
report con consenso include transizioni, errore iframe, posizione,
refresh e vuoti PCM conservati in RAM anche dopo lo scorrimento dei log.
Il client nativo distingue inoltre la quota giornaliera esaurita con HTTP 429.

Su Ubuntu, con Chromium software, due core fisici, 2 GiB e simulatore
RGB565, una clip sintetica H.264/AAC da 19 s a 15 fps ha prodotto 283
refresh a 1024×480 e 284 a 854×480. P95 73 ms in entrambe le configurazioni.
Il profilo a 854×480 riduce il riquadro a parità di altezza ed è il default
del candidato. Il decoder JPEG ARM e il client HTTPS hanno funzionato
con QEMU Cortex-A9. Chromium ARM ha mostrato la versione 155, poi il
sandbox ha impedito l'avvio del renderer sotto QEMU. Le misure del video
si riferiscono a Chromium host e all'uscita SDL.

Lo staging temporaneo ha usato il vero Django con PostgreSQL e HTTPS
locale, risposte Google e iframe simulati. Verificati ricerca, recupero
della navigazione da 2,4 s, Play, buffering/ripresa, pausa, errore iframe
con codice, Indietro, Stop e cleanup. Uno Stop durante la navigazione
pendente ha chiuso Chromium prima della conferma del documento.
Verificati anche risposta vuota,
quota e transazione OTA con rifiuto dell'ELF alterato. Suite app host
104/104, suite Django 26 passati e un test facoltativo saltato, due build
ARM identiche, contratti ARM/QEMU superati e 60/60 controlli R06
eseguibili senza il payload integrato. R07 resta aperto per il
manifesto storico mancante. Log in
`$RADIONOVELLI_BUILD_ROOT/firmware/ui-prototype/youtube-connected14.5VUhRX/`.

ELF ARM SHA-256
`9dd2831c56a91b20a8310ff9b1a2306992ec42b264fc70c5a4e83f52da7f779f`.
Offerta app-only firmata per `connected-13`, coorte 0. Verificati
manifesto, download e SHA-256 dal dominio HTTPS, oltre alle esclusioni
per altra versione e altra coorte. La VPS serve la pagina aggiornata
dall'immagine `radio4g-server:connected-14-web`; il deploy GitHub
successivo deve includere le modifiche server di questo correttivo.
Il prossimo test discriminante è riprodurre lo stesso video pubblico
dall'inizio alla fine sulla radio, verificando pausa/ripresa e catturando
un report con consenso in caso di buffering o schermata nera. Cadenza
fisica del pannello, timing ALSA e continuità con YouTube reale restano aperti.

### Client connesso: stato live del 29 novembre 2026

Sulla radio verificata via COM8, `/run/radio4g-app-root` indica
`/persist/bundles/p4-bb4720d565220646/app`. Il link `current` punta a
`releases/544709bd030637db4ba5902b72b1b9659636ae7b2a590892b69b87b846f09dfe`
(`connected-6`, SHA-256 dell'ELF `544709bd030637db4ba5902b72b1b9659636ae7b2a590892b69b87b846f09dfe`);
`previous` punta a `releases/c1828f059d1d58f0cc4704acb4ebe8faea7722b5117ca3056d1904f1fc10195e`
(`connected-5`). p10 era montata in sola lettura e `tainted=0`. Questi
controlli, e non il nome dell'archivio, definiscono la baseline per il prossimo
aggiornamento app-only.

La ricerca `thriller` nella pagina leggera dello staging ha aperto il primo
risultato nel player ufficiale. Dopo il tocco Play, l'utente ha confermato
video e audio, Indietro verso la ricerca e riproduzione a 480p. Persistono
frequenti pause di buffering; il percorso YouTube è accettato per il collaudo
funzionale, senza qualifica di fluidità. Il server invia
`Referrer-Policy: strict-origin-when-cross-origin` per il player e presenta
una viewport massima di 854×480. La prova usa ancora la mappatura dell'host
di staging e il permesso DNS applicati in RAM; dopo un periodo di assenza di
traffico, il Wi-Fi risultava associato ma senza risposta nemmeno dal router.
Una riassociazione ha ripristinato router e HTTPS verso il PC. Occorre
distinguere questa perdita di connettività dal buffering del player in una
prova più lunga.

Il successore `connected-7` include la pubblicazione leggibile di
`/etc/resolv.conf` per il Browser e la risoluzione esplicita dell'host
`sslip.io` di staging nelle chiamate HTTPS del client. Il gate offline R07
in WSL Ubuntu 24.04 è PASS: 101 test host, due ELF ARM identici, QEMU e R06.
Il bundle app-only è
`firmware/ui-prototype/connected-7-dns-20261129-02/app-update.tar.gz`,
SHA-256 `1d60fe7e36579b3caaec61b280fc710ed1ac6681a83bc2ecd81cd7b28313fa96`;
ELF SHA-256 `99d082e8712142f16364a004575d58e654a7b1ec7c29d940c7643ce00a61a3f8`.
È stato confezionato per la baseline `connected-6`. Il 29 novembre l'utente
ha autorizzato l'installazione persistente sullo stesso slot. Il primo
tentativo è terminato prima della scrittura perché l'ELF in RAM aveva modo
`0600` e il preflight di compatibilità non poteva eseguirlo. Dopo `chmod 755`
e controllo degli hash, il gestore RAM ha concluso l'update con codice 0:
`current` punta a
`releases/99d082e8712142f16364a004575d58e654a7b1ec7c29d940c7643ce00a61a3f8`
e `previous` a
`releases/544709bd030637db4ba5902b72b1b9659636ae7b2a590892b69b87b846f09dfe`.
L'ELF installato ha l'hash atteso, p10 è tornata RO e `tainted=0`. Il
riavvio della sola app ha restituito codice 0 e `UI_READY`; il rollback
manuale ora seleziona `connected-6`. La prova di rollback con dati prodotti
da `connected-7` resta aperta.
L'ELF
`connected-7` e il gestore RAM sono stati trasferiti via LAN in `/tmp`:
SHA-256 dell'ELF sulla radio `99d082e8712142f16364a004575d58e654a7b1ec7c29d940c7643ce00a61a3f8`,
identico all'host; gestore RAM `c91536185f4b1fb2ce28cabf5254a511a8dd6a8df5783cc8ab5f54775cf18af3`,
identico all'host. Durante il trasferimento p10 è rimasta RO e `current`
era ancora `connected-6`.

Nel catalogo Web ricevuto dallo staging, l'utente ha selezionato Radio Onda
Rossa e confermato la miniatura con T bianca su fondo colorato. Il Play ha
restituito «URL non raggiungibile» per lo stream pubblicato
`https://s.streampunk.cc/ondarossa.ogg`; la visualizzazione della miniatura
è verificata live, mentre ascolto e continuità sync sono da provare con uno
stream raggiungibile. Lo staging include «Test riconoscimento» sulla LAN per
separare la verifica del trasporto dalla disponibilità dello stream esterno.
Il suo primo server di prova consegnava l'MP3 a circa 6,6 KiB/s e il decoder
scadeva senza frame. Con lo stesso file servito immediatamente dall'host,
l'utente ha confermato l'audio; restano piccole pause circa ogni cinque
secondi. La prova distingue il decoder funzionante dalla qualità del
trasporto. Il catalogo Web di staging è stato poi ampliato a 14 voci
(pubblicazione 8, 6.376 byte, SHA-256
`a8a6e6765b34c4a287a28458d516ebae846fef98a5fc4f533d7dddec8b1e919d`).
Le dodici voci aggiunte provengono dallo snapshot locale Radio Browser del
26 settembre e non sono ancora qualificate per raggiungibilità/decodifica
sulla radio. Dopo il primo avvio di `connected-7`, il file
`catalog-staging.v1` sulla radio è passato da 3.072 a 8.419 byte e contiene
Radio Rock 106.6 e Virgin Radio Classic Rock; `catalog-staging.v1.previous`
conserva la copia da 3.072 byte. L'utente ha confermato il nuovo catalogo
sul pannello e audio pulito da Radio Rock 106.6. Questo qualifica la ricezione
del catalogo e l'ascolto di quella voce sul target; non estende l'esito alle
altre undici voci aggiunte. Un sync durante ascolto attivo resta da
osservare separatamente.

Nel controllo esteso successivo l'utente ha trovato «URL non raggiungibile»
per Radio 24, Rai Radio 1/2, Radio Deejay, Radio Onda Rossa, RTL 102.5,
GEDI/Capital, RDS e RDS 100%, Dimensione Suono Roma e Soft. Virgin Radio
Classic Rock si ascolta con buffering di circa due secondi ogni sei o sette.
Radio Rock 106.6 resta la voce con audio pulito confermata. Lo staging ha
quindi sostituito la pubblicazione Web con una selezione completa di dieci
stazioni senza «Test riconoscimento», descritta in
`server/staging/stations-web-curated-20261129.json`. I dieci URL HTTPS
hanno restituito HTTP 200 e campioni MP3/AAC decodificabili dal PC WSL;
pubblicazione 9, 4.364 byte, SHA-256
`1694d296f0380791b452640642097b25136e8dc7186190ddba9d417db0705976`.
Questa è una qualifica PC dei singoli endpoint, non ancora delle dieci
riproduzioni sulla radio. Dopo Stop e cleanup confermato, il gestore RAM ha
riavviato la sola app con codice 0. Il sync live ha sostituito
`catalog-staging.v1` (6.195 byte) e conservato la copia precedente da 8.419
byte. Nella copia attiva sono presenti i dieci nomi e assente «Test
riconoscimento»; p10 è RO e `tainted=0`. Conteggio e ascolto sul pannello
restano in prova con l'utente.

L'utente ha poi ascoltato tutte le dieci voci. Audio pulito: Radio Rock
106.6, Radio Popolare Milano, Radio Monte Carlo FM, Radio Piterpan HQ e
Radio 80. Buffering intermittente: Radio Number One, Subasio, Radio
Radicale, Radio 2000 e Virgin Classic Rock. Il player alterna effettivamente
fasi di buffering e ascolto nei log; `signal_poll` ha mostrato RSSI
istantaneo -57 dBm e media -82 dBm, insufficienti da soli ad attribuire
la causa a Wi-Fi o stream. Su richiesta dell'utente, la pubblicazione Web
11 usa le cinque voci stabili e tre sostituti AAC da 64 kb/s verificati
HTTP 200 e decodificati sul PC: Radio Company, Radio Easy Rock, Otto FM.
Otto loghi dai siti ufficiali sono stati ridotti a PNG entro 192×192;
manifesti di selezione e fonti in `server/staging/`. Snapshot Web SHA-256
`70dbb4fdf8e843839cfee40dbe8fd63027bd431ab7a2529e662383c8d8cde5a6`,
5.286 byte; gli otto artefatti hanno superato controllo HTTP di dimensione
e hash. Dopo Stop e riavvio controllato della sola app, la radio ha salvato
la nuova copia attiva da 101.976 byte con gli otto nomi, conservando la
copia precedente da 6.195 byte. p10 è RO, `tainted=0` e `current` resta
`connected-7`. Il riscontro successivo ha confermato otto miniature e audio
pulito per Company ed Easy Rock; Otto FM ha mostrato buffering. I marchi
restano dei rispettivi titolari:
lo staging non prova il diritto di redistribuzione in produzione.
Nel collaudo successivo, Radio Company e Radio Easy Rock hanno audio pulito
e tutte le otto miniature sono state confermate dall'utente; Otto FM ha
buffering ed è stato sostituito da Radio Easy Network, AAC 64 kb/s con
HTTP 200 e decodifica PC. La pubblicazione Web 12 conserva otto voci e
otto loghi, snapshot SHA-256
`b412c52d33a25f5f197ed6ff54985461c12b312be541ba82b694d5434052062e`,
5.302 byte. Gli otto artefatti e l'ETag hanno superato verifica HTTP.
Dopo Stop e riavvio della sola app, il catalogo attivo sulla radio misura
107.005 byte, include Easy Network ed esclude Otto FM; la copia da
101.976 byte è conservata. p10 è RO e `tainted=0`. L'utente ha confermato
il logo di Easy Network e audio pulito senza buffering nel minuto di prova.
La pubblicazione Web 12 è congelata sullo staging: otto stazioni e otto
loghi, hash attivo verificato nel database del server, copia precedente
disponibile. Le otto voci hanno ora un esito di ascolto positivo sul target;
la durata limitata delle prove non qualifica affidabilità continua o diritti
di redistribuzione dei marchi in produzione.

Nel ricontrollo COM8 del 29 novembre il CID eMMC era
`150100384753443452137d1358903400`. L'ELF in esecuzione e `current`
avevano entrambi l'hash di connected-7; verificato anche l'ELF connected-6
in `previous`. p10 era RO, taint 0. Le copie attiva e precedente del
catalogo misuravano rispettivamente 107.005 e 101.976 byte. La radio
(10.0.0.5) ha aperto una connessione TCP al relay 10.0.0.3:18447 anche
se il ping non riceveva risposta. Dal PC, HTTPS con la CA corrispondente
a quella della radio ha restituito 200 su `/health/sync`. Confermati nel
database pubblicazione Web 12, digest del contenuto, otto voci e otto loghi.

**Riconoscimento sullo staging.** L'indice contiene una sola impronta.
`/health/music` restituisce 503 con `index_day=null`, ma il POST
autenticato dal PC riconosce un estratto di 12 secondi di `web-reference.mp3`
(offset 5 s, WAV PCM mono 16 kHz, 16 bit): HTTP 200, *Vibe Ace* di Kevin
MacLeod. Dodici secondi di silenzio nello stesso formato danno HTTP 204.
Questi esiti forniscono i controlli del server per la prova successiva:
cattura PCM sulla radio, POST del client e risultato sul display per sorgente.

Prova Web successiva: pubblicazione 13 con le otto voci e loghi della 12 più
«Test riconoscimento», stream MP3 LAN verificato HTTP 200 e hash identico al
riferimento del banco. Lo snapshot completo misurava 5.951 byte e aveva
SHA-256 `8e90d18981a79c9ad1746be08eed32b0f537c43e6a605994df1b506ca47456c5`.
Dopo Stop e riavvio della sola app, il catalogo attivo sulla radio misurava
107.654 byte e la copia precedente 107.005 byte. Sullo staging è poi stata
attivata la pubblicazione 14 con lo stesso artefatto della 12, otto voci e
otto loghi, SHA-256 `b412c52d33a25f5f197ed6ff54985461c12b312be541ba82b694d5434052062e`.
Durante il successivo Stop/start COM8 ha smesso di restituire il prompt.
L'utente ha confermato radio accesa e aggiornamento ricevuto; il catalogo
attivo dopo il ripristino, il display e p10 richiedono ancora verifica live.
WSL è stato riavviato su richiesta per liberare RAM; staging HTTPS tornato
operativo, `/health/sync` HTTP 200 e pubblicazione 14 confermata nel database.
Un POR successivo ha avviato il kernel 6.18.52 e l'app connected-7. Prima
del nuovo sync il catalogo da 107.654 byte era ancora attivo; p10 era RO,
`tainted=0`, `current` e `previous` puntavano agli hash attesi. Dopo Stop
in Home e disconnessione/riconnessione Wi-Fi dal menu, l'utente ha confermato
la scomparsa di «Test riconoscimento» sul display. Il server conferma la
pubblicazione 14 con le otto voci originarie. COM8 continua a mostrare
l'input senza restituire il prompt, quindi hash e dimensione della copia
locale successiva al sync, p10 e taint finali restano da rileggere.

Per il primo aggiornamento app-only del 26 novembre, la baseline era l'ELF EQ2 del
25 novembre, SHA-256 `4244b133cec55307ab61999fbdda1da27f5ccd326bbb3bd5152afb621960048a`.
Al termine dell'installazione EQ2 il link `previous` puntava a
`releases/bc03aba1d243b54d982ae616e1fff3350fc9bbf7cec7b565dd54b3389cd30d20`.
Prima di quell'update occorreva rileggere entrambi i link nella root indicata da
`/run/radio4g-app-root`. Dopo l'attivazione di quel successore, il rollback
app-only deve selezionare EQ2 sullo stesso slot. Verificare anche la lettura
dei preferiti, preset e profili EQ prodotti dal successore.

Il candidato app-only `connected-1` per questa baseline ha superato R07
host/ARM/QEMU il 26 novembre. La consegna locale è
`firmware/ui-prototype/connected-client-20261126-02-delivery/app-update.tar.gz`,
SHA-256 `8ed67fd5a5b6007383bbeeb1a0602ca689ba1966c2961cd29886158b56508ccc`.
I due build indipendenti dell'ELF danno
`a48cec134ef3a8762776275e8b8b9ed01afe8742d16eccbc5ae808f99f01b89e`.
Nella fixture del launcher il ritorno a EQ2 ha conservato frequenza FM,
volume e curve EQ. Il rollback della successiva release di staging
`connected-2` ha ripristinato `connected-1`. Il launcher conserva un
solo link previous. Il report R07 e il verbale di rollback accompagnano
l'archivio. Questo è il contesto storico di `connected-1`; la baseline
attuale è riportata nella sezione live sopra.


Il candidato Camera `p4-c498aa7ca5960137` deriva dallo slot LTE
`p4-bb4720d565220646` e ha superato il collaudo utente in boot temporaneo il 24 novembre 2026.
[Misure e limite post-scatto](camera.md#collaudo-live-del-24-novembre-2026).

Il 23 novembre il bundle `cd-reinsert-20261123-01` ha superato il
collaudo del lettore CD in RAM sul boot temporaneo L01-L04. La versione
persistente R07 usa ancora la UI `76f8c59d...`. Rispetto al manifesto
sorgenti della sua consegna, la base della UI provata include modifiche
anche a Browser, cellulare, gestione dell'ora e viste. Il collaudo CD
copre il percorso descritto nella [scheda del lettore](optical.md).

### Navigazione Browser e candidato per il collaudo sulla radio

**Prova offline di consenso e navigazione.** La Home LVGL accetta un URL o
il tocco su Apri YouTube durante l'avvio del worker. L'intenzione viene
inviata al primo frame della sessione. La tastiera dell'indirizzo mantiene
la viewport Chromium a 1024x480. La tastiera dei campi web usa 1024x216.

Il confronto con il bridge estratto da `v1-browser-r8-scroll7/sources.tar.gz`
usa lo stesso Chromium host, entrambi i bridge su filesystem Linux e profili
vuoti. `tools/prototype-ui/browser/test_consent_flow.py` serve in loopback
3.000 schede, un dialogo modale e una clip VP8/Opus. In dieci aperture per
variante, alternando accettazione e rifiuto, la clip ha superato un secondo
di riproduzione e il profilo temporaneo è stato rimosso dopo ogni chiusura.

| Mediana host su dieci aperture | scroll7 | Sorgenti correnti |
|---|---:|---:|
| Creazione worker → primo JPEG Home | 114 ms | 108,5 ms |
| Invio URL → consenso pronto dopo due callback di rendering | 57,5 ms | 60 ms |
| Invio tocco → evento di scelta ricevuto in loopback | 26,5 ms | 28,5 ms |
| Invio scroll → evento di scorrimento ricevuto | 12,5 ms | 11 ms |
| Picco campionato PSS dell'albero worker e Chromium | 248,1 MiB | 247,9 MiB |

Per ripetizioni sullo stesso host adottiamo soglie di regressione di 170 ms
per il primo JPEG, 90 ms per il consenso, 45 ms per il tocco, 25 ms per lo
scroll e 280 MiB di PSS (massimo di dieci cicli). Il massimo corrente è
rispettivamente 126, 73, 32, 18 ms e 249 MiB. La misura del consenso termina
nel documento. La consegna sul pannello, l'uscita PCM, il passaggio al
player YouTube e il carico dei servizi pubblici richiedono prove dedicate.
Il crash storico dopo il consenso non si è riprodotto in questo scenario.

Il candidato offline `p4-181e06c83f3661f0` è disponibile in
`firmware/ui-prototype/browser-ux-delivery-01/payload.tar.gz` (316831190 byte,
SHA-256 `4d584e86e28b8d772a213b0bfbdaf73e5a15afa74a92b7a9b1f4eaf5a3d79e48`).
Il gate `browser-ux-r07-01` comprende 97/97 test host, due build ARM
riproducibili, QEMU e R06. Dieci cicli con consenso, collegamento video
e sorgente locale hanno prodotto PCM dal player ARM e venti ritorni alla
pagina. Il simulatore LVGL ha verificato dieci aperture con cinque arresti
forzati del worker e rilascio di audio e display simulati.
Il player usa il connettore LVDS connesso e il profilo locale YUYV/ALSA
descritto sotto. Il rollback manuale del pacchetto richiama in RAM il
percorso registrato `/bundles/p4-e49c0872ee18733a/boot`. Sulla radio, dopo
il POR e l'avvio da quel percorso, lo staging su p10 ha restituito
`V1_STAGED` e codice 0. Kernel, DTB, initramfs, runtime e app sono stati
riletti dallo slot finale. Prima del riavvio p4 e p10 erano RO e il kernel
aveva `tainted=0`. La console ha registrato `Reboot failed -- System halted`.
Dopo il secondo POR, U-Boot ha mostrato il percorso R07 salvato ed è stato
selezionato temporaneamente lo slot candidato. Verificati app root
`/persist/bundles/p4-181e06c83f3661f0/app`, montaggio del runtime,
avvio di Chromium, indirizzo Wi-Fi e sincronizzazione dell'ora dopo il POR.
Cattura in `firmware/evidence/serial/browser-ux-live-01/`. Restano aperti
YouTube pubblico per 30 minuti e il successivo ascolto radio. Nel primo
tentativo il worker è uscito con codice 1 e `protocol_failed=1` prima che
il monitor rilevasse mpv. Nel secondo, il framebuffer 1024x600 mostrava
la Home di YouTube con segnaposto grigi e l'avviso «Pagina lenta». In
quell'intervallo il cgroup Browser ha raggiunto 272461824 byte con limite
805306368 byte e contatori OOM a zero.

**YouTube pubblico, prova del 22 novembre 2026.** La cattura COM8
`firmware/evidence/serial/browser-ux-live-01/readable.log` distingue
due guasti sul percorso Home → consenso → elenco video.

1. Nel tentativo con supervisore PID 4180, dopo «Pagina occupata» il
   controllo `Browser.getVersion` è scaduto a 2099 ms. Il bridge ha chiuso
   la sessione mentre Chromium era ancora vivo. La prima correzione in RAM
   elimina quel controllo dopo un timeout e consegna il tocco alla pagina
   anche se scade la lettura del collegamento sotto il dito.
2. Con la prima correzione Chromium è terminato prima della chiusura del
   bridge. La ripetizione con supervisore PID 7146 ha registrato
   `BROWSER_FATAL_SITE service_worker_registration.cc:114`, segnale 6
   (SIGABRT) e chiusura della pipe. Nel sorgente browser ARM corrispondente
   la riga controlla la transizione di stato di una registrazione.
3. Il bridge di prova fa fallire la richiesta JavaScript di registrazione
   del service worker sugli host YouTube e consenso indicati nel codice.
   Il bridge verificato sulla radio ha SHA-256
   `ed9d8a2dbc1dc42a73fb925dd2b69ea2515a971211e1b9b200ae75ec253f223c`.
   Questa variante è stata applicata in RAM sopra il candidato. Al riavvio
   torna il bridge del pacchetto originale.

Con questa variante l'utente ha superato il consenso, selezionato un video
musicale pubblico e osservato una riproduzione abbastanza fluida con audio
in sincrono. La seriale mostra Chromium e mpv (PID 24940) insieme, con il
player campionato da 19018,46 ad almeno 19270,53 s di uptime. L'intervallo
di 4 min 12 s misura la presenza del processo. Il giudizio su fluidità e
sincronia proviene dall'ascolto e dalla visione sul pannello.

La navigazione fino al video resta lenta. In un tentativo precedente sullo
stesso hardware, Navigation Timing riporta circa 6 s per scaricare il
documento e altri 119 s fino a DOM interattivo. Per la prossima prova
misurare separatamente consenso → primo elenco utilizzabile e selezione →
primo fotogramma con audio. Restano da verificare 30 minuti di riproduzione,
Stop/Indietro, rilascio delle risorse e nuovo ascolto radio.

Il bridge aggiorna la vista LVGL in risposta agli eventi di Chromium. Nel
benchmark host su una pagina da 500 righe, in cinque esecuzioni, il p95
dal tocco alla ricezione del JPEG scende da 47,2 a 37,4 ms. Il primo
fotogramma passa da 53,4 a 44,4 ms. La misura termina alla ricezione del
JPEG sul PC. La latenza fino al pannello e il caricamento di YouTube sulla
radio richiedono una misura live. Etnaviv resta un profilo diagnostico.

Il candidato `p4-82761dd72355ec60` ha superato R07 (97/97 test host).
La traccia `firmware/evidence/serial/youtube-timing-confirm/readable.log`
registra la verifica dei file su p10, la selezione temporanea in U-Boot
e l'avvio di Linux. Il percorso permanente resta `p4-e49c0872ee18733a`.
Il collaudo completo comprende apertura da touch, selezione di un video
online, riproduzione in sincrono, Stop e ritorno al Browser.

### Candidato Browser con player diretto, verifiche su PC

Il bundle `p4-5aa62e3c925dbaab` ha superato R07 con 97/97 test host,
due build ARM identiche e R06 completo. Trasferito via Wi-Fi in RAM e
verificato sul target: 316827953 byte, SHA-256
`9812eed16e468af2587ef9130dd3fdaa44401654fd647bd70c4e0d8b78635514`.
Staging su p10 concluso con `V1_STAGED` e codice 0. Riletti i checksum
di kernel, DTB, initramfs, runtime e app. Boot salvato R07, p4/p10 RO e
`tainted=0` prima del tentativo di riavvio. La console ha riportato
`Reboot failed -- System halted`. Per la prova successiva occorre POR
con cattura COM8 e selezione temporanea del candidato. Il POR successivo
è stato acquisito: U-Boot ha mostrato il percorso R07 salvato e ha avviato
temporaneamente `p4-5aa62e3c925dbaab`. Runtime Browser montato,
app root del candidato confermato, `tainted=0`. Etnaviv ha identificato
GC880 e GC320, imx-drm ha esposto `card1-LVDS-1`. CODA960 ha caricato
il firmware 3.1.1 e registrato `coda-video-decoder` su `video7`.
Il probe del driver precede la verifica del suo uso durante il filmato.
Tracce in `firmware/evidence/serial/youtube-direct-{live-01,transfer-02,boot-01}/`.

Il DTB di riferimento espone il display LVDS, due core Vivante e la VPU
CODA960 del DualLite. Due compilazioni ARM separate con CODA ed Etnaviv
hanno prodotto la stessa zImage, SHA-256
`ba7a555d62dc913707b480b9445a2fb3ff75e3c32fcaa4518cb617b1ba9b963c`.
Il firmware VPU DualLite proviene dal filesystem originale 2018.

Dal PC il resolver Debian backports 2026.10.26 ha selezionato i flussi
133+251 del video pubblico `jNQXAC9IVRw`. La stessa risoluzione ha
funzionato con Python ARM emulato nel filesystem del player, UID 491.
Con quei flussi acquisiti sul PC, mpv ARM ha riprodotto offline il file
H.264/Opus a 240p di 19,028 s con uscite simulate. Una clip sintetica
separata ha prodotto 4,01 s di PCM stereo a 48 kHz nel FIFO ALSA.
Il resolver ha segnalato l'assenza di un runtime JavaScript supportato;
la copertura di altri video e formati resta da misurare.

Nel collaudo live avviato da seriale, mpv ha raggiunto EOF sul filmato di
19 s. Ha aperto il decoder CODA su video7, il display DRM (NV12, 320×240)
e il FIFO ALSA. L'utente conferma audio fluido, completo e della durata
attesa dagli speaker. Il video era visibile ma avanzava molto lentamente
e a scatti. Il contatore finale di mpv riportava tre frame scartati.
Nel campionamento via COM8 il descrittore DRM risulta aperto tra gli uptime
365,35 e 498,60 s (circa 133 s). Questo intervallo misura l'apertura del
dispositivo; manca il timestamp di presentazione di ciascun frame.
Confronto successivo sulla radio: copia locale degli stessi flussi,
H.264/Opus 320×240 a 15 fps, 19,028 s, SHA-256
`2c9c7b4ad3ee74f83a9fe849a07c0dd96025788706b283cf44ae6f6e8daf8585`.
Stesso mpv e FIFO ALSA, decoder forzato a `h264_v4l2m2m`, clip in RAM.
Con uscita null: EOF in 39,44 s, 285 buffer immagine restituiti da CODA
in 34,009 s tra primo e ultimo, un frame scartato secondo mpv.
Con uscita DRM: EOF in 130,14 s, 285 buffer in 123,928 s e 279 richieste
di page flip accettate in 123,960 s, quattro frame scartati secondo mpv.
I tempi di restituzione dei buffer includono l'attesa del consumatore.
La misura individua una penalità aggiuntiva nel percorso DRM; non isola
il costo di scaling, conversione, copia o sincronizzazione. Una ripetizione
interrotta durante il cambio di sessione Browser ha riportato un'asserzione
ALSA ed è esclusa dal confronto.
Ripetizione completa: null 38,65 s, DRM 125,65 s, 285 immagini CODA per
uscita. Su DRM, 281 flip accettati e 280 notifiche di completamento tra
1137,164 e 1256,591 s di uptime: circa 2,34 aggiornamenti/s contro i 15 fps
della sorgente. Entrambe le uscite a EOF, codici 0, kernel tainted=0.
Restano aperti selezione dal touch, fluidità video, ritorno alla pagina e cleanup.
Le prove successive sulla stessa clip hanno qualificato un profilo locale
per il candidato: decoder software H.264, DRM YUYV, swscale fast-bilinear
con zimg disabilitato, ALSA radio con buffer richiesto di 10000 microsecondi.
Sul pannello, due esecuzioni hanno prodotto 277 e 278 richieste DRM accettate
in 18,543 e 18,527 s. Le pause massime tra richieste erano 246 e 217 ms.
La terza ha confermato 276 notifiche di presentazione in 18,518 s, EOF,
sei frame scartati secondo mpv e kernel tainted=0. Il PCM diretto al FIFO
ha prodotto 284 richieste in 19,872 e 19,877 s con una pausa oltre 1,15 s
in entrambe. L'utente ha osservato video fluido con audio sincronizzato in
una prova senza identificativo. Il collaudo online del nuovo profilo resta
aperto. Traccia: `firmware/evidence/serial/youtube-timing-confirm/`.
La selezione persistente della radio e le prove live precedenti sono
descritte sotto.

## Ripresa live del 21 novembre 2026

### App-only osservabilita tuner installata e provata

Dopo backup corrente da p4/p10 RO, archivio host da 19.547.635 byte SHA
`435a8f7c293ee5c6a08b2c17e8339a062aa36ee9edaee416763e64ae93f17118`:
95/95 file confrontati con manifesto SHA del target. POR e `printenv`
registrati, boot salvato R07 confermato, nessun `saveenv`. Il tentativo
`reboot -f` a volumi RO, app ferma e `tainted=0` ha restituito
`Reboot failed -- System halted`; l'utente ha eseguito POR per tornare a
U-Boot. Questo non qualifica il riavvio software. Payload app-only
SHA `f2a7d68c7ec5569fbd30e5ff91c56b002e5a371db1dbf3b863c9ec050ea390e7`
trasferito via XMODEM e verificato in RAM, hash interni/API concordi.
Gestore in RAM: update riuscito, current `76f8c59d...`, previous
`c5c717e2...`, p4/p10 RO e `tainted=0`; Home silenziosa confermata.
Con antenna estesa, scansione DAB terminata in 44,4 s con 130 campioni
sempre zero, tre totali DB zero ed enumerazione zero confermata dalla UI.
Traccia `DAB_TRACE_RESULT saved=1 events=2207 dropped=0`, acquisizione e
rilascio tuner confermati. Archivio log/tracce SHA
`1934285918732f2eae5762c88a8a4408998583e14deb4a76b8c6658ec7b5dac7`.
Ritorno FM 98,7 MHz udibile dagli speaker e Stop confermati dall'utente;
traccia player `157` eventi, `dropped=0`, esportata (SHA archivio
`a359eea355f0a57600780399972e4fed753a0b721edc614df7e161f2ac501afd`).
Nessuna qualifica di ricezione/audio DAB; candidato integrato L01-L04 non
installato. Evidenza `firmware/evidence/serial/feature-live-20261121-01/`.

Avvio normale da POR sulla nuova unita, seriale COM8 catturata prima
dell'accensione. CID, p10/p4 (start, size e UUID) e layout
`radio4g-u28a-v2-2gib` concordi; boot R07 salvato, app current
`c5c717e2...` verificata per SHA, previous `d7e47784...`, p4/p10 RO e
`tainted=0`. Il candidato L01-L04 `p4-fac40b728d90e0a2` non e installato.
Il dossier offline lo marca `deployable=false`: il recupero completo e il
preflight dedicato restano richiesti prima dello staging integrato. In questo
primo avvio nessun trasferimento, saveenv o cambio boot fu eseguito. CD si
ferma prima del TOC con status 2
([modulo ottico](optical.md#ricorrenza-live-del-21-novembre-2026)). Browser:
primo avvio con Wi-Fi poi disconnesso esce `protocol_failed=1`; dopo
riconnessione, secondo avvio apre la Home in circa 15 s; `example.org`
e Back riusciti, `BROWSER_EXIT exit=0 expected=1` e cleanup Web sicuro.
Terza prova dopo riavvio della sola app con `RADIO_BROWSER_DIAGNOSTICS=1`:
Wi-Fi connesso, pagina leggera caricata, frame presentati e Back regolare
(`exit=0 expected=1`). L'app e poi ripartita in modalita normale, RO e
`tainted=0`. Il primo crash non e attribuito con certezza alla rete;
YouTube non qualificato.
Con antenna estesa, DAB AutoSearch `0..40` completa in 37,3 s con DB totale
0 ed enumerazione 0, confermati dalla UI; p4/p10 RO e `tainted=0` dopo la
prova. Ricezione/audio e causa dello zero restano aperte.
Traccia: `firmware/evidence/serial/feature-live-20261121-01/`.

Per lo stato operativo: [consegna L01-L04](#blocco-l01-l04-preparazione-offline-e-protocollo-live),
[identita installata](#orientamento-e-identita-corrente) e
[aggiornamento/arresto](#aggiornamento-e-arresto).
Le versioni precedenti sono schede sintetiche: cambiamento, esito e riferimento
alle evidenze. Hash abbreviati servono alla riconducibilita, non alla verifica
di un artefatto; per questa usare i manifesti completi della relativa consegna.

## Blocco L01-L04: preparazione offline e protocollo live

Consegna offline verificata il 6 novembre 2026, poi staged e avviata
temporaneamente il 21 novembre. Contratti e
strumenti sono in [system-contract](../../../tools/ram-test-6.18/system-contract/README.md).
Il candidato integrato `p4-fac40b728d90e0a2` supera R07/R06, contratti mirati
e verifica della consegna. La qualifica hardware e il freeze L04 restano aperti.
La selezione persistente R07 e l'app-only di osservabilita restano conservate.

Artefatti in WSL sotto `$RADIONOVELLI_BUILD_ROOT/firmware/ui-prototype/`:
`l01-l04-delivery-20261106-01/bundle-a` (consegna), `bundle-b` (seconda
confezione identica), `review-02/report.json` (riesame per requisito e staging).
Gate completi: `l01-l04-r07-20261106-04/report.json` e
`l01-l04-contracts-20261106-14/report.json`, entrambi PASS.

| Artefatto | SHA-256 |
| --- | --- |
| App ARM | `8de1966bf6f0ece1696a595fedb0bed8c0d4a2c1059e062256685d5119306ed1` |
| Initramfs | `411e4c9593adeb341f2386b946b77b68ac6f8ec53cfb1439271294d64f12baba` |
| `payload.tar.gz`, 73620696 byte | `581c387973919b00b2d6bcb671d4e8fe80e8b4b63f42513c5c3f4790f8a42f41` |

97/97 test host; doppia build ARM, ARM/QEMU, ASan/UBSan, R06 e transazioni
PASS. Diagnostica UI 1024x600 controllata anche visivamente. Kernel/DTB e
correttivi Camera della baseline `p4-6588a40f203526c6` conservati; delta
initramfs limitato ad app, helper LTE, sonda e identita boot. Sorgenti,
toolchain, inventari runtime, manifesti separati, compatibilita dati,
rescue verificato per hash/CRC e protocollo di risultati sono nel pacchetto.
Il predecessore installato e distinto dalla baseline di costruzione.
Il runtime Browser e riusato solo dopo verifica dell'hash previsto.

Il riesame offline non chiude poweroff elettrico, calibrazione/soglie,
retention RTC, ripetizione Camera sul secondo boot, PCM T4B, LTE reale,
rollback live o il file microSD `item=3` non identificato. Sink, oltre VGA,
DVD e YouTube hanno inventario/sonde, non implementazione completa.
`preservation.json` resta conservativo (`deployable=false`); il successivo
staging e avvio temporaneo autorizzati non equivalgono a promozione.
I documenti aggiornati dopo il packaging descrivono l'esito; lo snapshot
immutabile nel pacchetto conserva la documentazione precedente ai risultati.

La campagna live usa un candidato identificato per hash; ogni risultato
riporta requisito, unita, boot, app, strumenti, evidenze e PASS/FAIL/BLOCKED/
NON CONCLUSIVO. Un FAIL non diventa PASS tramite una prova indipendente.

### Esito live L01-L04 del 21 novembre 2026

Boot temporaneo sul nuovo slot, Home silenziosa, p4/p10 RO e `tainted=0`.
L01: standby/wake applicativo riuscito, ma backlight visibile a readback
zero; INA226 3,280/4,995 V non calibrati, gauge 0x64 su I2C2 con tensione
raw zero non interpretata. Power lungo ha completato cleanup, sync e
umount prima di `System halted`; spegnimento elettrico non dimostrato.
L02: RTC power-loss e HTTPS non attendibile segnalati; cinque scatti Camera
e WAV Microfono udibile dopo FM/Stop sul primo boot. Retention e secondo boot
Camera non provati. L03: **FAIL del bundle** nel readback GPIO di
`cellular-control` per nomi troncati da debugfs. Fix sorgente e ELF ARM
solo RAM: identita Telit, sei ttyACM/wwan0 e off ordinario riusciti. SIM,
registrazione, PPP e Internet **BLOCKED**: manca l'adattatore SIM corretto;
nessun PIN/APN usato. Il fix ha gate offline mirato PASS e richiede un
nuovo bundle prima di qualificare L03. L04: manifesti e sonde di capacita
verificati; DVD e Camera oltre VGA non qualificati, freeze aperto.
Regressioni collaterali: Browser primo avvio `protocol_failed=1` dopo circa
20 s, secondo `example.org`/Back riuscito con cleanup; CD prima inserzione
espulsa prima del TOC, seconda con TOC 14, audio e Stop riusciti; DAB ancora
zero servizi con cleanup sicuro. Cattura COM8 in
`firmware/evidence/serial/l01-l04-boot-20261121-01/`. Al termine,
arresto sicuro e nessun secondo POR; boot salvato R07 invariato.

1. **Preflight:** cattura seriale prima dell'accensione, printenv integrale,
   CID/layout/UUID/mount e inventario current/previous effettivi. Verificare
   backup esterno di foto/WAV/preferenze/reti/bond/cataloghi, spazio e rescue
   RAM indipendente da p10. Hash del riferimento current diverso da quello
   osservato blocca lo staging: ricostruire il dossier, non bypassare il check.
2. **Staging e baseline:** nuovo slot, verifica hash e ritorno RO; boot
   temporaneo senza saveenv. Registrare kernel/config/DTB/app/helper/runtime;
   Home silenziosa, input/display, FM golden udibile e Stop, nessun taint.
   Vecchio boot e slot restano recuperabili; nessuna modifica partizioni.
3. **L01:** identificare bus/indirizzi prima della sonda energetica. Acquisire
   raw/config e riferimento strumentale sulle rail corrette, nei diversi
   stati di carico. Determinare sense resistor e segno prima di usare corrente.
   Non caricare calibrazioni o soglie presunte. Verificare livelli backlight,
   primo touch consumato, standby/wake senza autoplay, cleanup e halt.
   Poweroff richiede rail realmente spente; backlight zero richiede luce
   realmente assente. Se manca un meccanismo documentato, BLOCKED, senza
   tentativi di scrittura PMIC. Nessuna scarica distruttiva per testare soglie.
4. **L02:** acquisire RTC/flag/Linux prima di set/NTP; dopo arresto e reale
   spegnimento confrontare con riferimento temporale esterno. Rimozione del
   cavo a radio accesa a batteria non vale. Camera: cinque preview/scatto/
   uscita/rientro su ciascuno di due boot, file/hash e RO; separatamente Stop
   e shutdown mentre acquisizione e writer sono osservati pendenti. Conservare
   primo errore CSI/SCCB/PM, nessun rebind ripetuto. Microfono dopo FM e,
   soltanto se disponibile un servizio fresco, dopo DAB: WAV, bias e cleanup
   senza correzioni manuali. CD verso Bluetooth con speaker silenziati, Stop
   e rilascio; sonde Camera/DVD registrano solo capacita dichiarate. PCM T4B
   richiede segnale riconoscibile prima di qualsiasi promessa FM/DAB->BT.
5. **L03:** SIM predisposta a radio disalimentata; PWRMON e USB prima di AT,
   identita firmware e mappa porte prima di PIN/APN; registrazione prima di
   PPP. Verificare separatamente bearer/IP/route unica/DNS risolto/HTTP su
   LTE. Provare cancel nelle fasi osservabili, perdita/ripresa e spegnimento
   normale con PWRMON/USB coerenti; ritorno Wi-Fi e regressione audio.
   Niente cambio composizione USB/NV, PIN ripetuti o HW_SHUTDOWN automatico.
6. **Integrazione e recupero:** shutdown con Bluetooth reconnect, Camera e
   Microfono pendenti, ciascuno realmente osservato; rilascio prima di sync/
   umount. Rilettura dati dopo riavvio. Rollback completo a baseline compatibile
   esplicitamente verificata, boot/app funzionanti e inventari dati concordi;
   app-only rollback non basta. Provare rescue indipendente da p10 secondo
   procedura dedicata senza mount/scritture eMMC. Tornare al candidato solo
   se il recupero e lo stato sono sicuri; promozione persistente separata.
7. **Verdetto:** L04 richiede L01-L03 qualificati, recupero verificato e
   decisione esplicita sui limiti di prodotto. Evidenze offline, probe,
   ascolti e misure restano separati. Un ostacolo fisico puo richiedere un
   successore e un nuovo collaudo; nessuna chiusura garantita al primo giro.

Stop su identita/layout/hash discordanti, backup assente, perdita dati,
taint, GPIO insicuri o rilascio incerto. Esportare log volatili prima di
spegnere; niente force/lazy umount o POR durante writer/sync. I test
indipendenti proseguono soltanto dopo cleanup sicuro. Il caso microSD
storico item=3 e la ricezione DAB restano limiti espliciti, senza attribuzioni
al decoder o alla RF basate sul solo errore.


## Bundle app-only osservabilita tuner del 5 novembre 2026, solo offline

App `76f8c59dd97d73a2592eb7e25e0fca9ac9bb7f0cd69d0b529bd49acb1b50312b`,
**non installata al 5 novembre**: aggiunge tracce scanner/player FM-DAB, GPIO, UART,
risposte, ownership e contatori Searching. Startup/golden invariati, nessun
ClearDB o nuova qualifica RF/audio; L01-L04 ne conserva l'osservabilita.

R07/R06 PASS offline: 93/93 host, ARM/QEMU, sanitizer, riproducibilita e
handoff 12/12. Misure DAB con console/tracce su tmpfs, poi copiate nel
dossier: budget invariati, tentativi precedenti conservati.
Payload SHA `f2a7d68c7ec5569fbd30e5ff91c56b002e5a371db1dbf3b863c9ec050ea390e7`.
Artefatti storici fuori Git in
`firmware/ui-prototype/r07-tuner-observability-20261105-01-delivery/`:
`app-update.tar.gz`, `SHA256SUMS`, `report.json` e `LIVE-PLAN.txt`.

Tracce `/run` volatili: ultimo scanner e otto sessioni scanner/player,
da esportare prima di rotazione/halt con `saved=1,dropped=0`. Discriminante:
Searching, totali finali ed enumerazione correlati alle epoche UART/GPIO.
Current attesa `c5c717e2...`, previous `d7e47784...`, da riconfermare live.

## Aggiornamento app-only DAB del 4 novembre 2026

App-only **installata e provata live**, sistema/boot R07 invariati.
Completa isolamento sessioni tuner, timeout senza falso Cancel e guard
ClearDB. Collisioni/ACK tardivi riprodotti su PTY non dimostrano la causa
del DB zero live.

| Artefatto | SHA-256 |
| --- | --- |
| App current | `c5c717e29e030fd55d0072ac1404888b6a6b0371add12097634d17634d4a0e36` |
| App previous R07 | `d7e47784b0c2234c7763e105a22523deebb06dd6e74f01697184c36030a6f338` |
| Payload app-only | `941d155cc912d472b97d6933455bb863606e2a2958a81e6a7c96c3b5dc5364ce` |
| Kernel salvato | `fd190c302155314b4bc0bd10fca71d27578adbbce4653c1abd8032b92999104a` |
| Initramfs salvato | `554b19325e841dfdcb031e45d147ed644ab1cfcb04d6e8ad1d8b918cf2a04bd4` |
| DTB salvato | `a14368d05a50c91bac13af73a2b6962812b9aea29dbf5bed59e91b6f6764af78` |

Gate `r07-dab-app-20261104-01` PASS: 89/89 host, R06, otto ARM/QEMU,
sanitizer, transazioni e doppia build/payload. Profilo `proposed-2gib`;
precedente ELF `8807c065...` con `legacy-350m` non adatto all'unita.
Artefatti storici fuori Git in
`firmware/ui-prototype/r07-dab-app-20261104-01-delivery/`:
`README.txt`, `report.json` e `verification.json`.

Preflight e trasferimento verificati, COM8 prima del POR, antenna estesa
confermata. Scan 0..40 in 43,7 s e rilettura senza RF: zero servizi,
cleanup sicuro. Cancel durante Searching e ritorno FM udibile/Stop riusciti;
messaggio UI ambiguo dopo Cancel. Senza servizi freschi, Play/ascolto DAB
non eseguiti: ricezione e causa del DB zero restano aperte.

Cattura/backup `firmware/evidence/serial/r07-dab-app-live-20261104-01/`.
Base e delta ricostruiscono 83/83 file finali; archivio finale
`r07-dab-final-evidence.tar.gz`, SHA
`80f6208b05016dff10018e5d46acaa1477e000cf7b3c92eae4ccf81c113a5e03`.
Solo cache DAB/preferenze previste mutate. App stop, volumi smontati,
`tainted=0`, halt; nessun saveenv o rollback. Boot
`/bundles/p4-e49c0872ee18733a/boot` distinto dall'app root
`/persist/bundles/p4-3f959fb2970a4564/app`.
[Indagini precedenti](dab.md#fault-del-worker-e-riesame-dei-test-solo-offline):
nessuna prova sintetica qualifica RF. Il successivo incarico L01-L04 supera
il precedente limite alle sole indagini DAB offline.

## Orientamento e identita corrente

Per funzioni e limiti usare la [matrice periferiche](../peripheral-status.md);
per priorita e criteri di chiusura la [roadmap](../prototype-roadmap.md).
Qui restano identita, prove per candidato e procedure di aggiornamento/recupero.

| Elemento | Ultimo stato documentato sulla nuova unita |
| --- | --- |
| eMMC | CID `150100384753443452137d1358903400` |
| p10 | start `3272704`, `4194304` settori (2 GiB); UUID `0d52e73e-cf1f-43d0-a574-ae29aab6fb90` |
| p4 | start `7475200`, `7405568` settori (3616 MiB); UUID `436b6660-170a-4ad0-b345-cf950b83b59f` |
| Layout | `radio4g-u28a-v2-2gib`; p4/p10 RO a riposo |
| Boot persistente | R07 invariato; app current `76f8c59dd97d73a2592eb7e25e0fca9ac9bb7f0cd69d0b529bd49acb1b50312b`, previous `c5c717e29e030fd55d0072ac1404888b6a6b0371add12097634d17634d4a0e36`; R07 `d7e47784...` conservata come release storica |
| Candidato temporaneo del 4 novembre | `p4-6588a40f203526c6`; app `91a32e5027dd8ef10a757d0cdf54590c5cb368a8fb227f5cbec51bf15cbf73e5` |
| Recupero | RAM indipendente da p10; p6 non contiene il rescue della vecchia radio. Rollback completo a scroll7 non eseguito, compatibilita da verificare |
| Candidato L01-L04, 21 novembre | `p4-fac40b728d90e0a2` in nuovo slot p10; app `8de1966bf6f0ece1696a595fedb0bed8c0d4a2c1059e062256685d5119306ed1`, rollback app `76f8c59d...`. Staging e avvio temporaneo riusciti; selezione persistente R07 invariata |
| Stato finale 21 novembre | `V1_STAGED`, boot temporaneo del nuovo slot, Home silenziosa e collaudo mirato; Power lungo con cleanup/sync/umount, poi `System halted`. Nessun secondo POR o promozione. Catture `firmware/evidence/serial/l01-l04-live-20261121-01/` e `l01-l04-boot-20261121-01/` |

Il percorso U-Boot salvato `/bundles/p4-e49c0872ee18733a/boot` non identifica
da solo il contenuto: usare hash e manifesti. Le geometrie e i piani delle
sezioni storiche valgono alla data indicata, non autorizzano nuove scritture.

Il payload L01-L04 ribasato sull'app corrente (`ce06f02b8ac11005a68e0ee66db3c6725525863ffd12f428b93d22c5474fd2c5`, 73.626.881 byte) ha superato la verifica offline dei due bundle riproducibili e i checksum sulla radio dopo trasferimento seriale. Lo staging ha verificato CID, geometria, UUID, RO, riferimenti di recupero, app di partenza e runtime Browser; hash dello slot finale corretti e `V1_STAGED` con codice 0. Il percorso U-Boot salvato resta R07; nessun `saveenv`. Dopo POR il boot temporaneo ha caricato il nuovo initramfs (SHA `411e4c9593adeb341f2386b946b77b68ac6f8ec53cfb1439271294d64f12baba`) e l'app con SHA `8de1966bf6f0ece1696a595fedb0bed8c0d4a2c1059e062256685d5119306ed1`. RTC ha segnalato perdita di alimentazione/ora invalida; il driver Wi-Fi ha caricato il firmware nonostante l'assenza di `wl1271-nvs.bin`. Le funzioni L01-L04 e il rollback completo richiedono ancora prove live.

- [Ultimo collaudo live](#esito-live-l01-l04-del-21-novembre-2026).
- [Aggiornamento app e arresto](#aggiornamento-e-arresto).
- [Resize eseguito e recupero](#spazio-p10-e-gestore-delle-release-preparazione-offline).
- [Baseline scroll7](#youtube6-con-barra-laterale-scroll7-offline).
- [Vecchia unita: recupero non trasferibile](#radio-precedente-baseline-u26u28a-e-collaudo-v15).

<a id="audit-dab-offline-del-4-novembre-2026"></a>
Audit DAB offline: 89/89 host, 61 risultati R06 senza failure, ARM/QEMU,
sanitizer, confini, fault transazionali e riproducibilita PASS; TSan limitato
da WSL, non contato PASS. Due ELF identici al candidato, replay di 4.291
risposte e diagnostica r9 ricompilata identica. Questi risultati non provano
ricezione. [Analisi e limiti](dab.md). Artefatti storici fuori Git in
`firmware/ui-prototype/r07-dab-audit-20261104-01-delivery/`:
`gate/report.json`, `gate/r06/report.json` e `README.txt` (dossier non installabile).
Quel gate precede la patch di isolamento corrente; nessun nuovo bundle
installabile deriva da questa indagine.

## Collaudo live del 4 novembre 2026: candidato p4-6588a40f203526c6

Staging verificato e boot **temporanei**, preflight/backup/rescue concordi.
Payload SHA `9f1d694147c698a66d9a198cea980fb46bc64fb965f5c128f5ab7a982e90f148`;
catture `firmware/evidence/serial/r07-pending-live-20261104-01-*`.

- **Bluetooth PASS mirato:** shutdown durante reconnect realmente pendente,
  helper raccolto prima degli umount, bond conservati.
- **Microfono PASS mirato:** cancel senza WAV promosso; writer osservato in
  phase 4 allo shutdown, poi commit/sync/RO/reaping. Dopo POR quattro WAV
  validi, record 4 riaperto e udibile; 14 foto senza corrotti.
- **DAB:** antenna estesa, scan 0..40 in 36,4 s, DB zero; Cancel e shutdown
  durante Searching sicuri, nessun ClearDB. Prime prove con antenna ritratta
  non discriminano RF; niente servizio/audio qualificato o ricevitore di confronto.

Ritorno al boot R07 salvato/app `d7e47784...`; inventario finale 83 file.
Backup iniziale 77 file SHA `eb99d34d10cb245ee223e11ad0a72ca95eff21b05e0e814758ab81ab9367a778`
e delta SHA `f3d555f332261e4de0d7af2918972c038636de95b7bb5f3994da0830b7d32342`
verificati. Vecchio reconnect R07 trattiene p10: shutdown rifiutato finche
terminato, poi smontaggi/halt e `tainted=0`. Nessuna promozione persistente
o prova di interruzione alimentazione durante commit.

## Funzioni e limiti

La [matrice periferiche](../peripheral-status.md) mantiene lo stato corrente
senza duplicare qui una seconda tabella. R01-R07 sono chiuse offline;
la qualifica integrata live residua e assegnata alle milestone L/F della
roadmap. DAB resta non qualificata, con soli approfondimenti offline riaperti.
Camera ripetuta su due boot,
writer Microfono e shutdown Bluetooth pending hanno prove successive ai
fallimenti storici riportati sotto.

Il catalogo Web iniziale contiene 1617 voci Italia e 2 nella selezione Roma,
non esaustiva; nessun editor URL nella radio Web (il Browser ha la propria
barra). La coda musicale, l'editor Web, il multilingua e i temi restano
nella roadmap.

## Preferiti ed Equalizzatore

Il 3 dicembre 2026 la VPS ha offerto `favorites-eq-1` da `connected-14`
in rollout pilota 1% (coorte 0). ELF app-only da 9.370.048 byte, SHA-256
`4309d39bf67dcbab6492cbbba2d0e898a99f8ba1096e7cbfe13e65e0a22200d8`.
Verificati staging Django/PostgreSQL, firma Ed25519 e download HTTPS,
offerta alla coorte prevista ed esclusione delle altre versioni e coorti.
L’utente conferma l’installazione sulla radio e il funzionamento dei
preferiti. Segnala che la UI richiede una rifinitura.

R07 PASS con 105 test host, due build ARM e due payload identici, contratti
ARM/QEMU e 61 controlli R06. Gli input storici scroll7 e bridge sono stati
recuperati dal checkout Windows e verificati contro i rispettivi manifesti.
Report e archivio app-only in
`$RADIONOVELLI_BUILD_ROOT/firmware/ui-prototype/r07-radio-favorites-eq-final/`.

L'incremento app-only aggiunge una lista ordinabile di 32 preferiti per
scheda Radio. Si salva una stazione selezionata o quella in ascolto.
FM richiama la frequenza senza ricerca. DAB risolve l'impronta del servizio
sul database del tuner verificato per la sessione e ricontrolla l'identità
prima di Play. La cache DAB con impronta consente il salvataggio anche a
freddo. La lista diagnostica storica con soli indici è consultabile.
Web risolve l'ID nel catalogo presente sulla radio e usa l'URL corrente.
Un ID assente mantiene la voce indisponibile fino al suo ritorno. La
Directory online ha un percorso separato.

**Impostazioni → Equalizzatore** modifica le curve e salva fino a 12 preset
con nome, ciascuno con le cinque bande di speaker, cuffie cablate e
Bluetooth. Il richiamo mantiene uscita e volume e applica le curve secondo
il [percorso PCM e analogico esistente](audio.md#equalizzazione-statica-dellapp).
**Uscite audio** gestisce l'instradamento.

I file `favorites.v1` ed `eq-presets.v1` risiedono in
`/persist/radio4g-data/v1`. Riutilizzano la transazione p10 delle preferenze,
con copia `.previous` e conferma dopo la rimonta in sola lettura. Una
lettura dalla copia precedente consente il richiamo e blocca le modifiche
fino al recupero del record. Il formato di `equalizer.v1` resta compatibile
con l'ELF precedente. Il ritorno all'app precedente conserva i nuovi file.

Il simulatore 1024×600 ha verificato navigazione, salvataggio senza Play,
richiamo FM e reazione all'indisponibilità DAB e Web. Il contratto ARM sotto
QEMU ha verificato riapertura, scritture tramite i formati legacy, errori
ENOSPC e di sincronizzazione. Restano da documentare sull’unità le prove
per singola sorgente, il richiamo dei preset EQ, la persistenza dopo
riavvio e il rollback. Per DAB serve un servizio ricevuto, identificato
e udibile.

## Matrice audio

La tabella conserva le evidenze precedenti a EQ2. Il 25 novembre 2026
l'utente ha confermato il collaudo delle quattro uscite. Il bundle
`outputs-eq2-20261125-02` ha superato R07 e i 101 test host. Il trasferimento
LAN e l'installazione della sola app sono stati verificati con SHA-256.
Nello slot `p4-bb4720d565220646`, il gestore ha selezionato come `current`
l'eseguibile `4244b133cec55307ab61999fbdda1da27f5ccd326bbb3bd5152afb621960048a`
e conservato la release `bc03aba1…` in `previous`. Il processo UI è stato
osservato in esecuzione dalla nuova release persistente, con p10 in sola
lettura e `tainted=0`. Il boot a freddo di EQ2 resta da osservare.
[Instradamento EQ2](audio.md#equalizzazione-statica-dellapp)

| Sorgente | Speaker interni | Speaker esterni / cuffie cablate | Bluetooth |
| --- | --- | --- | --- |
| FM | UI verificata | Endpoint esterni provati; T4B in cuffia udibile, integrazione UI non qualificata | Bloccata fino a PCM T4B riconoscibile |
| DAB | Radio1 storica su altra unita/condizione RF; nuova unita DB=0 | Non qualificata dalla UI | Non qualificata |
| Web | Verificato | Coppie non abilitate | Beats Fit Pro, anche collegamento durante Play |
| CD | Verificato | Coppie non abilitate | Beats Fit Pro, link prima di Play; switch durante Play aperto |
| microSD WAV/MP3 | WAV e un MP3 di 30 s udibili sulla nuova radio scroll7 | Non abilitate | Non abilitata |
| Browser | Implementato offline, non ascoltato sulla nuova radio | Non abilitate | Selezione e cleanup offline; ascolto/reconnect live aperti |

Prima di EQ2 Web/CD danno priorita al Bluetooth connesso; perdita link senza fallback
automatico agli speaker. CD 44,1 kHz S16 stereo viene convertito a 48 kHz
A2DP. Presenza del PCM BlueALSA e ascolto sono prove distinte.

## Sistema persistente e recupero

### Successore Bluetooth, writer e DAB: consegna offline del 4 novembre 2026

`p4-6588a40f203526c6`, base Browser/MMC `p4-2437d4cf858088d6`:
quiescenza reconnect BT prima degli umount, fasi Microfono osservabili per
job/shutdown durante writer, attese DAB Ready/Sorting e log di transizione.
Kernel, DTB, Camera e runtime Browser conservati.

App SHA `91a32e5027dd8ef10a757d0cdf54590c5cb368a8fb227f5cbec51bf15cbf73e5`;
initramfs `66e39386b094fe5c65cf73c64319b921c9fef47e63ed932aa8e3e4aa7083ba51`.
PASS offline: 89/89 host, R06, otto ARM/QEMU, sanitizer, transazioni,
doppie build/payload e staging con fault; tentativi interrotti/OPEN esclusi.
Artefatti storici fuori Git in
`firmware/ui-prototype/r07-pending-20261104-01-delivery/`:
`bundle/README.txt`, `report.json` e `gate/report.json`.
Nessun live al confezionamento; [collaudo successivo](#collaudo-live-del-4-novembre-2026-candidato-p4-6588a40f203526c6).

### Correttivo Browser/MMC del 3 novembre 2026, offline

`p4-2437d4cf858088d6`, consegna
`firmware/ui-prototype/r07-browser-mmc-20261103-03-delivery/`.
Ripristina nel gestore canonico mount runtime, launcher idle e API Browser v2,
persi usando il template generico nel correttivo precedente; log spawn/exit
senza contenuti. CD distingue `CD_WAITING` e conserva power/fd nel not-ready;
monitor MMC esplicito, nessuna espulsione dedotta dal solo status 2.

Payload SHA `b3732d39a83caf49825d61c3e318e986cb866cdbcaff4e9f347b60cbc37d9e98`;
app `059d57fca1d76fe65f62a23476c569c3e69986a4ff1e75620516fd91bca18960`;
initramfs `91faea589a2b671c63359f54876d29a382144acf3ffeb9c6a41956e7008bd7bf`.
87/87 host, R06, ARM/QEMU, sanitizer, riproducibilita e gate sistema PASS;
Camera PM, kernel/DTB/runtime invariati dalla baseline corretta.

**Live del 3 novembre, boot temporanei senza saveenv:**

- Browser runtime RO corretto; Home/Back/Google/Wikipedia riusciti secondo
  l'utente. Due uscite iniziali, falso busy e YouTube lento restano F06;
  niente qualifica video o dieci cicli continui.
- CD: TOC 14, traccia 03 >=180 s continua, controlli/Eject riusciti.
  Monitor a disco assente 20/20 coerente; causa not-ready storico aperta.
- Camera: cinque cicli su ciascuno di due boot, record 5..14; al ritorno R07
  14 record senza corrotti, nessun errore CSI/PM osservato in quei cicli.
- Shutdown ordinario sicuro; reconnect BT pendente riproduce p10 busy fino
  a fine retry. Microfono/Arresta senza parziali, ma writer non dimostrato
  pendente: prova NON CONCLUSIVA.
- DAB RF/audio non qualificati, nessun ClearDB.

Catture `firmware/evidence/serial/r07-browser-mmc-live-20261103-*` e
`r07-browser-mmc-followup-20261103-*`, con manifesti. Backup iniziale
`r07-browser-mmc-live-20261103-02/data-backup.tar.gz` precede nuovi scatti:
non e il backup corrente. Ritorno R07/halt, nessuna promozione.
[Diagnosi CD](optical.md#diagnosi-offline-dopo-il-live-del-3-novembre-2026),
[piano storico](../../../tools/ram-test-6.18/corrective-r07/delivery.txt).

<details>
<summary>Collaudi e candidati R07: 24 ottobre - 3 novembre</summary>

Riferimento storico: risultati e procedure valgono per unita e candidato
indicati; i prossimi passi di allora non prevalgono sulla roadmap corrente.

### Bundle correttivo successivo al live del 29 ottobre, solo offline

`p4-7d80062f36a80506`,
`firmware/ui-prototype/r07-live-corrective-20261029-01-delivery/`:
polling CD senza power-cycle, ownership Runtime PM OV5640 per off duplicati/
start fallito, shutdown runtime Browser/loop e cwd del gestore. Causa SCCB
iniziale e ritenzione fisica CD ancora aperte.

App SHA `817316e35b8f3e18f4c88d020211d5323f2117619cbd15bb96603a4f23692bbc`;
initramfs `846729a5aa385d7898603c8e9285d74a7adf05297debe07e33ed25511d5d3a70`.
86/86 host, R06, ARM/QEMU, sanitizer e doppie build/payload PASS; fault
staging e callback PM (100 cicli, sei fault start, stop fallito) verificati.
Kernel/DTB invariati; Camera/shutdown richiedono sistema, non sola app.
Nuovo slot/boot temporaneo, R07/dati/rescue conservati. Il gestore confezionato
introduceva la regressione Browser diagnosticata il 3 novembre: il PASS
offline originario non la escludeva.

### Collaudo collettivo correttivo, 3 novembre 2026

Boot temporaneo `p4-7d80062f36a80506`, app CD buffer `62d79ae7...`;
R07 salvato, preflight concorde, RO e `tainted=0`.
**CD FAIL prima del TOC** (status 2/3), buffer non esercitato;
**Browser FAIL**, ritorno spontaneo a Impostazioni. Camera salva record 4;
DAB scan completa ma zero servizi/Play bloccato. Shutdown UI/umount/halt
PASS ordinario, non writer pendente o poweroff.

Catture `firmware/evidence/serial/r07-collective-live-20261103-01/`
e `r07-collective-live-20261103-01b/`. Nessuna promozione; difetti
Browser/MMC e ripetibilita Camera trattati nel successore sopra.

### App CD buffer live, 30 ottobre 2026

App `62d79ae771b9eac46926860d1fbc49773f4ede4fdb30da535d3cccd3f32305f0`,
`r07-cd-buffer-20261030-02-delivery`: lettura CD-DA fino a otto settori,
fallback a uno, buffer PCM 16 periodi e log tempi; route/gain invariati.
86/86 host, R07/R06, ARM/QEMU, sanitizer e riproducibilita PASS offline.

Installata solo nello slot correttivo temporaneo: Pioneer DVR-K06 Q609,
TOC 14, audio continuo tracce 01/08, Seek/Next/Pausa/Stop/Eject riusciti;
FM/shutdown sicuri. Traccia 03/180 s non ancora provata, Browser/Camera/DAB
non qualificati qui. Halt/POR riporta R07 `d7e47784...`, nessun saveenv.
Catture/hash: `firmware/evidence/serial/r07-cd-buffer-live-20261030-01{,b}/`.

### Follow-up DAB e Browser sul correttivo, 30 ottobre 2026

App `817316e3...`: due riletture DAB senza RF e reload confermano DB zero,
UI reattiva/Play bloccato: controllo/ownership PASS, RF/audio non provati.
Browser torna ripetutamente a Impostazioni anche con Wi-Fi: FAIL, causa
allora ignota. Shutdown rilascia runtime, smonta volumi e raggiunge halt
con GPIO sicuri e `tainted=0`.
Evidenza: `firmware/evidence/serial/r07-corrective-live-20261030-02/`.

### Correttivo R07 live, 30 ottobre 2026: rollback dopo FAIL CD

`p4-7d80062f36a80506` staged e avviato temporaneamente, manifesti/backup
verificati. CD riconosciuto/TOC 14, ma traccia 03 a tratti: **FAIL audio**,
Stop/cleanup sicuri. Camera non provata, DAB senza riferimento RF.
App stop/halt senza writer PASS limitato, non spegnimento elettrico.

Rollback R07 dopo halt/POR riuscito: current `d7e47784...`, previous
`f3bad9e7...`, RO/taint corretti; candidato conservato non selezionato.
Causa CD non attribuita a USB/PCM/drive, ne regressione provata rispetto al
diverso lettore RAM. Backup applicativo (non immagine integrale):
`firmware/evidence/serial/r07-corrective-live-20261029-01/data-backup.tar.gz`.
Evidenza `r07-corrective-live-20261030-boot/candidate-evidence-final.tar.gz`,
SHA `f48f42fae7df33ff666a8f2eefbaf06380c4765b5b00119f86538875449ae922`.

### Prototype 1 R07 live, 29 ottobre 2026

App-only `d7e47784...` installata su R07, sistema invariato;
cattura `firmware/evidence/serial/r07-prototype1-live-20261029/`.
PASS mirati: Home/input/standby, FM scan 50/Cancel senza commit parziale,
cache/reload, Wi-Fi/NTP/Web e Web->BT, SD nei file provati, Browser leggero/
Back, foto 2/3 e WAV. DAB zero servizi/RF bloccata; formati Web distinti
non attribuiti. **CD FAIL** prima del TOC; Camera dopo POR fallisce SCCB
`3503`/CSI con underflow PM. File SD zero-frame storico non identificato.

Stop sani entro 2 s. Shutdown bloccato da cwd p4 e loop Browser p10;
rilascio manuale runtime permette umount/halt. Rollback app `f3bad9e7...`
e ritorno `d7e47784...` riusciti; rollback sistema scroll7 non eseguito.
Difetti trattati dal correttivo sistema successivo, senza annullare i PASS mirati.

### R07 live e fix FM del 24 ottobre 2026

Installato R07 `p4-3f959fb2970a4564`, scroll7/ponte conservati, nessun
saveenv. Home/input riusciti; auto-scan senza cache trattiene il tuner.
Primo fix elimina auto-scan e ripristina FM, ma stop app resta incerto per
scanner mai avviato marcato non rilasciato. Lock incerto conservato, mai
trasformato in falsa ricevuta di cleanup.

Revisioni della stessa serie, tutte app-only; i payload completi dei gate
presumevano scroll7 e **non erano uno switch valido sul R07 installato**.

| Revisione / ELF abbreviato | Cambiamento ed esito |
| --- | --- |
| 24 ottobre `0d02ce40...` | Auto-scan disabilitato; FM/Stop UI riusciti, stop app RC1 dopo circa sei minuti. 84/84 host |
| 27 ottobre `3a986c40...` | Scanner mai avviato rilasciato, cache/RDS e tempi shutdown; R07 PASS offline, poi superata |
| Cache review `123cd79b...` | Lease FM, adattatore audio e recupero cache RO; R07 PASS offline, poi superata |
| Deep cache `e29e210b...` | Campioni RDS distinti e scan con NAK; gate PASS. Installata il 28: FM udibile, stop app circa 2 s confermato |
| UI scan `793476ed...` | Pulsante scan anche con servizio ora; live commit 62 stazioni, reload e cancel conservando il completo |
| RDS probe `f5ba82dd...` | Evidenzia timeout query 0x15 prima del polling PS |
| RDS priority `683b1484...` | PS anticipato; NAK PS e successivo timeout ancora presenti |
| Retry safe `f3bad9e7...` | Sospende 0x15 FM: gate PASS, nove PS NAK senza UART failure, FM/Stop e stop app circa 2 s. Cache 2/64 riletta, nomi RDS non qualificati |

ELF finale `f3bad9e78e5a90c6aff6e81300a14f9985142f48da2446b5931edfbf0b119c84`.
Gate intermedio OPEN per sorgenti modificati escluso dai PASS. Diagnostica
RAM DAB: DB/scan fresca zero, Stop ACK; TSV 57 voci non autentica il DB.
Nessuna causa RF dimostrata.

Report sotto `$RADIONOVELLI_BUILD_ROOT/firmware/ui-prototype/`:
`r07-live-20261024-01`, `r07-livefix-20261024-01`,
`r07-corrective-gate-20261027-01`, `r07-cache-review-gate-20261027-01`,
`r07-deep-cache-gate-20261027-02`, `r07-live-fm-scan-ui-fix-20261028-01`,
`r07-rds-poll-diag-20261028-01`, `r07-rds-retry-safe-20261028-02`.
[FM](fm.md) e [DAB](dab.md) conservano diagnosi e limiti per modulo.

### Candidato app-only Prototype 1 del 28 ottobre, solo offline

Chiuso offline il 29 con app `d7e47784...`: Stop cancella rescan accodati,
Cancel nei due rami Diagnostica, pthread fallito senza falsa ownership,
campioni RDS invalidi interrompono conferma. Progressi shutdown e gestore
RAM rilevano il figlio terminato senza attesa inutile di sei minuti,
mantenendo lock se cleanup incerto. DAB: doppia enumerazione/identita,
cache e Play verificato.

Gate `r07-prototype1-dab-20261029-01` PASS: 85/85 host, R06, sei ARM/QEMU,
sanitizer, transazioni e doppie build/payload. Consegna
`firmware/ui-prototype/r07-prototype1-dab-20261029-01-delivery/`;
app SHA `d7e47784b0c2234c7763e105a22523deebb06dd6e74f01697184c36030a6f338`,
archivio `7552b26be21467a47c40a4810cb311907fe4e6f6a02d1b36699033c7d1a5987d`.
Gestore solo RAM; payload completi del gate con predecessore scroll7,
non installabili sul R07 corrente. [Live successivo](#prototype-1-r07-live-29-ottobre-2026).

</details>

<details>
<summary>Contratti e gate R01-R07, consolidamento9 e triage8</summary>

Riferimento storico: risultati e procedure valgono per unita e candidato
indicati; i prossimi passi di allora non prevalgono sulla roadmap corrente.

### R07: revisione architetturale e candidata, chiusa solo offline

Completa separazione UI/coordinamento/adattatori: snapshot CD/SD senza mutex
esposti, pthread in platform, dipendenze transitive controllate. Teardown
Browser senza join UI, buffer conservati fino al rilascio; accettazione,
completamento, commit e cleanup distinti.

Gate `r07-gate-20261023-03` PASS: 84/84 host, R06 (56 risultati), quattro
ARM/QEMU, ASan/UBSan, manager 15/15, transazioni 16/16 e riproducibilita.
Due tentativi precedenti falliti conservati, TSan WSL non conclusivo.
Output sotto `$RADIONOVELLI_BUILD_ROOT/firmware/ui-prototype/`, con sorgenti
e toolchain. Candidata `p4-3f959fb2970a4564`, payload SHA
`548ef094a4d7e83634e9bc894aaacd3d8dda3d92b667ea720e68b632287aa336`.

Manifesto v2/layout 2 GiB/runtime esterno verificati, scroll7/ponte conservati.
Solo offline: niente prova ioctl target, durabilita o qualifica integrata;
v15 originale non e rollback compatibile presunto.

### R06: transizioni e diagnostica, completata solo offline

Matrice transizioni con PTY UART/scanner/player reali, 360 cambi player/
arbitro e ciclo host SD/Web/Microfono/Camera/Browser. Copre cancel/ACK tardivi,
perdita peer, decoder/servizi su fixture, Chromium host, reaping e cleanup
incerto. Diagnostica opzionale limitata a 1024 eventi, senza contenuti/segreti.

84/84 host, 37 contratti selezionati, quattro ARM/QEMU, doppie build/payload
e sanitizer PASS. Budget in `tools/prototype-ui/r06/budgets.json`:
simulatore senza scritture dirette, audit figli separato; log/fixture
harness non equivalgono a scritture persistenti dell'app. TSan WSL fallisce
prima dei test per mapping, non e PASS sui thread.
Riferimento: `tools/prototype-ui/r06/verify.py` e report R06 nei gate R07.
Nessuna nuova release o misura hardware; PC/fault sintetici non qualificano eMMC.

### R05: persistenza e release, chiusa solo offline

Separa pubblicazione/sync/ritorno RO; errori conservano lock e temporanei,
senza promozione/retry automatico. Record ignoti/corrotti preservati;
manifesto v2 verifica predecessore e dati compatibili con update/rollback.
`radio4g-recover` elimina solo temporanei nominati dopo identita/lock;
stage/switch fissano l'hash del manifesto.

81/81 host, manager 15/15, script 16/16, ARM/QEMU e doppia build/payload
PASS. Riferimenti: `tools/prototype-ui/persistent/releases/`, packager
`browser/package-triage8.py` e contratti persistenti. Manager host-only,
nessuna nuova candidata installabile o qualifica eMMC.

### R03: coordinamento e UI, chiusa solo offline

Coordinatore ID/generation, code limitate, Stop prioritario e snapshot per
valore; runtime Linux/simulatore comune. UI emette intenzioni, I/O/join nei
runner. Shutdown ordina servizi/audio/rete/Camera/storage/display; errori
negano conferma finale, ma consentono cleanup indipendenti. ACK Camera non
e commit, lease conservati se incerti; Home/wake senza autoplay.

74/74 host, ARM/QEMU, confini transitivi e 50 schermate 1024x600 verificati.
Riferimenti: `application/coordinator.[ch]`, `application/runtime.c`,
`platform/shutdown_runner.[ch]` sotto `tools/prototype-ui/`.
Nessuna release/misura target o Chromium reale in questo gate;
deadline sviluppate poi in R04.

### R04: lifecycle e arresto, chiusa solo offline

Lifecycle comune con fase/generation/deadline monotona, reaping, commit e
rilascio distinti. Timeout conserva lease/contesti, niente detach CD o
liberazione prematura; figli raccolti con waitpid. Storage/display bloccati
dopo rilascio incerto; `_Exit` non prova cleanup fisico.

Budget supervisore: servizi/Camera 60 s, audio 65 s, rete 150 s, storage 30 s;
partono quando la fase e eseguibile, non interrompono syscall kernel.
Camera puo completare indipendentemente, successo richiede tutte le fasi.
80/80 host, ARM/QEMU e 12 transazioni PASS; Chromium host crash/riapertura/
cleanup e simulatore Stop/standby/fault verificati.
Riferimenti app: `application/lifecycle.[ch]`, `platform/shutdown_runner.[ch]`.
Nessuna nuova release; ioctl trattenute e tempi target restano live.

### R02: proprieta delle risorse, chiusa offline

Arbitro `core/resources.[ch]`: token/generation, acquisizione atomica,
conflitti, priorita Stop e rilascio incerto. Player/scanner, Camera/Microfono,
rete e writer p4/p10 condividono i contratti; lettura distinta da scrittura.
Standby/shutdown sospendono acquisizioni, lock interprocesso conservati.
62/62 host, ARM/QEMU e 12 transazioni PASS, inclusi token tardivi e lease
trattenuti. `resources-contract` documenta i conflitti; nessun bundle/live.

### R01: contratti, confini e baseline offline

Fissa mappa UI/core/application/services/platform e baseline consolidamento9,
con scroll7 installata. Distingue accettazione/ascolto/commit/rilascio,
conflitti tuner/audio/storage e invarianti golden; guida separazioni R03/R07.

Gate 20 ottobre `firmware/ui-prototype/r01-20261020-a/` in WSL: 61/61 host,
12 transazioni, ARM/QEMU, bundle/identita/API/shell PASS. Due ARM identici a
consolidamento9 (`e2810039...`), payload finali c/d identici; cambia solo
lo snapshot strumenti/documenti, non i binari. `r01/verify.sh` e
`check-boundaries.py` conservano provenienza/confini. Nessuna qualifica live.

### Consolidamento9 offline

Successore triage8 reviewed, scroll7 invariata live. Corregge scanner fermo
su errore UART, Cancel che interrompe Stop, FM/CD avviati senza rilascio,
cache FIFO bloccante e writer preferenze nel loop UI. Sync fallito non
salta RO; cache parziale non sostituisce il completo. TSV DAB consultabile,
Play bloccato senza identita corrente.

Profili preservati: FM/DAB analogico T4B 2 e speaker raw 16/16; CD 44,1 kHz
gain 0,25 (BT 48 kHz), Web 48 kHz gain 0,5, SD 48 kHz gain 0,25,
Microfono 48 kHz gain 1. Nessuna equivalenza acustica/PCM T4B presunta.

Finale `p4-ddc9b18f10b98f34`,
`firmware/ui-prototype/v1-browser-r8-consolidation9-final-2gib-reviewed/`;
payload SHA `4a2ef5a170ad5f479e82de08a9464c90e164b0dda020b0d61929a7790dc270a5`.
60/60 host, 12 transazioni, ARM/QEMU e riproducibilita PASS;
strumenti `consolidation9-work/`, variante senza `final` superata.
Camera post-POR, SD item=3, DAB RF e Browser restavano aperti.

### Triage8: DAB, elenco FM e Browser dopo scroll7

Offline 20 ottobre: query totale DAB prima di Play (non prova identita),
Stop scanner immune a Cancel ripetuti, diagnostica Browser per distinguere
trasporto/coda/JPEG/CDP. NAK DAB e chiusura Browser restano senza causa live.

Cache FM/DAB separate con checksum/identita/generation/provenienza; solo
scan FM completa pubblica il record. Writer fuori UI, lock/spazio/fsync/
rename/RO, versioni ignote preservate. TSV legacy non autentica tuner;
enumerazione diversa da scan RF. Auto-scan senza cache ancora presente,
eliminata poi dal fix R07.

`p4-cc6bf0e2f9fe8b75`,
`firmware/ui-prototype/v1-browser-r8-triage8-cache-2gib-reviewed/`;
payload SHA `2fd00a59517c5c538d284bd262722ae2c03273f2898558bcf4e7d1cf06f31202`.
59/59 host, nove transazioni, ARM/QEMU/Browser host e riproducibilita PASS.
Evidenze `triage8-work/`, varianti non-reviewed intermedie;
kernel/DTB/runtime/Camera/Microfono invariati da scroll7, nessun nuovo live.

</details>

<details>
<summary>Identita iniziale della nuova unita e candidata R8</summary>

Riferimento storico: risultati e procedure valgono per unita e candidato
indicati; i prossimi passi di allora non prevalgono sulla roadmap corrente.

### Nuova radio in uso dal 15 ottobre 2026

Unita CID `150100384753443452137d1358903400`, distinta dalla precedente.
Profilo iniziale: p10 350 MiB (`3272704/716800`), p4 5314 MiB
(`3997696/10883072`), poi superato dal resize. UUID p4
`436b6660-170a-4ad0-b345-cf950b83b59f`; p6
`0f85c7ae-e514-440c-a0bf-983f48e7dd30` senza il vecchio rescue Linux.

V15 adattata installata in `p4-e49c0872ee18733a`; vecchio Ubuntu p10 rimosso
su scelta esplicita senza backup. U-Boot salvato per quel percorso/autoboot
verificato; nessun fallback p6 configurato, recupero RAM/seriale.
La patch UUID della sola UI lasciava Camera/Microfono con identita vecchia
nell'initramfs, probabile causa del rifiuto p4. Profilo comune nei tre binari
e prove scroll7 successive superano quel blocco: non ripetere patch parziali.

Catture `firmware/evidence/serial/2026-10-15-new-radio-p10-*`, artefatti
`firmware/ui-prototype/initial-v15-new-radio/`. Fine sessione: volumi
smontati, GPIO sicuri, `tainted=0`, halt. Profilo storico, non stato corrente.

### Candidata integrata v1 per la nuova radio

#### R8 browser confezionato offline

Introduce Chromium `headless_shell` 155.0.8059.84 ARM hard-float, runtime
Debian armhf separato, CDP pipe privata e display/touch posseduti da LVGL.
Sandbox UID/GID 490, userns/seccomp/no_new_privs, runtime squashfs RO,
profilo volatile, niente bypass TLS/download. Budget 768 MiB/256 task;
rendering software, nessuna GPU/VPU o fluidita video qualificata.
Dipendenze fissate in `tools/prototype-ui/browser/runtime-packages.json`.

Kernel aggiunge namespace/seccomp/cgroup/loop/squashfs preservando DTB/golden;
due build identiche, zImage `fd190c30...`, 55/55 host e isolamento/TLS/
cleanup PC PASS. QEMU --version non prova Browser ARM completo.

| Variante storica | Cambiamento / prova |
| --- | --- |
| R7 `p4-f18f3d3cd80c5b95` | Precedente candidata Wi-Fi conservata |
| R8 `p4-a32950a9df488be5` | Boot RAM/sandbox riusciti, helper loop fallisce mount: non installabile |
| Loopfix `p4-385cdb2d726bc5fa` | Chiude fd prima del mount e applica AUTOCLEAR dopo; mount/cleanup live riusciti, primo frame oltre timeout 10 s |
| Livefix2 `p4-2873f923b4491ea8` | Timeout avvio/pagina 30 s; HTTPS leggero/rete assente gestiti in RAM, confezione riproducibile; integrazione non ancora provata |

UI RAM: Google visibile ma login respinto; YouTube lento, timeout screenshot
poi uscita Chromium anche senza UI. Retry sperimentale non risolve: nessun
video qualificato, nessuna attribuzione OOM senza contatori finali.
Rallentare frame migliora il touch riferito, non dimostra sostenibilita.
Runtime originale SHA `7687a1f2906e2cd5d638703323d70b24db733d302b8ebb6a5a511d5bbf5d9f56`.

Artefatti `firmware/ui-prototype/v1-browser-r8{,-loopfix,-livefix2}/`;
catture `firmware/evidence/serial/r8-new-radio-live-20261017{,-fastserial}/`.
Sessione RAM senza eMMC montata/saveenv; cleanup completo e halt.
Tentativi precedenti a offline3/integrated/repair5, non candidati attuali.

</details>

<details>
<summary>Resize p10 eseguito: geometria, rescue, controlli e gestore release</summary>

Riferimento storico: risultati e procedure valgono per unita e candidato
indicati; i prossimi passi di allora non prevalgono sulla roadmap corrente.

### Spazio p10 e gestore delle release: preparazione offline

**Migrazione autorizzata ed eseguita il 19 ottobre**, dopo audit RO, copia
MBR/EBR e simulazioni su immagine/ext4. L'utente rinuncio allora alle copie
integrali esterne e accetto la perdita dei vecchi dati p4: decisione storica,
non autorizzazione futura. P10 cresciuta in loco, p4 ricreata; bootloader,
p6 e altre partizioni preservati e verificati per hash.

| Area | Prima: start / settori | Dopo: start / settori |
| --- | --- | --- |
| p3 estesa | `81920 / 3915776` | `81920 / 7393280` |
| p10 | `3272704 / 716800` (350 MiB) | `3272704 / 4194304` (2 GiB) |
| p4 | `3997696 / 10883072` | `7475200 / 7405568` (3616 MiB) |

Modificati solo LBA 0, 3264512, 3270656; UUID conservati, marker
`radio4g-u28a-v2-2gib`. Tabella prima/dopo in
`firmware/ui-prototype/release-layout-offline/table-2gib-v2/`, SHA rispettivi
`586d293650ec2b921626ec2caad5989f19b0e5b5a672292de7d89e8d64defcab` e
`e60fd89c9b45887cde9b0f8077bd6875b1157a6e597b450a7b8b96c72bfe9457`.
I comandi eseguiti restano nelle catture, non sono una procedura da ripetere.
L'inversa non garantisce shrink p10 in loco: puo richiedere ricreazione/
reinstallazione e non recupera dati senza backup.

Ponte compatibile `p4-497eb99b5e6c3249`,
`firmware/ui-prototype/storage-maintenance/bridge-bundle-v3/`, da v15 con
identita/geometria comuni UI/Camera/Microfono. Initramfs
`d895d03ce10fa781f97c87717088f4c76651c86185a3cc63bcd14337492ea91e`.
Staging/scambio boot atomico senza saveenv; due POR, RO, ext4 puliti e hash
dei file prova riletti. Il boot non qualifica foto/WAV; v15 originale
non e rollback sulla nuova geometria.

**Rescue indipendente da p10:**
`firmware/ui-prototype/storage-maintenance/ram-v15-ext4/`, e2fsprogs ARM
statiche. Provato anche dopo migrazione, senza UUID persistente/mount eMMC;
CRC kernel/initramfs/DTB `ffde9e30/ca8a42e6/aa56399d`, `tainted=0`,
ext4 controllati RO e halt. Nuova unita senza `bootcmd_rescue` o vecchi file p6.
Usare SHA/dimensioni/CRC dei manifesti prima del recupero; il POR successivo
torno al ponte.

Catture `firmware/evidence/serial/2026-10-19-resize-audit*`,
`2026-10-19-resize-uboot/`, `2026-10-19-resize-ram-recovery{,-fast,-460800}/`
e `2026-10-19-resize-bridge-boot-retry/`.

**Gestore release host, distinto dall'installazione:**
`tools/prototype-ui/persistent/releases/` usa oggetti per SHA, manifesti,
registro atomico, lock/fsync, compatibilita dati e rollback verificato.
Protegge attiva/precedente/candidata/pinned e almeno tre release; GC su piano
esplicito, nessuna promozione automatica. 14 test iniziali e import repair5
PASS su fixture; export `OFFLINE-NOT-BOOTABLE`, nessun cambio U-Boot.
Non dipendere dal Python Browser per recuperare il sistema.
2 GiB coprivano tre release piu ingresso/runtime/riserva; lo staging deve
comunque verificare spazio reale e preservare rollback.

</details>

<details>
<summary>Scroll7: baseline funzionante e prove sulla nuova unita</summary>

Riferimento storico: risultati e procedure valgono per unita e candidato
indicati; i prossimi passi di allora non prevalgono sulla roadmap corrente.

### YouTube6 con barra laterale: scroll7 offline

Scroll7 aggiunge scrollbar Chromium 48 px, drag/click con rilascio corretto,
mosse accorpate e restart screencast al resize tastiera, senza polling JS.
Originale `p4-e97ae35e89e71a16`, `firmware/ui-prototype/v1-browser-r8-scroll7/`:
57/57 host, Browser PC e riproducibilita PASS, non qualifica YouTube.

**Variante 2 GiB installata il 20 ottobre:** `p4-e26bcf787feff28d`,
`firmware/ui-prototype/v1-browser-r8-scroll7-2gib-reviewed/` (bozza non-reviewed
superata). Identita comune UI/Camera/Microfono, kernel/DTB/runtime conservati;
payload SHA `74f6d325f72e47f78cc6990db7939f50f01dd27498e678a7576d332b0b8b181c`,
initramfs `f298a14d9ec1e779e3e2701fbf1c1ff1dfad7433c85ee57fcce179fa0047bdd9`.
Preflight/staging/scambio atomico riusciti, ponte conservato senza saveenv;
boot/Home/touch, identita e RO verificati.

| Percorso live | Risultato e limite |
| --- | --- |
| Browser | Pipe/local e cleanup riusciti. Consenso YouTube scrollabile, poi chiusura anche diagnostica (`ProtocolError`); niente OOM osservato, causa indimostrata, nessun video qualificato |
| FM/CD/Web | FM udibile con volume/Stop; CD TOC 14, tracce 1/4 ed Eject; Web MP3 udibile con buffering. Valgono per i contenuti provati |
| DAB | Play indice 3 NAK `fe`, niente audio, cleanup sicuro; TSV non prova DB tuner |
| microSD | exFAT RO, 54 file, WAV e MP3 30 s udibili; `item=3` zero frame, file/formato non identificati |
| Camera | Primo salvataggio rifiutato per genitori 0755 anziche 0700; correzione mirata autorizzata, poi record 1 salvato e riaperto anche dopo POR |
| Microfono | WAV stereo 10 s, sidecar verificato, voce/playback udibili anche dopo POR; SHA `b87676a931e375074717152655da603e4c6daabe18a4ea1e078d682d6d235592` |
| Persistenza | Foto/WAV/file prova invariati dopo POR, preferenze rilette; nuova preview fallisce Runtime PM/CSI. Durabilita foto non prova ripetibilita acquisizione |

Chiusura con volumi smontati, GPIO sicuri, `tainted=0`, halt. Rollback ponte
non provato live; scroll7 non e recupero presunto compatibile con ogni successore.
Catture/manifesti `firmware/evidence/serial/2026-10-19-scroll7-2gib-live/`,
`2026-10-20-scroll7-2gib-transfer/`, `2026-10-20-scroll7-2gib-boot/`.

</details>

<details>
<summary>Candidati precedenti: youtube6, repair5, integrato e offline3</summary>

Riferimento storico: risultati e procedure valgono per unita e candidato
indicati; i prossimi passi di allora non prevalgono sulla roadmap corrente.

### Bundle youtube6 offline

`p4-9b7defec28df7251`, `firmware/ui-prototype/v1-browser-r8-youtube6/`,
successore repair5: timeout interattivi distinti dai guasti trasporto,
heartbeat, nessun replay click, JPEG adattivo con un frame pendente,
Home YouTube senza autoplay e diagnostica codec/media senza dati pagina.
768 MiB default, 1024 MiB solo confronto diagnostico esplicito.

57/57 host, sette CDP, 11 staging, Chromium host/sandbox/TLS/PCM e due
build/payload PASS. Payload SHA
`c1dee6a259e4414731cfacf32bf4bd11c895a139543437cf37f35be496d003a7`.
Runtime/kernel/UI legacy invariati; prove in `v1-browser-r8-youtube6-work/`.
Nessun resize o nuovo live. FPS host non sono FPS ARM; video diretto/GPU/VPU
e YouTube non qualificati. [Piano storico](../../../tools/prototype-ui/browser/youtube-gates.txt).

### Bundle integrato repair5 offline

`p4-6b8315382b3a1006`, `firmware/ui-prototype/v1-browser-r8-repair5/`:
Browser mostra pagina lenta senza abortire a 30 s, diagnostica separa
browser/renderer; DAB attende rilascio scanner; Eject CD riapre drive dopo
TOC fallita; preferenze accettano/rileggono tab microSD 4.
Sandbox/TLS/golden/runtime invariati, nessuna causa RF/NAK/OOM presunta.

57/57 host, 11 staging, Chromium host e doppie build ARM/kernel/moduli/payload
PASS. Payload SHA `c721ac5eea4bb3df443d96bb28d27aae7a067aaa80cc4eeff8584e4314e8ca22`;
prove `v1-browser-r8-repair5-work/`, confezioni pre-timer superate.
Solo offline: nessuna installazione o qualifica audio/video target.

### Bundle integrato finale offline

`p4-dfda89df0e10fa3c`, `firmware/ui-prototype/v1-browser-r8-integrated-final/`,
successore offline3 e intermedio integrated4 `p4-fe7a3e4c52d78ba9`.
Integra JPEG/ACK dopo refresh LVGL, Browser sorgente esclusiva con PCM
FIFO 48 kHz, speaker/BT espliciti senza fallback, API Browser v2.
Identita comune servizi e runtime esterno RO riusabile per hash.
57/57 host, video/audio/sandbox PC e riproducibilita PASS;
payload SHA `76a5aacc1e4def25ecafa4a52434cac695b098ced62da665c4fda870c4ac22d4`.

**Live 18 ottobre:** staging verificato/boot temporaneo, v15 salvata.
FM/Web/SD WAV e Web->BT udibili; Browser leggero riuscito dopo una chiusura,
YouTube timeout/uscita senza video, `oom_kill=0`. DAB errore, CD senza TOC/
Eject fallito, Camera/Microfono non provati. SD ripeteva commit preferenze
falliti: `music_tab<=3` escludeva SD=4, poi corretto in repair5.
Shutdown/RO/halt sicuri, nessuna promozione. Runtime installato in questo
slot, poi riusato dai successori verificando l'hash.
Evidenze `firmware/evidence/serial/r8-new-radio-integrated-{live-20261018,live-20261018-fastserial,boot-20261018}/`.

### Candidata offline3 precedente

`p4-efb6fdbeff2a809a`, `firmware/ui-prototype/v1-browser-r8-offline3/`:
runtime Chromium originale esterno, bridge/CDP nell'initramfs, fix loop/
timeout/retry e cache immagini LVGL limitata al Browser. Sonda distingue
timeout/EOF/crash e conserva contatori finali senza URL/credenziali.
55/55 host, ARM/QEMU e doppia confezione PASS; payload SHA
`64d60d5b70913562336e2ecd3f2081926107d6c335a3d37d7456a35da07d7315`.
Nessun live, YouTube aperto; successivo screencast ACK/audio appartiene
all'integrato. Evidenze `firmware/evidence/serial/r8-new-radio-diagnostic-20261018/offline/`.

Candidate precedenti conservate separatamente, tutte offline:

| Variante | Cambiamento e verifica |
| --- | --- |
| r7 `p4-f18f3d3cd80c5b95`, `v1-wifi-r7/` | Personal WPA/WPA2/WPA3, Open/OWE, Enterprise/WEP, profili v2/certificati; 52/52 host e riproducibilita PASS, nuovi handshake non qualificati |
| r6 `p4-466a92d53729acdc`, `v1-names-time-r6-ready/` | Alias/nome BT, SSID UTF-8, NTP automatico con uplink/backoff senza attestare Internet dal solo link; 51/51 host, D-Bus e scheduler, nessun nuovo live |
| r5 `p4-eba1163e404863c6`, `v1-fixes-r5/` | ID WAV riservati anche con temporanei, modem off preserva Wi-Fi, ownership PPP prima di exec; log senza segreti e identita comune dei tre binari. 51/51 host, manager/staging/QEMU e due payload PASS |
| r4 `p4-c42ae8ff13c07609`, `v1-cellular-r4/` | Precedente integrazione dati mobili SIM/APN/PPP asincrona, Wi-Fi/LTE esclusivi, modem spento al boot; superata dai fix r5 |

Directory sotto `firmware/ui-prototype/`. R5 include stato BT osservato,
volume PCM comandato dalla radio, bias tuner spento con readback e cleanup
rete dopo player; non prova risolti SDIO, PCM T4B->BT o p4 live.
[Wi-Fi r7](wifi-network.md#candidata-r7-costruita-offline),
[LTE](cellular.md#integrazione-app-v1-preparata-offline),
[volume BT](bluetooth.md#volume-comandato-dalla-radio-candidata-offline).
Rollback v15/geometria di quei bundle erano iniziali, non layout 2 GiB.

</details>

<details>
<summary>Radio precedente: baseline, recupero e inventario storico</summary>

Riferimento storico: risultati e procedure valgono per unita e candidato
indicati; i prossimi passi di allora non prevalgono sulla roadmap corrente.

### Radio precedente: baseline U26/U28a e collaudo v15

**Altra unita**, CID `150100384753443452137c5b58e83400`: p10
`3272704/716800`, UUID `0d52e73e-cf1f-43d0-a574-ae29aab6fb90`,
marker `radio4g-u28a-v1`. Rescue p6 `2183168..3231743`, UUID
`f43c9abd-6ddd-4258-a9e0-9940e5fcb872`, presente solo su questa radio.
U26/U28a completate; boot salvato `/boot/u27-2f85d138ea52`,
Camera r16 provata temporaneamente. U-Boot `mmc 1:a` significa p10.

Fallback `bootcmd_rescue` per mancato caricamento, non ogni errore post-boot;
**non trasferirlo alla nuova unita**. Ambiente precedente:
`firmware/evidence/serial/u26-u28a-emmc-connected/uboot-environment-before.txt`.
Artefatti RAM `firmware/ram-test-6.18/artifacts-u28a-development-r4/`;
[indirizzi/contratto RAM](README.md#contratto-comune).
App a release SHA/current/previous e dati separati; servizi/moduli/kernel
richiedono bundle coerente, non aggiornamento della sola UI.

### Capacita eMMC osservata

Ispezione RO della **radio precedente**, in RAM senza mount eMMC:
7.818.182.656 byte (7456 MiB), p10 350 MiB, p4 5314 MiB, p6 512 MiB;
`tainted=0`, boot0/boot1 force_ro. P4 circa 4959 MiB liberi inclusi
riservati, p10 95 MiB: non e spazio disponibile sulla radio corrente.

P3 e contenitore, non spazio aggiuntivo; coda 190 MiB/primi 8 MiB non
sono filesystem liberi. Boot0/boot1 non localizzano da soli U-Boot/ambiente.
Evidenze/contatori `firmware/evidence/serial/emmc-layout-inspection-live/`.
Nessuna scrittura o nuova qualifica funzionale dall'ispezione.

### Inventario p4 live e candidata offline

Sulla **radio precedente**, inventario RO trova vecchio Linux p4 da conservare
e 26 foto/104 file Camera su p10. Cattura
`firmware/evidence/serial/p4-storage-inventory-live/`, manifesti Camera/boot.
Esportazioni `p4-storage-backup-live{,-2}/` interrotte: non sono backup.

**v14 `p4-fd3aaafab6c748fc`:** foto/WAV in `/data/radio4g/v1/`,
app/preferenze/reti/bond su p10; Camera 256 MiB/128 foto, Microfono 256 MiB/
64 WAV. Migrazione autorizzata conserva originali p10 e 104 hash, correggendo
il solo confronto dimensione directory ext4. Staging/scambio senza saveenv,
POR riuscito; galleria/preview OK, scatto rifiutato per audit CSI assente.
WAV 10 s salvato/udibile. Cattura `firmware/evidence/serial/2026-10-12-p4-live-v14/`.

**v15 `p4-e49c0872ee18733a`:** quote UI corrette e audit CSI mancante
esplicito, HREF/10 frame conservati; staging verifica baseline/spazio/hash.
Live 13 ottobre: tre foto nuove (27..29), nuovo WAV e ascolto WAV v14
dopo POR. Scansione successiva trova 29 foto valide; vista nuovi record/
nuovo WAV dopo POR, quote/fault/rollback non esercitati. Recovery Wi-Fi SDIO
fallita con `tainted=512`: cleanup automatico rifiutato, poi arresto clean.

Bundle `firmware/ui-prototype/p4-candidate-offline-v14/` e `-v15/`;
app v15 `4913e52c0d180af2e2522c7038e45b4d36fe2c279d7b48be6f037f74e9c937e0`,
initramfs `1e281565cf79ce7e890a64536d5a353b9a7b8d3955297154fa257740535f88ca`.
Cattura `firmware/evidence/serial/2026-10-13-p4-v15-live/`.
Rollback v14->U27 leggeva galleria p10 e richiedeva esportazione nuovi scatti;
queste prove/recupero non qualificano la nuova radio.

</details>

### Aggiornamento e arresto

Trasferire l'app sotto `/tmp` via seriale e confrontare SHA-256 host/target.
Il gestore ferma la UI, richiede cleanup, verifica la release, commuta il
link con rename e conserva `previous`; termina con sync e remount `ro`.

```sh
radio4g-app update /tmp/FILE SHA256
radio4g-app start
radio4g-app stop
radio4g-app rollback
radio4g-app shutdown
```

`FILE` e `SHA256` sono segnaposto. Update e rollback della sola app sono
verificati live, anche dopo POR; non cancellano i dati U27. Per spegnere
attendere cleanup, sync e marker di smontaggio `U24_STORAGE_UNMOUNTED`
(`U28A_STORAGE_UNMOUNTED` nel launcher iniziale), poi halt. Non basta vedere
Home o un processo terminato. Il kernel ha riferito
`Power off not available: System halted instead`; `reboot -f` ha fallito,
quindi per le prove di boot e stato necessario un POR fisico.

`radio4g-install` richiede dispositivo/CID/geometria/UUID e scrive file nel
filesystem esistente; non formatta. Il trasporto `push-xmodem` controlla
CRC/EOT e SHA-256: l'applet BusyBox `rx` usata ha exit status invertito,
percio il solo codice di uscita non prova il trasferimento.

<details>
<summary>Contratti funzionali U27 e prove storiche per sorgente</summary>

Riferimento storico: risultati e procedure valgono per unita e candidato
indicati; i prossimi passi di allora non prevalgono sulla roadmap corrente.

## Persistenza e connessioni U27

`/radio4g-data/v1/` usa directory root `0700`, file `0600`.
`preferences.v1` conserva volume, luminosita, timeout, fuso, ultima FM e
posizione UI; `wifi.v1` fino a otto reti WPA2. Record con magic/versione,
lunghezza e checksum. Le password sono protette dai permessi, non cifrate
contro root/accesso fisico. Bond BlueZ in due slot privati con SHA-256,
ripristinati in RAM prima di `bluetoothd`.

Scritture serializzate con lock, temporaneo, fsync file, rename, fsync
directory, sync e ritorno `ro`. I dati mancanti/corrotti caricano default
silenziosi senza sovrascrivere il corrotto. Le preferenze conservano una
generazione precedente; Wi-Fi no, per non ripristinare reti dimenticate.
Formati futuri devono leggere v1 o rispettare in sola lettura versioni ignote.

Dopo POR U27 r16 ha riletto hash invariati di preferenze/reti, Home senza
autoplay, Wi-Fi con IP/DNS e Beats Paired/Trusted/Connected con reconnect
al primo tentativo. Provati assenza/corruzione dati, AP/Beats indisponibili,
rollback U25 e FM/Web con Stop. La pagina salvata si riapre solo su richiesta.
Password errata, Dimentica e fault eMMC non sono stati indotti live.

Dettagli da preservare: `ifconfig wlan0 up` richiede timeout 6 s (misurati
1590 ms, oltre il vecchio 1,5 s); un exit 0 di `bluetoothctl connect` non
basta, verificare `Connected: yes` con `info` dopo ogni tentativo.
Evidenze: `firmware/evidence/serial/u27-preflight/` e `u27-resume/`.
Bundle U27: `firmware/ui-prototype/evidence-u27/bundle-r16/`.
Initramfs SHA-256 `2f85d138ea5269db5e7a7a74f275902783c774b149cf8d3d14d9da322d3b1e7f`.

## FM e RDS

La UI inizializza MAX98089 via PCM/ALSA senza campioni prima del routing:
registro `0x51` da `0x01` a `0x81`. Sono confermati FM udibile, volume nei
due versi, mute/unmute, Stop e Home silenziosa. Conservare le
[invarianti FM/audio](audio.md#invarianti-obbligatorie).

U11 ha verificato ricerca nei due versi e scansioni ordinate 76/79;
U12 scansioni 66/67 anche dopo POR e fallback alla frequenza. Strength e
stereo raw non distinguono qualita/fruscio: nessuna soglia introdotta.
In 46 misure U12 nessun RDS same-tune valido. PS e PI devono essere coerenti e ripetuti sulla stessa sintonia; il
RadioText e opzionale. Nome positivo UI ancora da provare.
La baseline RDS a 87,6 MHz resta valida; PI `0x5241` a 98,7 con PS NAK `fa`
non prova il nome della stazione. Ricerca T4B non riesercitata dopo U11.
Evidenze: `u10-codec-live/`, `u10-codec-resume/`, `u11-slider-scan/`,
`u11-slider-scan2/`, `u11-quality/`, `u12-live/` sotto `firmware/evidence/serial/`.

La candidata offline aggiunge retry RDS ogni 5 s dopo un ciclo, con PS
indipendente da RadioText assente, NAK o variabile. Frequenza e PI delimitano
la lettura; PS variabile/PI diverso annullano il nome. Stop e cambio sorgente
azzerano i dati; il refresh UI rileva anche variazioni sulla stessa frequenza.
Le card FM mostrano il nome solo per la sintonia osservata e mantengono la
frequenza come riferimento/fallback. Non si assegnano nomi alle altre card
senza ricezione e non si risintonizza in background.

Telemetria ogni 5 s: `STREAM_GetSignalStrength` (`0x15`, tre byte) e, solo
in DAB, `STREAM_GetSignalQuality` (`0x48`, un byte), con verifica modo e
frequenza/indice prima e dopo. La card in ascolto mostra `Segnale N raw`
o `Qualita N raw`; le altre `n/d`. Zero e un valore valido, NAK/errore
rimuove la misura senza fermare l'audio. Non si attribuiscono percentuali,
soglie buono/scarso o dB senza qualificazione T4B. **SNR FM non disponibile**:
nessun comando SNR identificato nelle fonti locali del protocollo; strength
non e SNR. La UI dichiara `SNR n/d`. Questi formati restano da verificare live.

**Jack automatico bloccato dal cablaggio documentato:** nella netlist RN_BOARD
V4, `JACK_SENSE` collega R647-1/U32-45, mentre `JACK_SENSE_OLD` collega
J26-9/TP154-1. Non e dimostrato un ingresso leggibile che cambi inserendo il
jack. Nessun polling o routing automatico attivato su un segnale non collegato.
Prossimo test discriminante: confrontare lo stato jack del codec a jack
estratto/inserito, con speaker in stato sicuro, e verificare la revisione
fisica della nuova unita. Un valore fisso non autorizza la commutazione;
a hardware invariato l'automatismo potrebbe non essere realizzabile.

## Media, rete e Bluetooth

**Bluetooth:** intermittenze audio chiuse il 15 ottobre 2026 sulla conferma
utente di ultimo ascolto fluido, senza nuova misura in questa sessione.
Resta aperto il testo di stato nelle Impostazioni non aggiornato con cuffie
connesse. [Stato e prossimo test](bluetooth.md#bug-attuali-segnalati).
Le coppie FM/DAB->BT della segnalazione precedente richiedono ancora
identificazione della build/routing effettivi e qualifica dedicata.

Web: errori URL/TLS, ora 1970 e perdita rete HLS hanno prodotto messaggi e
silenzio. HE-AAC v1/v2 ascoltati con campioni finiti, senza isolare ogni Stop.
U25 ha poi verificato ora valida e HTTPS, superando il vecchio vincolo di
attestazione manuale per boot nel percorso collaudato. Raro Stop FM senza
ACK: stato hardware sicuro osservato, recupero software provato solo sul PC.

CD U16/U17 e chiuso sulla conferma utente del 6 ottobre 2026, incluse prove
in altra chat senza transcript/hash acquisiti qui. Il manifesto locale di
`u17-hit-test` presenta tre discrepanze, segnalate nell'[indice delle evidenze](../README.md#fonti-ed-evidenze);
non e una verifica crittografica riuscita di quella cattura. U22 ha ascoltato CD nelle
Beats con speaker muti e cinque retry massimi su `EIO` transitorio; perdita
link e ripresa provate anche via seriale. Lo switch CD durante Play ha
incontrato `le-connection-abort-by-local` e resta da dimostrare.

U18-U20 sono inclusi nelle app successive, ma il bundle separato e i tre
gate live restano non collaudati. Scanner ricorsivo fino a 2048 file con
identita USB, BLKROSET e mount RO; WAV PCM U8/S16/S24/S32/F32 LE mono/stereo
8..96 kHz; MP3 CBR/VBR 8..48 kHz tramite FFmpeg. Seek MP3 lineare dall'inizio,
durata talvolta stimata. Prima prova: reader `0424:2240`, poi mount reale,
WAV, MP3, controlli, rimozione, cambi sorgente e cleanup. Nessuna scrittura SD.

U21 ha verificato pairing, disconnessione/reconnect, perdita, Dimentica e
nuova associazione. Cancel durante Pair, rifiuto/device assente, secondo bond
e helper indisponibile restano gate di errore. La persistenza e in U27.
Dettagli e prove: [Wi-Fi](wifi-network.md),
[storage/CD](storage.md), [Bluetooth](bluetooth.md).
Evidenze UI conservate sotto `firmware/evidence/serial/u13-*`, `u14-*`,
`u15-*`, `u16-*`, `u17-*`, `u18-u20-live/`, `u21-*`, `u22-*`.

## Display, standby, ora e arresto

U23: PWM 0/8/9/10 produce quattro livelli percepibili; zero resta al minimo.
Il timeout conserva FM, il primo touch risveglia senza azionare il comando.
Standby ferma audio/T4B/amp; wake in Home senza autoplay. U24 ha verificato
pressione lunga durante FM e boot persistente; Web/CD/BT e fault da provare.
Un POR ha fallito l'inizializzazione PMIC, il successivo e riuscito.

PCF85063 su I2C0 `0x51`: `hctosys=1` con ora valida; power-loss rifiutato.
Senza batteria la retention fallisce nei cicli POR/WDOG. Con batteria
principale e senza cavo la radio resta accesa e RTC/Linux avanzano concordi:
non e una prova di retention a radio spenta. U25 ha verificato Salva,
rilettura, ora italiana/UTC coerente, sync NTP e Web HTTPS; SNTP multi-server
non autenticato. Rifinitura del titolo finale non rivista live su richiesta.
Evidenze: `rtc-*`, `u23-*`, `u24-*`, `u25-*` sotto `firmware/evidence/serial/`.

## DAB, Camera e microfoni

La app DAB persistente ha ricaricato 57 voci dopo stop/start e riprodotto
Radio1 e FM 94,2 MHz. POR successivo ancora da qualificare. Catalogo in
`/persist/app/dab-catalog.tsv`, in RAM `/run/dab-catalog.tsv`; frequenze zero
perche non affidabili. Nessun ClearDB automatico. [Risultati DAB](dab.md).

Camera C2 r16: anteprima, orientamento e galleria da POR con boot temporaneo;
nessun nuovo scatto per quota. P4 v14 ha mostrato galleria/anteprima, ma
lo scatto e fallito al controllo CSI finale. V15 ha salvato tre nuovi record
p4 e la scansione dopo POR li ha trovati validi. [Camera](camera.md)
contiene vincoli, bundle, hardware e prove. [Microfoni](microphone.md#microfono):
voce verificata RAM r4, WAV v14 riaperto dopo POR e nuovo WAV v15
salvato/riprodotto; riapertura del nuovo WAV dopo POR e bias dopo FM/DAB
restano aperti.


</details>

## Interazione e stile approvati

Display 1024x600, navigazione Home/Radio/Musica/Impostazioni, mini-player
legato alla sorgente realmente in ascolto. Esplorare una card o cambiare
scheda non avvia audio; selezione touch esplicita. Manopola destra volume e
mute; sinistra navigazione/sintonia, pressione breve standby e lunga arresto
senza eseguire anche l'azione breve. Dopo timeout il primo touch risveglia.

Riferimento operativo: componenti e tema LVGL in `tools/prototype-ui/ui/`,
verificati nel simulatore 1024x600. I criteri visivi da conservare sono:
Fondo/superficie/selezione `#faf6ef/#fffcf7/#f2d4bc`, testo `#35312d`,
secondario `#6f675e`, focus `#805334`, errore `#8b392b`. Titolo 28 px,
testo 21 px, dettagli 18 px; font DejaVu Sans nella build. Touch minimo
48x48, margini 24, spaziature 8/16/24, angoli 10 px. Focus e ascolto distinti,
stati comprensibili senza affidarsi al colore. Le schermate simulate
non provano il funzionamento hardware.

## U30: polishing UI del prototipo v1

Milestone aperta di coerenza visiva e usabilita dell'app di prodotto.
Verificare le schermate del simulatore contro i criteri sopra e i comportamenti
correnti; non ripristinare interazioni superate. Tema e componenti dell'app sono
il riferimento mantenuto, insieme all'approvazione visiva dell'utente.

Perimetro: composizione, proporzioni, gerarchia, tipografia, palette, icone,
card, spaziature, allineamenti, controlli e stati selezionato/attesa/errore.
Estendere la stessa coerenza alle pagine Camera, galleria e Microfono.
Conservare leggibilita, bersagli touch e reattivita, senza regredire audio,
navigazione, stato delle connessioni o sequenze di arresto.

Chiusura: revisione di tutte le schermate principali a 1024x600,
coerenza di tema/componenti e stati, assenza di
testi troncati/sovrapposizioni, verifica di resa RGB565 e touch sulla radio,
poi approvazione visiva dell'utente. Il solo simulatore non chiude la milestone.
La dimostrazione finale v1 richiede anche i gate funzionali U29; snapshot e
reconnect Bluetooth hanno prove R07 dedicate, non derivano dal polishing.

## Architettura e build

Su Windows, le Task VS Code `Radio4G: simulatore (compila e avvia)` e
`Radio4G: simulatore (compila e testa)` usano Ubuntu-24.04/WSL e una build
host dedicata per workspace. L'avvio GUI segue il superamento di CTest;
comandi e prerequisiti nel [README app](../../../tools/prototype-ui/README.md).
Questo accesso al simulatore non estende la copertura hardware o i gate live.
L'editing C/C++ usa VS Code in WSL con profili host/ARM e database CMake
generati dalla Task `Radio4G: prepara IntelliSense (WSL)`. Include e macro
restano distinti per target; la verifica sintattica offline non promuove hardware.

Thread LVGL senza attese hardware: richieste asincrone identificate,
stato osservato separato da quello desiderato e un solo proprietario audio.
Stop prioritario; cleanup non confermato blocca una nuova attivazione.
Esplorare il catalogo non cambia ascolto; nessun autoplay dopo errore o boot.
Password e chiavi non vanno nei log. Sorgenti in `tools/prototype-ui/`.

Da WSL/Linux, con dipendenze predisposte:

```sh
bash tools/prototype-ui/build-web-media.sh host
bash tools/prototype-ui/build-web-media.sh arm
bash tools/prototype-ui/build-bluetooth-client.sh host
bash tools/prototype-ui/build-bluetooth-client.sh arm
bash tools/prototype-ui/build.sh
bash tools/prototype-ui/build-linux.sh
```

`build.sh` esegue CTest; `run.sh` avvia il simulatore. `RADIO_UI_BUILD_DIR`
seleziona l'output; usare filesystem Linux per estrazione/build LVGL.
Packager: `package-ram.py`, `package-persistent.py`, `package-u27.py`,
`package-bluetooth.py`; usare `--help` e manifesti del bundle pertinente.
Build/test PC e ARM-QEMU non chiudono gate live. Recupero, baseline e
copertura di ogni release restano distinti dal numero di test superati.

Candidato offline DVD CSS `p4-40dc53dec70b3bd2`, predecessore `p4-bb4720d565220646`. Pacchetto di sviluppo `firmware/ui-prototype/radio4g-dvd-css-20261130.zip`, SHA-256 `0c054d35d3123c51bbe212498b0839c7f7194fe5a8be22b94cf86d99fdb419b4`. Il manifesto abbina boot, applicazione e runtime. R07 e controlli ARM/QEMU completati sul PC. Il collaudo hardware resta aperto.
