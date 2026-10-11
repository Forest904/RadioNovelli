# Prototipo UI LVGL

## Scopo e stato

Piano concordato per una v1 dimostrativa delle periferiche collaudate, con
interfaccia completa, semplice e curata. Questo documento descrive requisiti,
navigazione e milestone; non certifica nuove funzioni live.

Decisioni dell'utente: LVGL, italiano, tema chiaro, tre strati distinti
UI/backend/servizi Linux, Home, navigazione inferiore, nessun preferito o preset.
Radio riunisce FM/DAB/Web; Musica riunisce CD/microSD. Avvio sempre silenzioso.
Touch necessario; manopole come scorciatoie. Tutte le impostazioni persistono.

L'utente ha autorizzato le scritture eMMC e ha ora scelto di anticipare
l'installazione del Linux 6.18 gia sviluppato. La partizione dedicata all'app
Linux puo essere sovrascritta senza backup ne conservazione del contenuto;
prima si identifica con certezza partizione, limiti e ruolo nel boot.
Questa autorizzazione non equivale a cancellare tutta la eMMC o altre aree.
Sono autorizzate modifiche mirate alla configurazione persistente U-Boot per
avviare automaticamente Linux e UI; il bootloader deve essere conservato.
Le procedure RAM storiche mantengono il proprio contratto. La preparazione
offline, l'installazione U26/U28a su p10 e l'autoboot da POR sono conclusi.

Fonti operative: [matrice periferiche](../peripheral-status.md),
[display e controlli](display-touch-controls-validated.md),
[FM/audio](audio-fm-validated.md), [media](storage-media-status.md),
[Bluetooth](bluetooth-status.md), [rete](wifi-network-validated.md).

## Estensione Camera Lab e galleria: progetto C1/C2

Richiesta dell'utente successiva al collaudo ram24: scattare e vedere il
risultato direttamente sulla radio. E un'estensione della UI attuale,
implementata e provata in parte sulla radio. C1 r8 ha prodotto 12 foto RAM;
C2 r8 ha prodotto 24 foto persistenti, rimaste integre dopo POR, con galleria,
vista 1:1 e comportamento FM confermati dall'utente. Il confronto HREF A/B/A ha
prodotto scena riconoscibile e barre corrette; i limiti della qualifica
sono nel [documento del Modulo 6](camera-status.md#prossima-integrazione-camera-lab-e-galleria-sulla-radio).

Due bundle: **C1 Camera Lab** include gia correzione HREF fissa, scatto,
test barre e galleria temporanea sulla radio; **C2 Camera integrata** aggiunge
persistenza, ciclo di vita completo e qualifica fotografica. Il motivo tecnico
della separazione e anche l'Oops storico dopo unbind/rebind nello stesso boot.
Entrambi sono aggiornamenti coerenti di sistema e app, con primo collaudo RAM
e successivo staging recuperabile; non sostituire la baseline persistente
RTC/U27 con la sola ram24. I bundle C1/C2 r8 sono compilati offline in
`firmware/ui-prototype/camera-bundle-r8/`, con kernel/moduli coerenti RTC,
servizio separato, UI e galleria RAM/persistente. Manifesti, CRC, verifiche
offline e recupero coordinato sistema/app sono nel documento camera. C2 r8 e
stato staged su p10 e scelto solo temporaneamente in U-Boot; il boot U27
persistente non e stato cambiato. R12 ha corretto l'autoboot con galleria
popolata e verificato live anteprima, cambio pagina, animazione e due scatti:
26 foto integre. R13 ha avviato la UI ma Camera e stata trovata bloccata e
Bluetooth ha richiesto start manuale. R15 ha portato BlueALSA Source in
autoboot, ma Camera scadeva durante il setup V4L2; il log esclude il
caricamento delle miniature come causa. R16 separa timeout setup/primo frame:
tre stream riusciti da POR, anteprima in movimento e verso orizzontale
richiesto confermati, galleria/1:1/touch e cleanup sicuro. Bundle, hash e
limiti sono nel [documento Camera](camera-status.md#r15-live-e-correzione-r16).
Nessuno scatto r16: archivio quasi alla quota di 32 MiB.
Il percorso r16 e accettato per anteprima e cleanup, ma l'utente percepisce
il refresh del feed lento e chiede anche uno scatto piu rapido. Frame rate e
latenza di scatto non sono ancora misurati; le ottimizzazioni e il prossimo
collaudo sono nel [documento Camera](camera-status.md#percorso-validato-e-miglioramenti-richiesti).

### Percorso sul display 1024x600

Accesso da **Impostazioni -> Camera**, mantenendo le quattro voci della
navigazione inferiore. Nuovi identificativi pagina vanno aggiunti senza
rinumerare i valori gia persistiti da U27. La lista Impostazioni diventa
scorrevole; aggiornare anche il numero di elementi per gli encoder.

| Vista | Contenuto e azioni | Comportamento |
| --- | --- | --- |
| Camera | Anteprima, ultimo scatto, stato, pulsanti Scatta / Test barre / Galleria | Anteprima solo qui, dopo arresto audio/scanner; movimento, cambio pagina e verso della sola preview verificati r16. Con quota piena, gli scatti sono rifiutati con messaggio ancora generico |
| Acquisizione | Stato Preparazione / Assestamento / Scatto, Annulla | Richiesta asincrona, pulsanti duplicati disabilitati, touch e annullamento restano reattivi |
| Risultato | Immagine, Scatta ancora / Galleria / Dettagli | Immagine fresca associata alla richiesta; un errore mantiene il vecchio scatto etichettato, senza farlo passare per nuovo |
| Galleria | Griglia di miniature, contatore e spazio | Griglia e touch verificati r16, anche con sensore spento. C1 RAM; C2 archivio persistente. Da aggiungere swipe orizzontale nella vista foto |
| Foto | Visualizzazione adattata, scala 1:1, precedente/successiva, Elimina | Scala 1:1 verificata r16; pulsanti precedente/successiva ed Elimina con conferma presenti nel codice, eliminazione non esercitata live r16. Richiesti schermo intero, zoom ulteriore e rotazione, da implementare e collaudare |
| Dettagli test | Risoluzione, controlli effettivi, stato acquisizione/sicurezza, esito barre da confermare visivamente | Informazioni tecniche raccolte qui; nessun PASS fotografico automatico dal solo hash o dal probe |

Nel corpo corrente alto 368 px l'immagine 4:3 entra, per esempio, in
480x360 con comandi laterali. Il visualizzatore foto dedicato usa l'area
centrale estesa (sospendendo visivamente il mini-player) per mostrare VGA
640x480 a scala 1:1; audio e volume restano controllabili. Il rendering
RGB565 usa memoria posseduta dal backend fino al rilascio LVGL, mai un
puntatore a buffer V4L2 rimesso in coda. La UI mostra soltanto frame completati.
L'estensione a schermo intero dovra lasciare accessibili uscita e comandi,
preservare l'originale durante zoom/rotazione e mantenere coerente la
selezione dopo Elimina. La quota iniziale di 32 MiB non e una dimensione
finale di prodotto: inventariare spazio, partizioni, riserva di update e
migrazione delle 26 foto prima di proporre un nuovo layout; nessun
ridimensionamento e autorizzato da questo requisito.

In C1 il comando Scatta/Test barre informa che fermera l'ascolto, quindi
richiede Stop al player e alla scansione FM e attende rilascio confermato
prima di acquisire. Nessun autoplay dopo; la galleria non interrompe l'audio.
La pressione lunga mantiene il percorso U24, esteso a stop camera e
salvataggi. Un timeout display non puo troncare uno scatto o un commit.
Nella pagina di collaudo C1, "Concludi test" esegue il cleanup definitivo;
nuovi scatti richiedono POR, ma la galleria temporanea resta consultabile.

### Integrazione nei tre strati

- `ui/view.c` e componente camera dedicato: pagine, controlli e immagine LVGL;
  aggiornamento dal main loop, nessun accesso diretto a V4L2/storage.
- Nuovo modello camera: stati, identificativi richieste, annullamento,
  risultato, quota e disponibilita; backend simulato per navigazione e fault.
- Servizio Linux camera: unico proprietario media/V4L2, un bind per boot,
  stream-on/off, deadline, runtime PM e controlli di inattivita. Servizio
  separato dalla UI per conservare il graph durante i riavvii applicativi C2.
- Servizio galleria: raw UYVY originali, metadati/hash e miniature; conversione
  RGB565 controllata, una foto completa e cache limitata a 32 miniature.
  C2 riusa le transazioni e il lock p10 di `persistent_state.c`/U27,
  con commit atomici e ritorno ro prima di dichiarare il salvataggio riuscito.
- Launcher/gestore app e arresto: estendere i gate di cleanup a camera e
  salvataggi; il rollback deve scegliere un insieme compatibile sistema/app.

La qualifica comprende simulatori/fault e build ARM offline, poi confronto
dei raw ram24 nel nuovo renderer e prova sul display reale. I gate live,
le quote proposte, la sequenza esposizione/nitidezza e i criteri di
promozione C1/C2 sono definiti nel documento camera. Non promettere autofocus
o risoluzioni oltre VGA prima della verifica delle capacita reali.

## Prossima milestone: Linux su eMMC e aggiornamento separato dell'app

Decisione dell'utente: alla ripresa del lavoro eseguire **U26 -> U28a**,
prima di nuove implementazioni UI o di riprendere U10. Lo scopo e evitare
il trasferimento seriale di kernel, initramfs e DTB a ogni nuova sessione;
la versione aggiornata dell'app deve essere trasferibile separatamente,
in prima istanza via seriale, e restare disponibile dopo lo spegnimento.
Questa e una base di sviluppo persistente, non la dichiarazione di v1 completa.

### Contenuto del sistema e periferiche da preservare

Preparare un insieme coerente e riproducibile di kernel Linux 6.18,
initramfs, DTB, moduli corrispondenti, firmware, librerie, utility e servizi
necessari. Kernel/initramfs/DTB da soli non sostituiscono lo userspace.
L'app e i suoi eventuali asset devono vivere in una posizione persistente
aggiornabile senza ricostruire l'initramfs. Si riusa il Linux 6.18 e lo
userspace gia sviluppati, senza introdurre una distribuzione generalista. Il layout e la scelta tra rootfs persistente e
rootfs RAM caricata da eMMC si definiscono dopo l'inventario.
In entrambi i casi l'avvio deve leggere gli artefatti dalla radio, senza
ritrasmetterli dal PC. Non fissare partizioni o offset prima dell'ispezione.

Usare ram13q e la sua estensione UI U05 come riferimenti di integrazione,
confrontando esplicitamente le baseline dei singoli moduli: non basta
scegliere l'artefatto con il numero piu alto. I builder Bluetooth ereditano
lo userspace Modulo 4, ma questo non prova da solo tutti i percorsi insieme.
La nuova immagine deve preservare:

- console, timer e GPIO con un solo proprietario `boardctl`;
- MAX98089, amplificatore, speaker interni/esterni, cuffie e controllo T4B
  FM/RDS nei limiti gia collaudati;
- Wi-Fi/rete e Bluetooth A2DP Source, inclusi firmware e servizi necessari;
- display LVDS RGB565, touch, encoder, pulsanti, backlight e LED verificati;
- lettore microSD in sola lettura e lettore ottico/CD-DA;
- binding RTC e letture INA226 gia osservati, senza promuovere retention,
  accuratezza strumentale o altre funzioni mai qualificate.

Restano obbligatori compat time32, UART5 PIO, TinyALSA SYNC_PTR, attese
T4B reali, routing e sequenze di sicurezza. Nessun autoplay o attivazione
automatica di tuner/amplificatore durante l'avvio. Camera, LTE, microfoni,
ricezione DAB e batteria restano ai rispettivi gate; niente ClearDB automatico.
Kernel, initramfs e DTB potranno essere aggiornati in future milestone per
questi moduli, mantenendo una versione di recupero e ripetendo le regressioni.

### Sequenza e criteri di completamento

1. **U26, identificazione del target e recupero:** dalla rescue RAM identificare
   eMMC, layout, filesystem, aree di boot e configurazione U-Boot. Individuare
   con certezza l'attuale partizione dedicata all'app Linux e i suoi limiti;
   non dedurre il target dal solo nome `/dev/mmcblk2`. Per scelta esplicita
   dell'utente non serve backup del suo contenuto e non va conservato un
   avvio del vecchio sistema. Salvare la configurazione di avvio prima delle
   modifiche e documentarne il ripristino, conservando bootloader e altre
   aree. Se il layout richiede scritture distruttive fuori dalla partizione
   autorizzata o ridimensionamenti, definire quel perimetro con l'utente.
   Catture e configurazioni restano sotto `firmware/`, fuori Git; la rescue
   RAM serve a recuperare il nuovo sistema, non a ripristinare l'app dismessa.
2. **Preparazione offline:** definire layout, build e avvio; produrre manifesti
   di kernel/initramfs/DTB/moduli/userspace e matrice delle periferiche incluse.
   Provare la candidata in RAM prima di promuoverla a sistema installato.
3. **U28a, installazione:** scrivere la partizione autorizzata secondo il layout
   verificato e le modifiche mirate alla configurazione di avvio; rileggere
   e confrontare hash. Conservare il bootloader e l'accesso alla rescue RAM;
   archiviare sul PC gli artefatti del nuovo sistema per reinstallarlo.
   Definire gestione mount, sync e arresto sicuro
   da shell senza attendere l'implementazione del pulsante UI U24.
4. **Boot persistente automatico:** verificare da POR il caricamento degli
   artefatti da eMMC e l'avvio della UI in Home silenziosa senza PC, comandi
   seriali o interventi manuali. Verificare identita build, console di recupero
   e stato sicuro; ripetere il boot per escludere dipendenze da `/tmp`.
   Adeguare l'avvio UI al sistema persistente: il launcher RAM attuale rifiuta
   mount eMMC e termina dopo 1..600 s. La UI installata deve restare in
   esecuzione per l'uso normale, con stop/riavvio controllato per gli update;
   conservare separatamente la procedura RAM originale.
5. **Regressioni integrate:** verificare riconoscimento e funzioni gia
   validate con prove mirate, non il solo probe. Registrare per ogni percorso
   esito e limiti; concludere con cleanup e `tainted=0`. La difficolta FM
   corrente resta esplicita: distinguere controllo/route da ricezione utile,
   confrontare con la baseline RAM e non dichiarare chiuso U10. Il problema
   gia aperto non impone di rinviare la preparazione dello storage; eventuali
   regressioni introdotte dalla candidata impediscono di promuoverla.
6. **Aggiornamento app:** trasferire una nuova versione con hash via seriale,
   fermare la UI e confermare il cleanup prima della sostituzione, installare
   senza sovrascrivere parzialmente l'eseguibile attivo e conservare la copia
   precedente. Provare riavvio della sola app, persistenza dopo POR e ritorno
   alla versione precedente; kernel/initramfs/DTB devono restare identici.

U28a si chiude con boot da eMMC ripetibile, matrice delle regressioni
compilata, aggiornamento/ripristino della sola app verificato e recupero
praticabile. Le funzioni ancora simulate restano etichettate come tali.
U27 (preferenze/reti/bond) e U28b (avvio e arresto del prodotto integrato)
restano successive: non sono prerequisiti dell'ambiente di sviluppo.

### Decisioni confermate e dettagli da rilevare alla ripresa

- Avvio automatico di Linux e UI alla normale accensione, senza PC; Home
  silenziosa e nessuna attivazione audio automatica.
- Riutilizzo del Linux 6.18 gia sviluppato e del relativo userspace; e una
  versione di sviluppo, non la scelta definitiva del sistema di prodotto.
- Sovrascrittura senza backup della partizione attualmente dedicata all'app
  Linux; nessun requisito di conservare il vecchio contenuto o un dual boot.
- Aggiornamento della sola app prima via seriale; Wi-Fi in una fase successiva.
- Modifiche mirate alla configurazione persistente di avvio autorizzate;
  bootloader da conservare, configurazione precedente registrata per recupero.

### Preparazione offline U26/U28a

Candidata locale: `firmware/ram-test-6.18/artifacts-u28a-development-r4/`.
Il builder `tools/prototype-ui/package-persistent.py` verifica gli hash ram13q,
conserva kernel/DTB/config e 1304 voci initramfs, modifica soltanto `/init`
per aggiungere un hook e aggiunge UI/launcher/strumenti U26/U28a. Il manifesto
`preservation.json` elenca i file preservati e la copertura periferiche;
`SHA256SUMS` copre il pacchetto. Nessuna periferica e promossa da questi controlli.

- Sistema: rootfs RAM completa, candidata al caricamento dalla partizione eMMC
  identificata; nessun mount se manca `radio4g.uuid=UUID` nei bootargs.
- Layout proposto, da confermare con inventario e comandi U-Boot:
  `/boot/` per zImage/initramfs/DTB, `/radio4g-layout` contenente
  `radio4g-u28a-v1`, `/app/releases/SHA256/` per binario e `SHA256SUMS`,
  link relativi `/app/current` e `/app/previous`. Tutto nella sola partizione
  autorizzata. Non esistono ancora un target o un comando di formattazione approvati
  dall'identificazione live; non usare un numero di partizione dedotto.
- `radio4g-boot` cerca l'UUID tra le partizioni MMC, rifiuta duplicati, monta
  ext4 in sola lettura e avvia la UI con audio simulato, senza autoplay.
  La UI accetta `persistent` oltre alla durata RAM 1..600 s; il launcher RAM
  resta separato. Un errore di avvio lascia disponibile la console.
- `radio4g-app stop` attende uscita e conferma cleanup; `update /tmp/FILE SHA256`
  verifica il trasferimento, conserva la release precedente, cambia il link con
  rename e conclude con sync/remount ro. `rollback` verifica la vecchia copia;
  `start` riavvia la UI. `shutdown` richiede stato sicuro, sync e smontaggio;
  togliere alimentazione solo dopo `U28A_STORAGE_UNMOUNTED` e dopo il cleanup
  degli eventuali servizi di collaudo attivati manualmente.
- L'app e disponibile anche in tre chunk gzip per il trasporto seriale esistente
  `push-gzip-base64`: ricezione in `/tmp`, concatenazione ordinata e hash finale
  prima di `update`. Nessun aggiornamento dei tre artefatti di sistema.

Verifiche PC: build ARM statica riuscita, 16 test applicativi superati,
5 test del gestore persistente (update/rollback, hash errato, GPIO non sicuri,
lock incompleto, rollback corrotto); sintassi verificata con BusyBox ARM via
QEMU. Mount/GPIO sono simulati nei test host: durabilita, avvio continuo,
arresto e periferiche richiedono ancora prove live. BusyBox non supporta
`blkid -U`: il launcher confronta esplicitamente gli UUID restituiti.

Boot RAM della candidata, dopo trasferimenti YMODEM e verifica CRC:

```text
crc32 0x12000000 0x00499eb0
# atteso 1a80f534
crc32 0x12c00000 0x00e22a6a
# atteso 1785378a
crc32 0x18000000 0x00009503
# atteso e76bbac1
setenv bootargs console=ttymxc3,115200n8 earlycon rdinit=/init
bootz 0x12000000 0x12c00000:0x00e22a6a 0x18000000
```

Prima dei trasferimenti registrare `version`, `printenv`, `mmc list`,
`mmc info`, `mmc part`, `help mmc`, `help ext4load`, `help saveenv`:
stabilire dispositivo U-Boot, limiti partizioni, posizione ambiente e supporto
filesystem, senza `saveenv`. In RAM eseguire `radio4g-inventory`; correlare CID,
settori e contenuto con il ruolo della partizione app. Eventuali mount esplorativi
ext4 devono usare `ro,noload`. Salvare evidenza e ambiente sotto `firmware/`.
Solo dopo l'identificazione si finalizzano filesystem, installer e bootcmd.
Prima di renderlo persistente provare il nuovo bootcmd temporaneamente;
registrare i valori precedenti e i comandi esatti di ripristino dell'ambiente.
Il recupero del nuovo sistema usa sempre YMODEM e questi artefatti archiviati.

La prima verifica live e l'inventario in sola lettura di eMMC/U-Boot con
amp/tuner sicuri: restano da rilevare la partizione effettiva, filesystem,
spazio disponibile e comandi di boot utilizzabili. Questi dettagli tecnici
non richiedono di ripetere le decisioni sopra. La confidenza e alta sulla
scelta del percorso; compatibilita del layout e boot persistente non sono
ancora verificati. L'autorizzazione operativa resta valida senza un nuovo
gate di backup della partizione app. Il primo tentativo host di apertura COM8
ha trovato la porta assente; dopo il collegamento dell'adattatore COM8 e aperta
a 115200 8N1, cattura attiva e intercettazione autoboot armata, in attesa di POR.
Il POR e stato intercettato: U-Boot 2015.04, eMMC `mmc 1`, 8GSD4,
tabella DOS. Il bootcmd corrente legge la partizione 6, 512 MiB, settori
2183168..3231743; la root contiene `lost+found` e `boot`, con i tre artefatti
rescue. Questo identifica il percorso di boot attuale; resta da correlare
con CID, filesystem e contenuto osservati da Linux prima delle scritture.
I tre artefatti trasferiti hanno superato CRC `1a80f534`, `1785378a`,
`e76bbac1`; Linux 6.18.52 e partito in RAM con GPIO sicuri e `tainted=0`.
`radio4g-inventory` ha correlato U-Boot `mmc 1` con Linux `/dev/mmcblk2`,
CID `150100384753443452137c5b58e83400`. La p6 `RESCUE` ha UUID
`f43c9abd-6ddd-4258-a9e0-9940e5fcb872`, settori 2183168..3231743,
ext4, 473028 KiB disponibili; contiene soltanto `/boot` e i tre artefatti
rescue. La p10 `uppylite` ha un vecchio Ubuntu 16.04.2 e 27846 KiB liberi.
Entrambe sono state inizialmente montate solo `ro,noload` e smontate. L'utente
ha poi scelto esplicitamente **p10** come unica partizione autorizzata. La p6
rescue e stata riletta con manifesto: zImage, DTB e initramfs originali `OK`.

L'archivio installabile da 20.889.600 byte e arrivato in `/tmp` via COM8:
SHA-256 host e radio `5eef8c9444bcd07c93b207c847cc889a46980b970f0b5c7b120d6aefeb670b1f`.
Tutti gli otto file di `INSTALL-SHA256SUMS` passano dopo estrazione in RAM.
La UI RAM ha riconosciuto framebuffer 1024x600 RGB565, touch e tre input,
poi ha chiuso con `UI_AUDIO_CLEANUP release_confirmed=1`, GPIO sicuri e
`tainted=0`. Il test di `persistent` ha avviato senza limite temporale e
risposto a SIGTERM con cleanup; nessun tocco e stato registrato in queste
finestre, quindi la verifica funzionale UI sul pannello resta aperta.
`prepare-uppylite.sh` ha rifiutato target diversi da p10 e verificato CID,
settori, UUID, label, firma Ubuntu 16.04, GPIO e `tainted=0` prima di eliminare
il vecchio rootfs dalla sola p10. Il primo `radio4g-install` si e fermato
senza copiare file per la directory `/boot` assente; dopo correzione e
trasferimento con SHA-256, la seconda esecuzione ha installato con exit 0.
Rilettura `ro,noload` da p10 dopo sync/umount: zImage
`766b72f1b7d2858c7fcbe483205ef3ad40524f7e1ee05b6ba39dd4c939d4ea0d`,
initramfs `7817a7486963187497a97ce3be08aaf1b200069c7073247922fd553001a3ec31`,
DTB `2cd613c87928c3ac28d5fb6b61e6a038c843b12220f8f20d438f52666037a47b`,
app `OK`, layout `radio4g-u28a-v1`; 294398 KiB liberi.
Il riavvio software `reboot -f`, a filesystem smontati, e fallito con
`Reboot failed -- System halted`: serve un POR fisico per il test di boot.
Dal POR seguente U-Boot ha letto i tre file da `mmc 1:a` (il selettore
partizione 10 e esadecimale: `1:10` viene letto come partizione 16) e i CRC
hanno coinciso. Linux ha montato la sola p10 `ro`, trovato il marker del layout
e avviato la UI automaticamente con backend audio simulato. L'utente ha
confermato Home, touch e entrambe le manopole; prima dello stop il log
registrava 196 report touch e 9 pressioni/rilasci, con cleanup confermato e
`tainted=0`.
La build app distinta, SHA-256
`d096024b5d103924cbf38f8319a17e120e3641c71f4fc2aadb80c52e60f85b7b`,
e arrivata via COM8 in `/tmp`. `radio4g-app update` ha fermato la UI, copiato
la release, conservato `previous`, commutato `current` e rimontato p10 `ro`;
la nuova app ha riportato `Radio4G U28a app 1` ed e ripartita. I tre hash di
sistema restano identici. `radio4g-app shutdown` ha chiuso la UI, eseguito
sync e smontato p10 con `U28A_STORAGE_UNMOUNTED`, `tainted=0`.
Al POR successivo, U-Boot e stato fermato solo per installare le variabili:
`radio4g_path` punta alla directory versionata su p10;
`bootcmd_radio4g` carica i tre file da `mmc 1:a`, passa UUID p10 al kernel e,
se il caricamento fallisce, esegue il vecchio `bootcmd_rescue` da p6;
`bootcmd=run bootcmd_radio4g`. La configurazione precedente e archiviata in
`firmware/evidence/serial/u26-u28a-emmc-connected/uboot-environment-before.txt`.
Il ripristino manuale in U-Boot e `setenv bootcmd 'run bootcmd_rescue'; saveenv`;
`bootcmd_rescue` e i file della p6 non sono stati modificati. `saveenv` ha
risposto `Writing to MMC(1)... done`; il comando salvato e stato eseguito con
successo e Linux/UI sono ripartiti da p10.

La release aggiornata `d096...85b7b` era ancora `current` dopo POR, con hash
corretto: persistenza dell'update verificata. `radio4g-app rollback` ha fermato
la UI, verificato e ripristinato la release precedente `23b6...bd65` con
exit 0, rimontato `ro` e riavviato la UI. Dopo il rollback sono stati osservati
Linux 6.18.52, scheda ALSA RadioNovelli-RAM, `hci0`, backlight, SDIO/eMMC,
un solo `boardctl`, GPIO audio/T4B sicuri e `tainted=0`. La classe RTC non
era presente in questo boot senza caricamento esplicito del driver: resta il
limite driver-bound gia documentato, non una nuova qualifica. La funzione
audio FM U10 e Wi-Fi/BT/media non sono state rieseguite end-to-end, su scelta
dell'utente di evitare la ripetizione completa dei collaudi storici.
`radio4g-app shutdown` ha sincronizzato e smontato p10 con exit 0 e
`tainted=0`. Nel POR finale U-Boot ha mostrato `Reset cause: POR`, ha lasciato
scadere l'autoboot 2..0 e ha letto zImage (4824752 byte), initramfs (14821994)
e DTB (38147) da `mmc 1:a` senza comandi sulla console. Linux 6.18.52 ha
montato `/dev/mmcblk2p10` su `/persist` `ro`, avviato `radio4g-ui` (PID 121),
e ritrovato come `current` la release originale `23b6...bd65` dopo il rollback;
hash app corretto e `tainted=0`. U26/U28a e quindi verificata come base di
sviluppo persistente. La Home e i controlli erano stati confermati dall'utente
nel boot precedente; non e stata ripetuta un'osservazione visiva per l'ultimo POR.

Su indicazione dell'utente non si ripete tutta
la qualifica periferiche: le regressioni della milestone si concentrano su
avvio, UI/input, stato sicuro, storage e update/rollback; le precedenti
qualifiche restano distinte dai percorsi effettivamente rieseguiti.

R4 aggiunge `radio4g-install`, che richiede dispositivo, CID, settore iniziale,
numero settori e UUID rilevati live, e scrive soltanto file nel filesystem
esistente. Non formatta e non modifica tabella partizioni o bootloader.
Aggiunge inoltre un BusyBox 1.37 statico con applet `rx`, costruito da archivio
locale tramite `build-serial-rx.sh`; sorgente SHA256
`3311dff32e746499f4df0d5df04d7eb396382d7e108bb9250e7b519b837043a4`.
L'operazione host `push-xmodem` riceve solo sotto `/tmp` e richiede completamento
CRC/EOT e SHA256 sul target. I tre test del trasporto passano, inclusa esecuzione
del ricevitore ARM con errore CRC indotto, retry, wrap dei blocchi e coda binaria.
L'applet richiede il nome `rx` e in questa versione ha exit status invertito;
il controller usa quindi protocollo completo e hash, non il solo exit status.

## Perimetro v1 e v2

| Funzione | V1 desiderata | Limite o rinvio |
| --- | --- | --- |
| FM | Sintonia manuale, ricerca avanti/indietro, scansione, carosello stazioni, RDS | Ogni comando applicativo va verificato; mantenere il protocollo FM validato |
| DAB | Scheda visibile con stato WIP | Nessun comando al tuner; ricezione/audio dopo gate RF, nessun ClearDB automatico |
| Web radio | Catalogo preparato sul PC e incluso nel backend, selezione e ascolto | Nuova integrazione applicativa su rete collaudata; stream e decoder da qualificare |
| CD audio | Tracce, play/pausa/stop, precedente/successiva, avanzamento, eject, ripetizione e casuale | Niente DVD, masterizzazione o ricerca metadati online |
| microSD | Scansione ricorsiva MP3/WAV, lista unica, selezione e riproduzione | Decoder e player da integrare; supporto in sola lettura, niente libreria per artisti/album |
| Bluetooth | Ricerca, pairing, connessione e invio audio a cuffie | Solo A2DP Source; nessuna ricezione dal telefono |
| Uscite | Speaker interni, esterni, cuffie cablate e Bluetooth; in U22 Web/CD passano automaticamente a Bluetooth quando connesso | Non assumere che ogni combinazione sorgente/uscita sia gia verificata |
| Wi-Fi | Elenco reti, password da tastiera, connessione e stato | Partire dal profilo WPA2 gia provato; niente enterprise/captive portal in v1 |
| Impostazioni | Luminosita, timeout, data/ora, uscita audio, rete, Bluetooth, diagnostica | Nessuna pagina di controllo LED; RTC/retention non promossi a verificati |
| Alimentazione | Standby applicativo e arresto ordinato | Spegnimento elettrico e sospensione SoC non dimostrati |
| Persistenza | Impostazioni, reti, bond, catalogo, ultime selezioni | Implementazione e collaudo eMMC dedicati |

Camera e galleria sono ora un'estensione richiesta, progettata come C1/C2
sopra, senza cambiare retroattivamente i gate v1. V2: LTE, microfoni,
DAB operativo dopo validazione, sveglie, timer
di spegnimento, schermata orologio, eventuali altri formati audio e funzioni DVD.
Multilingua, temi aggiuntivi e consultazione di directory Web dalla radio restano fuori v1.
Il catalogo italiano viene preparato sul PC da fonti esterne, con priorita a Roma,
e distribuito al backend. Nessun inserimento di URL o editor di emittenti sul display.
Preferiti, preset, coda modificabile e Bluetooth in ricezione sono esclusi:
non diventano automaticamente impegni per la v2.

La rete verificata non prova Web radio; la lettura della SD non prova MP3;
il tono A2DP non prova FM verso Bluetooth. Sono integrazioni v1 da collaudare,
non richieste di nuovo bring-up hardware. Se una necessita cambiamenti Linux
non ancora qualificati, si registra il blocco e si concorda il rinvio anziche
ampliare implicitamente il perimetro. Solo DAB resta visibile come WIP nella
UI dimostrativa; le altre funzioni non qualificate non vengono esposte.

## Struttura applicativa ad alto livello

### U01: requisiti, evidenze e gate

U01 completata come verifica documentale. Nessuna funzione applicativa e stata
provata sulla radio. Le fonti sotto rimandano ai documenti operativi, che
conservano procedure, artefatti e riferimenti alle catture live.

| Requisito v1 | Evidenza disponibile | Integrazione necessaria | Gate di accettazione |
| --- | --- | --- | --- |
| Home, navigazione, mini-player e ritorno | Solo proposte raster; [pannello](display-touch-controls-validated.md) 1024x600 RGB565 verificato | Shell LVGL, stato di navigazione separato dallo stato audio, componenti comuni | U02-U05: percorsi completi sul PC, poi touch e resa sul pannello; avvio silenzioso |
| Operazioni lente e cambio sorgente | Sequenze audio dei singoli moduli, nessun coordinatore applicativo | Un proprietario audio, richieste asincrone, esiti confermati e stop prioritario | U07: navigazione senza cambio audio; errore/annullamento non bloccano UI, nessuna attivazione dopo uno stop |
| FM, volume, mute e RDS | [FM](audio-fm-validated.md): ascolto, volume da encoder, RDS same-tune | Adattatore T4B e audio, polling limitato, metadati invalidati al cambio sintonia | U10: selezione touch, ascolto/volume/mute, RDS coerente ove ricevuto e cleanup |
| Sintonia, ricerca e scansione FM | U11 v1 live: manuale/due versi, slider, catalogo in RAM, ascolto e aggiornamento dalle Impostazioni; 76/79 candidati in due scansioni | Timeout/errori coperti dai test PC; filtro fruscio e nomi stazione futuri | Raffinamenti U12: misura discriminante del rumore e RDS UI separato |
| DAB WIP | [DAB](dab-status.md): controllo provato, ricezione/audio non qualificati | Pagina informativa senza adattatore operativo attivato | U02/U09: entrare, scorrere e uscire produce zero comandi al tuner |
| Catalogo Web e tastiera | Nessuna implementazione applicativa | Importazione del catalogo sul PC, elenco locale esplorabile; tastiera per credenziali | U08/U14: password annullabile e assente dai log; catalogo valido, duplicati e dati assenti gestiti |
| Ascolto Web | [Rete](wifi-network-validated.md): WPA2, DHCP, DNS e HTTP; nessuno stream audio | Trasporto, decoder, buffer e player PCM; formati esplicitamente supportati | U15: stream noto udibile, stop durante connessione/buffering, URL assente e perdita rete |
| CD: TOC, selezione, play/stop/eject | [CD](storage-media-status.md): TOC, CD-DA 44,1 kHz S16_LE, musica speaker interni, eject/reinserimento | Lettura a blocchi interrompibile, stato supporto e adattatore PCM; preservare byte e attenuazione validati | U16: TOC sul display, traccia udibile, stop, disco assente; eject applicativo in U17 |
| CD: pausa, precedente/successiva, seek, repeat/shuffle | Playback limitato e controllato; nessun player completo qualificato | Stato player e politica tracce separati dall'accesso CD | U17: comandi durante playback, limiti traccia, fine disco, repeat/shuffle, eject sicuro |
| microSD: lista ricorsiva | [SD](storage-media-status.md): identita reader, exFAT ro, doppia lettura/hash; nessun indice applicativo | Identificazione stabile, mount ro, scansione progressiva annullabile e nomi disambiguati | U18: sottocartelle/omonimi, supporto assente e rimozione durante scansione senza bloccare UI |
| microSD: WAV/MP3 e controlli player | WAV letto/esportato e ascoltato sul PC; nessun playback SD sulla radio | Player PCM condiviso con le altre sorgenti digitali, decoder WAV poi MP3, politica tracce comune | U19-U20: campioni udibili, controlli, file corrotto/non supportato e rimozione durante ascolto |
| Uscite audio | Endpoint analogici in [audio](audio-fm-validated.md); tono A2DP in [Bluetooth](bluetooth-status.md) | Disponibilita per coppia sorgente/uscita, priorita automatica BT per Web/CD, cambio sicuro e limiti volume per percorso | U22: matrice sotto; perdita BT senza trasferire il suono agli speaker |
| Wi-Fi | [Rete](wifi-network-validated.md): scan 2,4/5 GHz, WPA2-PSK/CCMP e accesso IP | Adattatore supplicant/DHCP, selezione rete, password e dimentica | U13: connessione da display, IP/DNS, password errata/rete assente; salvataggio in U27 |
| Bluetooth A2DP Source | [ram13q](bluetooth-status.md): discovery, bond in RAM, reconnect, stereo e coesistenza Wi-Fi | Adattatore BlueZ/BlueALSA, stati asincroni e gestione dispositivi audio | U21: associa/connetti/disconnetti/dimentica da display; persistenza dopo POR in U27 |
| Encoder e push | [Input](display-touch-controls-validated.md): REL_DIAL, KEY_POWER, KEY_MUTE; volume FM/CD live | Eventi semantici comuni PC/Linux, timer pressione, focus e overlay volume | U06: versi distinti, mute, breve/lunga senza doppia azione; audio reale in U10 |
| Luminosita, timeout e standby | [Backlight](display-touch-controls-validated.md) regolabile; zero resta acceso al minimo | Servizio display, inattivita e consumo del primo touch; standby coordinato con audio | U23: timeout mantiene ascolto, standby lo ferma, risveglio senza autoplay |
| Arresto ordinato | Cleanup dei moduli provati separatamente; nessun arresto applicativo completo | Chiusura coordinata di player, servizi e storage, messaggio prima di halt | U24: pressione lunga, stato sicuro e comportamento elettrico osservato |
| Data/ora e diagnostica | [Matrice](../peripheral-status.md): driver RTC e `hctosys` verificati; power-loss senza batteria; funzionamento continuo a batteria provato | Lettura/regolazione ora, attendibilita distinta dal valore, stati/errori passivi | U25: modifica/rilettura e scrittura RTC, indicazione ora incerta; recupero via rete da coordinare con U15 |
| Preferenze, reti, bond e catalogo persistenti | eMMC identificata; mai montata nelle prove RAM | Schema versionato, salvataggio atomico, default su dati assenti/corrotti, credenziali protette | U26-U27: target identificato e recupero, partizione app sovrascrivibile senza backup su richiesta; rilettura dopo riavvio senza autoplay |
| Installazione e uso integrato | Boot RAM dei singoli moduli; nessuna immagine UI persistente | Immagine riproducibile, avvio servizi e recupero, integrazione delle sole funzioni qualificate | U28a: base persistente anticipata; U28b-U30: Home integrata, matrice audio, uso rete/audio, resa/touch e arresto; recupero praticabile |

### U01: matrice sorgente/uscita

La matrice distingue ascolto live dalla UI, endpoint provati separatamente,
candidata offline e coppia bloccata. Web->Bluetooth e CD->Bluetooth U22 sono
stati ascoltati live con Beats Fit Pro nei percorsi specificati sotto.

| Sorgente | Speaker interni | Speaker esterni | Cuffie cablate | Bluetooth A2DP Source |
| --- | --- | --- | --- | --- |
| FM analogica T4B | verificata dalla UI U10 | endpoint provato separatamente; FM specifica da provare | T4B analogico udibile, integrazione UI da provare | bloccata: PCM T4B riconoscibile con speaker spenti ancora da acquisire |
| CD-DA | verificata dalla UI U16-U17, 44,1 kHz | endpoint provato separatamente; coppia non abilitata | endpoint provato separatamente; coppia non abilitata | verificata live U22 r9 con Beats Fit Pro: 44,1 kHz S16 stereo convertiti nell'app a 48 kHz A2DP; link prima di Play, volume/mute/Stop, perdita senza fallback e ripresa; switch speaker->BT ancora da osservare |
| microSD WAV/MP3 | candidata U18-U20, gate live aperti | non abilitata | non abilitata | non abilitata; prima chiudere U18-U20 |
| Web radio | verificata dalla UI U15 | endpoint provato separatamente; coppia non abilitata | endpoint provato separatamente; coppia non abilitata | verificata live U22 con Beats Fit Pro e Wi-Fi: link prima di Play e durante gli speaker, volume/mute/Stop, perdita senza fallback e ripresa; `aplay` S16 stereo 48 kHz |

Ogni cella richiede attivazione della sorgente, ascolto identificabile, volume/mute,
stop, passaggio verso/da una coppia gia qualificata e cleanup. Annotare
formato e dispositivo utilizzati: un esito con Beats Fit Pro non certifica
ogni cuffia Bluetooth. L'app reale espone solo coppie abilitate da evidenze
applicative; il simulatore puo mostrarle tutte con dati dichiaratamente fittizi.
Le coppie analogiche esterne e cablate restano fuori dalla candidata U22;
nessuna selezione le attiva automaticamente.

Requisito U22 precisato dopo il collaudo U21: quando un'uscita Bluetooth e
connessa, Web e CD devono riprodurre nelle cuffie, senza suono dagli speaker
interni. Provare collegamento prima dell'avvio e durante l'ascolto, volume,
mute, Stop, perdita link e ritorno; sulla perdita non passare automaticamente
agli speaker. Non promuovere la sola presenza del PCM BlueALSA come ascolto.
FM -> Bluetooth resta bloccata finche una cattura PCM riconoscibile della FM
T4B non supera la prova separata indicata sotto. Questa priorita automatica
Web/CD aggiorna la precedente richiesta generica di selezione manuale.

Per FM->BT il primo test discriminante e acquisire in RAM PCM riconoscibile
della stessa sintonia T4B, con speaker spenti, verificando formato, durata e
ascolto della copia. Solo dopo si prova l'invio A2DP. Capture ALSA generica
non dimostra questa route; se richiede nuovo bring-up Linux il blocco viene
registrato e discusso prima di chiudere U22/v1.

### Vincoli emersi da U01

- Il volume raw 0..31 e stato esplorato nelle sessioni FM/CD sorvegliate,
  ma non qualifica tutti i percorsi o una scala acustica uniforme. Conservare
  profili separati e i livelli iniziali delle procedure; nessuna estensione
  automatica del limite FM interno 16 nelle nuove prove.
- Strength FM pari a zero e comparsa anche con audio udibile: mostrare il
  dato come diagnostica disponibile, senza usarlo da solo per negare ascolto.
- Bond mantenuto in RAM durante ram13q non significa persistenza eMMC dopo
  perdita di alimentazione. Questa resta parte di U27.
- I cleanup USB dei test isolati spengono risorse condivise da CD e SD.
  Nell'app l'adattatore storage deve coordinare il loro uso prima di rimuovere
  controller/rail; non richiamare un cleanup globale mentre l'altro li usa.
- UI, backend e adattatori hanno responsabilita distinte. Il backend possiede
  stato confermato, transizioni e disponibilita; la UI presenta dati e invia
  intenzioni; gli adattatori possiedono risorse e cleanup. La simulazione
  sostituisce gli adattatori, senza duplicare le regole applicative. U07
  completera il contratto operativo; U04 ha fissato build e dipendenze.

### Moduli applicativi

1. **UI LVGL:** pagine, componenti, focus, tastiera e presentazione dello stato.
   Invia intenzioni e non controlla direttamente registri o sequenze hardware.
2. **Backend applicativo:** sorgente in ascolto, sorgente esplorata, stato player,
   volume, selezione uscita, indicizzazione media e preferenze. Un solo
   responsabile coordina audio e transizioni fra sorgenti.
3. **Servizi Linux e adattatori:** tuner, audio, input, display, rete, Bluetooth,
   storage e arresto; riusano i percorsi validati e notificano risultati/errori.

Comunicazione tramite comandi e aggiornamenti di stato espliciti. Operazioni
lente asincrone, annullabili dove possibile; nessuna attesa hardware nel ciclo
grafico. Stato confermato dal backend, non dedotto dall'ultimo pulsante premuto.
Il primo eseguibile puo contenere UI e backend come moduli distinti; i servizi
Linux esistenti restano autonomi. Non serve introdurre HTTP o un server web.
La separazione futura in processi non e un requisito v1.

Lo stesso modello alimenta un simulatore PC e l'app reale. Il simulatore deve
essere chiaramente distinguibile e non vale come prova hardware. Primo percorso
grafico candidato: framebuffer gia verificato, rendering software e input Linux;
nessuna dipendenza iniziale da GPU o desktop. Versioni e build riproducibili
verranno fissate nella milestone tecnica, senza servizi cloud obbligatori.

## Navigazione e disposizione

Schermo di riferimento: 1024x600. Fasce comuni: stato essenziale in alto,
contenuto centrale, mini-player quando necessario e barra inferiore fissa.
La barra inferiore contiene **Home / Radio / Musica / Impostazioni** con icona
e testo. I dettagli nelle impostazioni hanno titolo e Indietro; tornare a una
pagina conserva scheda, selezione e posizione di scorrimento della sessione.

| Pagina | Disposizione | Collegamenti e azioni |
| --- | --- | --- |
| Home | Titolo, grandi accessi Radio e Musica con scorciatoie FM/DAB/Web e CD/SD; riepilogo ascolto | Le scorciatoie aprono il contenuto, senza avviare audio |
| Radio | Selettore FM/DAB/Web in alto; carosello orizzontale centrale; metadati e comandi sotto | Scorrere esplora; toccare una card richiede la riproduzione |
| Radio FM | Card con nome/frequenza e logo opzionale; sotto la card attiva RDS, stereo/segnale se disponibili; riga controlli | Sintonia manuale, ricerca precedente/successiva, scansione e relativo stato |
| Radio DAB | Selettore comune e messaggio WIP | Nessun controllo operativo e nessun avvio implicito |
| Radio Web | Carosello come FM; stato connessione/buffering; elenco Italia e selezione Roma | Esplorazione catalogo preinstallato, selezione card e stop |
| Musica | Selettore CD/microSD in alto; elenco verticale a sinistra, dettagli player a destra | Toccare una traccia la riproduce; cambiare scheda esplora soltanto |
| Musica CD | Elenco tracce con numero/durata; controlli e avanzamento nel player | Play/pausa/stop, precedente/successiva, seek, ripetizione, casuale, eject |
| Musica microSD | Lista unica dei file riconosciuti in tutte le sottocartelle; titolo e percorso secondario per omonimi | Stessi controlli player pertinenti; nessuna coda o vista cartelle |
| Impostazioni | Elenco sezioni con valore corrente; diagnostica in fondo | Display, Data/ora, Audio, Wi-Fi, Bluetooth, Diagnostica |
| Display | Luminosita e timeout | Anteprima immediata e salvataggio |
| Audio | Uscite e stato connessione; Web/CD verso Bluetooth connesso in U22 | Bluetooth rimanda al pairing; nessun fallback agli speaker su perdita link |
| Wi-Fi | Reti rilevate e rete connessa | Selezione rete -> password -> connessione; dimentica rete |
| Bluetooth | Dispositivi associati e risultati ricerca | Associa, connetti, disconnetti, dimentica; solo dispositivi audio compatibili |
| Data/ora | Valore di sistema e modifica manuale | Nessuna promessa di retention RTC; segnalare ora non attendibile |
| Diagnostica | Versione app, stati sintetici periferiche, ultimo errore | Nessuna sonda invasiva, ClearDB o azione hardware automatica |
| Esplora catalogo Web | Elenco italiano preinstallato e selezione Roma | Selezione emittente; aggiornamenti del catalogo preparati sul PC |

Il mini-player mostra la sorgente realmente in ascolto e il suo titolo, anche
quando si esplora un'altra sorgente. Toccandolo si torna alla pagina relativa.
Comando pausa solo dove supportato; per FM/Web si usa stop. Il volume compare
in un overlay temporaneo e non sposta il contenuto della pagina.

Distinguere sempre card centrata/esplorata e stazione in ascolto: la prima ha
il focus visivo, la seconda un indicatore esplicito. Il cambio scheda non
cambia audio; il successivo tocco su una card/brano lo cambia. Non e un doppio
click temporizzato. Tornare a una sorgente ripristina l'ultima selezione senza
riprodurla automaticamente. La scansione automatica v1 cede il tuner
all'ascolto e riprende dopo Stop. L'aggiornamento esplicito del catalogo
dalle Impostazioni ferma invece l'ascolto prima di ricominciare.

La tastiera riutilizzabile copre password e campi testuali necessari, con layout adatto al
campo, simboli, maiuscole, cancella, conferma e annulla. Password mascherata,
rivelabile su richiesta, mai nei log. Il campo resta visibile sopra la tastiera.

## Regole di interazione proposte

Le seguenti scelte completano i requisiti e restano modificabili durante i mockup.

| Controllo o evento | Comportamento v1 |
| --- | --- |
| Manopola destra | Volume globale della uscita selezionata; pressione mute/unmute |
| Manopola sinistra in Radio | Sposta il carosello senza avviare; in modalita sintonia manuale regola la frequenza |
| Manopola sinistra in Musica | Scorre la lista senza riprodurre; selezione sempre touch |
| Manopola sinistra altrove | Scorre elenchi se presenti, altrimenti nessuna azione |
| Pressione breve sinistra | Entra in standby applicativo; se gia in standby risveglia |
| Pressione lunga sinistra | Arresto ordinato, con indicazione di avanzamento; non esegue anche l'azione breve |
| Timeout schermo | Attenua al minimo, mantiene audio; primo touch risveglia senza attivare elementi sottostanti |
| Standby | Ferma audio, mette la catena in stato sicuro, attenua display; touch o pressione breve risvegliano senza autoplay |
| Avvio | Home, preferenze caricate, nessuna riproduzione o attivazione audio automatica |
| Fine CD/supporto rimosso | Stop, nessun cambio sorgente; ripetizione esplicitamente attiva puo riavviare il CD |
| Perdita rete/cuffie BT | Stato comprensibile e stop sicuro se necessario; nessun suono trasferito automaticamente agli speaker |

Soglia pressione lunga proposta: 2 secondi, da provare sulla radio. L'azione
breve scatta al rilascio solo se la soglia non e stata raggiunta. Ripetizione
proposta: disattiva / singola / tutte; casuale opera sul disco o sulla lista SD.
Lista SD ordinata stabilmente per titolo/nome, indicizzazione progressiva e
annullamento alla rimozione. Metadati mancanti -> nome file, nessun blocco UI.

Spegnimento v1 significa almeno arresto Linux ordinato e hardware sicuro.
Se l'alimentazione non si interrompe via software, mostrare prima dell'halt
che la radio puo essere disalimentata; non promettere spegnimento elettrico.
Il backlight al minimo resta acceso sul percorso verificato. Il risveglio
descritto vale per standby applicativo, non per Linux arrestato.

Persistono preferenze display/audio, ultimo volume, ultime selezioni, modalita
player, catalogo Web, configurazione Wi-Fi e bond Bluetooth. Il volume salvato
non provoca autoplay e viene applicato entro limiti qualificati per l'uscita.
L'ora corrente non e una semplice preferenza: senza RTC affidabile o una fonte
temporale non possiamo garantirla dopo perdita di alimentazione. V1 consente
regolazione manuale; sincronizzazione di rete e retention richiedono gate propri.

## Direzione visiva

### U02: wireframe navigabile

[Apri il wireframe U02](ui-wireframes/v2/index.html). Funziona anche aprendo
direttamente il file nel browser: non richiede installazione, rete o servizi.
HTML, CSS e JavaScript sono un artefatto di progettazione, non lo stack della
radio: l'implementazione resta LVGL. Non riusare questo mock come adattatore
hardware o come evidenza dei gate U04 e successivi.

Il display simulato misura 1024x600. La barra di revisione esterna consente
di scegliere 16 viste e cinque scenari (normale, vuoto, caricamento, errore,
disconnessione), oltre a simulare timeout e pulsanti fisici. Questi controlli
esterni non fanno parte della UI del prodotto. Un'operazione simulata non
attende un servizio: lo scenario Normale mostra il risultato, Interrompi
mostra l'uscita controllata. Nessun comando raggiunge la radio e nessuno
stream viene aperto; catalogo e preferenze restano in memoria fino al reload.

| Percorso | Vista e azioni progettate | Ritorno e stati alternativi |
| --- | --- | --- |
| Home -> FM/DAB/Web o CD/microSD | Scorciatoie e accessi Radio/Musica; avvio senza audio | Navigazione inferiore sempre presente, ingresso senza autoplay |
| Radio -> FM | Carosello con focus distinto dall'ascolto; ricerca, sintonia e scansione con conferma | Mini-player torna alla sorgente in ascolto; vuoto, ricerca, errore tuner e segnale indisponibile |
| Radio -> DAB | Messaggio WIP, nessun comando operativo | Cambio scheda conserva l'eventuale ascolto precedente |
| Radio -> Web -> Catalogo | Carosello, editor nome/URL con tastiera, aggiunta/modifica/eliminazione confermata | Indietro torna a Web; catalogo vuoto/illeggibile, buffering, errore stream e disconnessione |
| Musica -> CD/microSD | Lista a scorrimento separata dal player; play/pausa/stop, tracce, seek, repeat/shuffle, eject CD | Cambio scheda conserva ascolto; supporto assente, lettura/scansione, file/disco errato, rimozione |
| Impostazioni -> Display | Luminosita, timeout e salvataggio; limite del backlight indicato | Indietro torna alle impostazioni; timeout mantiene audio, standby lo ferma e risveglia senza autoplay |
| Impostazioni -> Audio -> Bluetooth | Quattro uscite; pairing raggiungibile se cuffie assenti; mute e volume | Ritorno al selettore dopo pairing; FM->BT non disponibile, nessun fallback agli speaker |
| Impostazioni -> Wi-Fi | Reti, password mascherata/rivelabile, connessione e dimentica con conferma | Indietro; nessuna rete, attesa, errore password/rete e disconnessione |
| Impostazioni -> Bluetooth | Ricerca, associazione, connessione/disconnessione, dimentica con conferma | Indietro e Scegli uscita; assenza dispositivi, ricerca, errore e perdita cuffie |
| Impostazioni -> Data e ora / Diagnostica | Modifica manuale, attendibilita separata; riepilogo passivo e ultimo errore | Indietro e annulla; stati generici di dato assente/servizio indisponibile |
| Mini-player -> sorgente | Titolo della sorgente realmente selezionata nel modello, stop e pausa dove pertinenti | Conserva scheda, focus e scorrimento; nessuna riproduzione dovuta alla navigazione |
| Controlli esterni -> standby/arresto | Stato attenuato, risveglio, conferma arresto e schermata finale | Il mock non arresta il PC; Ripristina demo e esterno al display |

Verifica U02 completata offline nel browser: 80 combinazioni vista/scenario
senza errori JavaScript o controlli fuori dall'area contenuto (elenchi con
scorrimento intenzionale), 44 verifiche dei percorsi riuscite e ispezione
delle catture delle pagine principali e della tastiera. Corrette durante
la verifica la posizione di Espelli CD, la rete mostrata dopo connessione
e l'attribuzione RDS quando si esplora una stazione diversa dall'ascolto.
Le catture e i report locali sono sotto
`firmware/ui-prototype/output/playwright/`, con gli script di audit in
`firmware/ui-prototype/`; non sono evidenze hardware.

Limiti intenzionali: formati, durate, risultati radio/rete e operazioni player
sono dimostrativi; nessun timer di riproduzione, decoder, controllo encoder o
salvataggio reale. I campi data/ora usano controlli nativi del browser; layout
tastiera, focus e componenti definitivi vanno realizzati e collaudati in LVGL.
La tavola U03 approvata dall'utente e disponibile sotto.
La leggibilita RGB565 e il touch fisico restano da verificare in U05.

### U03: componenti comuni approvati

[Tavola 1024x600](ui-wireframes/v2/components.html), apribile direttamente
nel browser. Riunisce card, selettore, elenco, pulsanti, mute, tipografia,
palette, navigazione e stati vuoto/attesa/errore/disconnessione. E una tavola
statica per confrontare componenti; i percorsi interattivi restano in U02.

Il [tema condiviso](ui-wireframes/v2/theme.css) centralizza i valori usati
da entrambe le viste. I componenti comuni riusano `wireframe.css`; soltanto
la disposizione della tavola vive in `components.css`. In U04 i valori
revisionati saranno tradotti nello stile LVGL, senza importare il modello
JavaScript del mock nel backend applicativo.

| Proprietà proposta | Valore / regola |
| --- | --- |
| Fondo / superficie / selezione | `#faf6ef` / `#fffcf7` / `#f2d4bc` |
| Testo / secondario / focus / errore | `#35312d` / `#6f675e` / `#805334` / `#8b392b` |
| Tipografia | Titolo 28 px; testo ordinario 21 px; dettagli 18 px; azioni della tavola 20 px |
| Font | Segoe UI nel riferimento Windows; DejaVu Sans 2.37 nella build U04, metriche verificate sul PC |
| Touch / geometria | Bersagli almeno 48x48 px, margini pagina 24 px, angoli controlli 10 px, spaziature ricorrenti 8/16/24 px |
| Selezione / focus / ascolto | Fondo pesca per selezione; contorno per focus; indicatore e testo In ascolto separati, mai dedotti dalla sola card centrata |
| Errore / attesa / assenza | Messaggio esplicito e azione pertinente; stato riconoscibile anche senza colore; nessuna animazione continua decorativa |
| Disabilitato | Opacita ridotta e comando inerte; non rende visibili funzioni non qualificate nell'app reale |

Verifiche offline: tavola renderizzata e ispezionata a 1024x600, nessun
overflow rilevato, tutti i pulsanti della tavola almeno 48x48 px. Contrasto
sRGB calcolato: testo principale sul fondo 11,97:1, secondario sul fondo
5,16:1, testo sul pesca 9,16:1, errore su superficie 7,55:1. I dettagli delle
righe selezionate usano ora il testo principale: il precedente secondario
sul pesca era 3,95:1. Questi campioni non certificano l'accessibilita dell'app
intera o la resa fisica del pannello. La tavola renderizzata e conservata in
`firmware/ui-prototype/output/playwright/components-u03.png`.

Stato: U03 chiusa. L'utente ha confermato la tavola ben leggibile e ha
approvato lo stile, autorizzando il passaggio alla base LVGL U04.
La revisione riguarda il riferimento PC; resta necessaria la prova sul pannello.

### U04: base LVGL sul PC

Completata offline. Sorgenti in [tools/prototype-ui](../../../tools/prototype-ui/):
Home 1024x600 RGB565, navigazione Radio/Musica/Impostazioni, ritorno dal
mini-player, catalogo dimostrativo e backend asincrono fittizio. La dicitura
`SIMULAZIONE PC` resta visibile. DAB e inerte; avvio e navigazione non
avviano audio. Nessuna periferica della radio viene aperta.

Responsabilita separate:

- `core/`: player C11 senza SDL/LVGL, porta audio con richieste e risultati
  identificati; stop invalida le risposte precedenti. Catalogo di sola lettura.
- `services/`: catalogo e adattatore fittizi, conferma ritardata ed errore
  simulabile. Nessun accesso audio, rete o supporti.
- `ui/`: tema, componenti comuni e pagine LVGL; navigazione separata dal
  player, aggiornamenti dopo il completamento degli eventi.
- `platform/`: ciclo SDL, input puntatore, chiusura ordinata e collaudo PC.
  La futura piattaforma Linux riusera core e UI.

Radio mostra tre elementi statici per sorgente; le impostazioni sono pagine
dimostrative di sola lettura. Carosello, controlli completi e servizi reali
restano nelle rispettive milestone. Il contratto minimo provato qui non
chiude U07.

Build fissata: LVGL 9.3.0, SDL 2.30.0 statico con renderer software e audio
disabilitato, DejaVu Sans 2.37, `lv_font_conv` 1.5.3 con lock npm. Font
18/21/28 px a 4 bpp, latino base/Latin-1 e simboli usati dalla UI. Archivi,
font sorgente e font generati sono verificati con SHA-256 dagli script;
licenze mantenute con le dipendenze locali.

Ambiente provato: Ubuntu 24.04 WSLg, GCC 13.3.0, CMake 3.28.3, Ninja 1.11.1,
`libx11-dev`, `libxext-dev`, `fonts-dejavu-core` 2.37-8; Node/npm Windows
per la generazione dei font. Preparazione dalla radice del repository:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/prototype-ui/prepare.ps1
wsl -d Ubuntu-24.04 --exec bash /mnt/c/Users/lucap/Documents/RadioNovelli/tools/prototype-ui/build.sh
wsl -d Ubuntu-24.04 --exec bash /mnt/c/Users/lucap/Documents/RadioNovelli/tools/prototype-ui/run.sh
```

Adattare il percorso del checkout. Dipendenze e font rimangono sotto
`firmware/ui-prototype/deps/`; build predefinita nel filesystem Linux
`$HOME/radionovelli-6.18/firmware/ui-prototype/build-u04`, sovrascrivibile con
`RADIO_UI_BUILD_DIR`. `build.sh` esegue anche CTest; `run.sh` apre la finestra
WSLg. La croce della finestra ferma il mock e libera display e input.

Verifiche concluse:

- Due build in directory distinte, stesso eseguibile byte per byte:
  SHA-256 `d4e38c82347eebdc3410418a591237675b953d22c825568ebdfe51abaf718252`.
- Due test CTest superati: contratto player (stop, risposta obsoleta,
  errore e wrap del timer) e 73 controlli tramite eventi SDL/LVGL.
- Stessi 73 controlli superati su X11/WSLg: avvio silenzioso, navigazione
  durante avvio simulato, ritorno al player, DAB inerte, annullamento,
  errori, sei pagine impostazioni, 30 cambi pagina e chiusura ordinata.
- Sette snapshot LVGL RGB565 ispezionati; verifica dei limiti delle etichette
  nelle pagine campionate. Font accentati e indicazione simulazione leggibili.

Artefatti locali in `firmware/ui-prototype/`: log `build-u04-linux.log`,
`build-u04-repro.log`, `u04-x11-test.log`, immagini `output/u04-*.png`,
eseguibile e manifesto `evidence-u04/`. Gli snapshot rappresentano l'albero
LVGL renderizzato, non una fotografia del pannello o del desktop.
Nessuna nuova prova live; prestazioni, touch e resa fisica restano U05.

### U05: display/touch verificati in RAM

Completata live da POR il 1 ottobre 2026, con conferma visiva dell'utente.
Il port Linux
riusa UI, player e catalogo U04. `platform/linux_display.c` accetta soltanto
1024x600 RGB565, controlla stride e dimensione della memoria, conserva il
framebuffer e lo ripristina in uscita senza cambiare modo video.
`platform/linux_touch.c` usa ABS_X/ABS_Y e BTN_TOUCH, osservati nella cattura
ram10 del `generic ft5x06 (79)`. Consuma report completi, ignora il traffico
multitouch parallelo e risincronizza dopo SYN_DROPPED. Orientamento, resa
e scorrimento sono stati verificati sulla UI reale; SYN_DROPPED resta
coperto dal test offline, non provocato sulla radio.

Il launcher `radio4g-ui-run` identifica il touch per nome, richiede il
controller di sicurezza e storage interno non montato, esclude avvii UI
concorrenti e ripristina la luminosita iniziale. Durata limitata a 1..600 s;
SIGINT/SIGTERM eseguono il cleanup. Audio e cataloghi rimangono fittizi.
La modalita `--touch-probe` mostra quattro bersagli agli angoli e dodici
righe scorrevoli, con eventi di selezione/scorrimento sulla seriale.

Build ARM statica con `build-linux.sh` e GCC `arm-linux-gnueabihf`; packaging
con `package-ram.py --build <directory-build> --output <directory-artefatti>`.
Lo script verifica gli hash ram13q, usa il repacker comune e controlla che
tutti i 1305 elementi preesistenti restino invariati. Aggiunge solamente
eseguibile, launcher e licenze; `/init`, kernel, DTB e configurazione della
baseline non cambiano. Non monta storage e non avvia automaticamente la UI.

Due build ARM e due packaging indipendenti producono file identici. SHA-256
eseguibile: `3e708d9c48e4faed9cdfef509e1914a764caf11e62adb75bd73bff58f3cf043b`.
Tre test CTest PC superati: player, 73 controlli SDL e contratto del port
Linux con confine kernel simulato. Quest'ultimo verifica rifiuto di formato
o dispositivo errato, stride con padding, ripristino completo del buffer,
tap accodato, isolamento multitouch, risincronizzazione e drag della lista.
Due catture RGB565 della prova touch sono state ispezionate sul PC.
Questo non costituisce esecuzione del binario ARM o prova dei driver reali.

Artefatto locale: `firmware/ram-test-6.18/artifacts-u05-ui-ram/`, con
`manifest.json` e `u05-preservation.json`. Riproduzione in
`artifacts-u05-ui-ram-repro/`; log e immagini in `firmware/ui-prototype/`
(`build-u05-arm*.log`, `package-u05*.log`, `u05-pc-regression.log`,
`output/u05-touch-*.png`).

| File | Byte | SHA-256 | CRC32 U-Boot |
| --- | ---: | --- | --- |
| zImage | 4824752 | `766b72f1b7d2858c7fcbe483205ef3ad40524f7e1ee05b6ba39dd4c939d4ea0d` | `1a80f534` |
| initramfs.cpio.gz | 14432351 | `be84f3c07125cf4c7de7db3751827a324fa1f698df046967f631bbb9b8a4238f` | `55f4489b` |
| board.dtb | 38147 | `2cd613c87928c3ac28d5fb6b61e6a038c843b12220f8f20d438f52666037a47b` | `e76bbac1` |

Procedura ripetibile, cattura seriale attiva prima del POR:

1. Trasferire i tre file agli indirizzi comuni RAM e verificare i tre CRC.
   Impostare soltanto bootargs temporanei e avviare con
   `bootz 0x12000000 0x12c00000:0x00dc385f 0x18000000`.
2. Eseguire `module3-probe.sh`: identita display/input, safety controller,
   storage non montato e `tainted=0`; nessun comando audio.
3. `radio4g-ui-run 180 --touch-probe`: toccare bersagli 1..4 in ordine,
   scorrere fino alla riga 12 e tornare alla prima. Confrontare feedback
   visivo ed eventi `UI_PROBE`; in caso di inversione fermare e correggere
   il port, senza alterare retroattivamente la validazione hardware.
4. `radio4g-ui-run 300`: Home, Radio, DAB, Musica e Impostazioni; ritorno al
   player simulato. Verificare testi, colori, risposta e assenza di audio.
5. Attendere scadenza o inviare TERM; controllare `UI_CLEANUP`, ripristino
   luminosita, assenza processo UI, mount, log kernel e `tainted=0`.
   Ripetere un avvio/uscita nello stesso boot per controllare il riuso.

Evidenza: `firmware/evidence/serial/2026-10-01T-ui-u05-live/`, con
`SHA256SUMS.txt`. Risultati live: POR riconosciuto, tre trasferimenti RAM e tre CRC
corretti, boot Linux completato, hash dell'eseguibile e del launcher
corrispondenti. Preflight: framebuffer 1024x600 RGB565 stride 2048, touch
identificato questa volta come `/dev/input/event2` (risolto per nome dal
launcher), controller di sicurezza attivo, storage interno non montato e
`tainted=0`.

- Prova touch: eventi bersaglio 1, 2, 3, 4 in ordine, scorrimento fino al
  fondo e ritorno a zero, selezione di tutte le dodici righe. Utente:
  funzionamento confermato. Cleanup: 323 report, 25 pressioni e 25 rilasci,
  nessun errore input o risincronizzazione, framebuffer ripristinato.
- Secondo avvio nello stesso boot: Home, Radio/FM, selezione simulata,
  Musica, ritorno tramite mini-player, DAB, Impostazioni e stop. L'utente
  ha confermato leggibilita, risposta corretta e assenza di audio reale.
  Cleanup: 104 report, 13 pressioni e 13 rilasci, nessun errore input.
- Entrambe le uscite tramite TERM: luminosita tornata a 0, nessun processo
  UI residuo, lock rimosso, controller di sicurezza ancora attivo.
  GPIO finali: amp power/unmute bassi, fault alto, speaker e T4B disabilitati,
  reset T4B alto, PCA OE alto. Storage interno non montato, `tainted=0`;
  nessun nuovo errore kernel durante le prove.

La sessione locale Plink e stata terminata dopo `U05_LIVE_END` per chiudere
la cattura; il suo codice di uscita non e un errore della UI o del kernel.
Il gate U05 e chiuso. Audio reale, encoder applicativi, timeout automatico
e integrazione dei servizi restano nelle milestone successive; il test
non qualifica prestazioni sotto carico audio/rete o uso prolungato.

### U06: input comuni e volume visuale

Completata live e approvata dall'utente il 1 ottobre 2026. `core/input.c` traduce encoder
e press/release in intenzioni comuni, senza dipendere da SDL o Linux.
Pressione breve sinistra al rilascio prima di 2000 ms; lunga una sola volta
alla soglia, senza successiva azione breve. Ripetizioni ignorate per i push;
perdita del dispositivo o del focus annulla la pressione pendente.
`core/controls.c` mantiene livello normalizzato 0..100, mute e stati di
alimentazione simulati, separati dai guadagni raw hardware.

La sinistra sposta il focus delle tre card dimostrative o delle righe,
senza avviare il player. La destra regola il livello; il suo push cambia
mute al rilascio. Cambiare volume non annulla mute. Overlay di 1800 ms,
senza spostare la pagina. Standby simulato e arresto simulato fermano il
mock; il primo tocco risveglia e viene consumato, senza autoplay. Backlight,
arresto Linux e sequenze audio reali restano U23/U24/U10.

| Input fisico | Simulatore PC |
| --- | --- |
| Encoder sinistro | Frecce sinistra/destra |
| Encoder destro | Frecce giu/su |
| Push destro | M, pressione/rilascio |
| Push sinistro | Spazio, breve o almeno 2 secondi |

L'adattatore SDL accoda gli eventi prima di consegnarli al thread UI.
Quello Linux identifica `rotary-left`, `rotary-right` e
`RadioNovelli controls` per nome/capacita e imposta CLOCK_MONOTONIC sul
singolo descrittore evdev. Non cambia il DTB. Perdita del flusso o
SYN_DROPPED fermano la prova e annullano gesti pendenti.

Quattro test CTest superati, inclusi i limiti temporali, wrap del timer,
annullamento, volume saturato, mute e risveglio silenzioso. I 90 controlli
SDL/LVGL passano anche nella finestra X11/WSLg, con catture volume,
standby e arresto simulati. Due build ARM identiche:
`49060c5e02d3d3951fc5c0ac9f426a4d152c8866ef27c66a02e68274a1054762`.
Binario statico dopo strip: 919100 byte, SHA-256
`30cc4b612812e395e0b493c5cfb2b50af0880df8db6b03ccfeda9d197dafe81f`
(`radio4g-ui-fixed`). Questi hash includono la correzione del verso sinistro.

Artefatti in `firmware/ui-prototype/artifacts-u06/`; build Linux
`build-u06-arm` e `build-u06-arm-repro` nella stessa workspace U05.
Le sorgenti U05 precedenti sono conservate in
`firmware/ui-prototype/evidence-u05/sources.zip`.
La prova U06 usa il boot RAM U05 ancora attivo, con aggiornamento del solo
eseguibile in rootfs RAM e copia di recupero U05. Il trasferimento seriale
in due parti resta entro il timeout dello strumento esistente; hash delle
parti e hash finale obbligatori prima dell'avvio. Cattura predisposta:
`firmware/evidence/serial/2026-10-01T-ui-u06-live/`.
La cattura comprende prova dei due versi, mute, breve/lunga e cleanup;
`SHA256SUMS.txt` fissa i log dopo la chiusura della sessione locale.

Prima prova live U06: entrambi gli encoder, mute, breve e lunga funzionano;
log con una azione breve e una lunga, senza doppia azione al rilascio.
L'utente conferma tutto salvo il verso della sinistra: orario sposta a
sinistra, da invertire. La destra ha verso corretto. Correzione circoscritta
in `platform/linux_controls.c`: inverte solo il delta dell'encoder sinistro,
senza modificare DTB o adattatore PC. La riprova ha registrato focus
0->1->2->1->0->1->2; l'utente ha confermato il verso corretto e approvato U06.
Entrambe le prove sono terminate senza errori touch/controlli, con framebuffer
e luminosita ripristinati, nessun processo UI residuo, GPIO audio sicuri,
storage interno non montato e `tainted=0`. Nessun nuovo errore kernel.
La chiusura riguarda input e stati simulati, non standby elettrico o audio reale.

### U07: contratto asincrono verificato sul PC

Il player possiede l'intenzione di ascolto e serializza gli adattatori.
La porta audio espone start, stop e poll non bloccanti. Stop invalida il
lavoro precedente; restituisce conferma immediata solo se tutte le risorse
sono gia rilasciate, altrimenti richiede `AUDIO_RELEASED` con il nuovo ID.
Nessun nuovo start prima del rilascio. Durante l'attesa l'ultima selezione
sostituisce quella pendente; stop la annulla. Risposte con ID obsoleto
non modificano lo stato applicativo.

Stati aggiunti: STOPPING e FAULT. Timeout iniziali: 15 s per avvio e 5 s per
rilascio. Un errore di avvio o di riproduzione richiede comunque cleanup;
un rilascio fallito/scaduto blocca nuovi avvii, senza supporre hardware sicuro.
Ogni poll consuma al massimo otto risposte per mantenere limitato il lavoro
nel ciclo UI. Fine stream ferma senza selezionare automaticamente altro.

Prima verifica PC: cinque test CTest superati, inclusi 90 controlli SDL.
Il test asincrono usa un adattatore indipendente con rilascio ritardato e
asserisce che due sorgenti non possiedano contemporaneamente le risorse;
copre cambio multiplo, stop prioritario, risposta obsoleta, timeout con wrap,
errore durante playback, stop fallito e fine stream. Log locale:
`firmware/ui-prototype/u07-test.log`.

Il mock ora permette anche rilascio ritardato e fallimento di rilascio.
Seconda verifica: cinque CTest superati e 96 controlli SDL/LVGL superati
anche su X11/WSLg. Cambio stazione con rilascio lento, navigazione durante
STOPPING e annullamento tramite stop verificati attraverso eventi SDL.
La chiusura della finestra durante playback attende il rilascio asincrono;
il cleanup non dichiara successo se il player mantiene risorse.
Snapshot `output/u07-stopping.png` ispezionato: stato di arresto visibile
nel mini-player, focus distinto dalla sorgente in rilascio. Build ARM
statica riuscita in `build-u07-arm`; log `u07-x11-test.log` e
`build-u07-arm.log` sotto `firmware/ui-prototype/`.

Verifica finale: sei CTest superati. `simulator-fault-exit` forza il
fallimento del rilascio, verifica che navigazione e stop restino utilizzabili,
che un nuovo tocco non avvii altre sorgenti e che FAULT rimanga memorizzato.
Controlla inoltre codice di uscita 1 e messaggio `SIM_CLEANUP_FAILED`,
escludendo esplicitamente un falso `SIM_CLEANUP_OK`. Lo stesso test passa
su X11/WSLg (`u07-fault-x11.log`). Snapshot `output/u07-release-fault.png`
ispezionato: messaggio leggibile nel mini-player, senza troncamenti.

U07 completata nel perimetro del backend simulato. Nessun adattatore
hardware e stato integrato o provato in questa fase. Ogni adattatore futuro
dovra rispettare invalidazione delle richieste, rilascio confermato e
assenza di attivazioni tardive; il filtro degli ID nel player, da solo,
non puo impedire un'azione fisica eseguita da un adattatore scorretto.
Il recupero da FAULT richiedera prova esplicita dello stato sicuro del
servizio; non e previsto un reset automatico dell'errore.

### Riferimenti raster e stile

Prima proposta raster, generata con imagegen e dati dimostrativi:
[Home](ui-wireframes/v1/01-home.png),
[Radio FM](ui-wireframes/v1/02-radio.png),
[Musica microSD](ui-wireframes/v1/03-musica.png),
[Impostazioni](ui-wireframes/v1/04-impostazioni.png).
I [prompt completi](ui-wireframes/v1/prompts.txt) conservano palette, layout,
vincoli e contenuti; la Home e il riferimento visivo comune. Sono proposte
iniziali, non layout pixel-perfect: U02/U03 sono chiuse dagli artefatti e
dalle verifiche descritti sopra, mentre la validazione sul pannello resta aperta.

- Tema unico chiaro: fondo crema, superfici leggermente distinte, arancione
  pastello per selezioni e accenti, testo scuro per mantenere leggibilita.
- Minimalismo contemporaneo, bordi sottili, angoli smussati, ombre quasi assenti.
- Griglia e spaziature coerenti; pochi livelli tipografici, titoli leggibili e
  metadati subordinati. Obiettivo iniziale testo ordinario 20-24 px e bersagli
  touch di almeno 48 px, da validare sul pannello reale nell'uso ravvicinato.
- Icone con testo per navigazione; icone convenzionali per player, con stato
  evidente. Non affidare al solo colore la distinzione fra ascolto e selezione.
- Loghi opzionali, proporzioni uniformi e fallback con nome/frequenza; nessuna
  dipendenza da download di immagini per usare le sorgenti.
- Transizioni brevi e discrete; nessuna animazione continua decorativa.
  Verificare gradienti, contrasto e bordi sul display RGB565, non solo sul PC.
- Stati vuoto, caricamento, errore e disconnessione progettati insieme agli
  stati riusciti. Messaggi brevi in italiano; dettagli tecnici in Diagnostica.

## Milestone atomiche

**U01 completata offline** con le due matrici sopra e il confronto con i
documenti operativi dei moduli. **U02 completata offline** con il wireframe
navigabile e le verifiche descritte sopra. **U03 approvata dall'utente**;
**U04 completata sul PC**, **U05 completata live e confermata dall'utente**,
**U06 completata live e approvata dall'utente**, **U07 completata sul PC**,
**U08 completata live e approvata**, **U09 completata live e approvata**,
**U10 FM/audio collaudata live**, **U11 chiusa live per v1**, **U13 chiusa live per v1**,
**U14 catalogo Web chiusa live per v1**.
U12 e le restanti milestone applicative sono ancora aperte. I metadati RDS
applicativi restano aperti come limite distinto.
**U26 -> U28a completate** come base persistente; U10 FM/audio collaudata.
Ogni milestone si chiude solo con la sua prova;
un mock non chiude un gate live. Le dipendenze indicano prerequisiti, non
impongono di attendere tutte le pagine prima della prima prova sulla radio.

| ID | Risultato circoscritto | Dipende da | Criterio di completamento |
| --- | --- | --- | --- |
| U01 | Matrice requisiti e sorgente/uscita | Nessuna | Per ciascuna funzione: evidenza esistente, integrazione necessaria e gate; FM->BT esplicitamente distinto |
| U02 | Wireframe di tutte le pagine e collegamenti | U01 | Percorsi Home->sorgente, impostazioni e ritorno al player completi, inclusi errori e DAB WIP |
| U03 | Stile e componenti comuni | U02 | Una tavola 1024x600 con card, elenco, selettore, pulsanti, tipografia e stati, revisionata con l'utente |
| U04 | Base LVGL riproducibile sul PC | U03 | Build fissata, Home simulata, navigazione e backend fittizio funzionanti |
| U05 | Prima UI reale su display | U04 | Boot RAM, resa 1024x600, touch orientato e scorrimento senza errori osservabili; nessun nuovo audio automatico |
| U06 | Gestione comune input e volume visuale | U05 | Encoder distinti, mute, pressione breve/lunga senza doppia azione; prova con backend simulato |
| U07 | Contratto UI/backend e transizioni audio | U04 | Esplorare non cambia riproduzione; richieste lente/errori non bloccano UI; un solo proprietario dell'audio |
| U08 | Tastiera e moduli riutilizzabili | U04 | Password inseribili, annullabili e validate; campo visibile e segreti assenti dai log |
| U09 | Pagina Radio con dati simulati | U03,U07 | Carosello, focus/ascolto distinti, metadati opzionali, selettore e DAB inerte |
| U10 | FM reale: ascolto e volume | U05,U06,U07,U09 | Selezione avvia FM, RDS dove disponibile, volume/mute reali e stop con cleanup sicuro |
| U11 | FM: sintonia manuale, ricerca e catalogo v1 | U10 | Chiuso live: slider e card, ricerca nei due versi, ascolto, scansione ordinata all'avvio, aggiornamento dalle Impostazioni e ripresa dopo Stop; timeout/errori provati sul PC senza alterare golden baseline |
| U12 | FM: affinamenti del catalogo | U11 | Chiusa per v1 nel perimetro provato: app e fallback RDS same-tune, update app-only e POR. Strength/stereo non separano qualita e fruscio: catalogo U11 preservato. Filtro e nome RDS valido UI restano gate live non dimostrati |
| U13 | Impostazioni Wi-Fi reali | U05,U08 | Chiuso live per v1: ricerca e lista touch, connessione WPA2, IP/DNS, cleanup e POR; password errata/rete assente verificate solo nei test PC, salvataggio rinviato a U27 |
| U14 | Catalogo Web preinstallato | U09 | Chiuso live per v1: Italia/Roma, scorrimento e pagine Italia, selezione senza audio, stati assente/vuoto/invalido sul pannello; duplicati e dati invalidi provati sul PC; nessun URL inserito dall'utente |
| U15 | Riproduzione Web HTTP/HTTPS, MP3, AAC e HLS sugli speaker interni | U07,U13,U14 | Chiusa per il perimetro v1: varianti e controlli acustici confermati live, errori URL/TLS e perdita rete provati; limiti di ora, formati e sorgenti documentati sotto |
| U16 | Pagina Musica e CD reale | U05,U07 | TOC e selezione traccia sul display, ascolto e stop, disco assente gestito |
| U17 | Controlli CD completi | U16 | Pausa/ripresa, precedente/successiva, seek, repeat/shuffle, fine disco ed eject verificati |
| U18 | Indicizzazione ricorsiva microSD | U05,U07 | Tutti i candidati MP3/WAV in lista unica senza blocchi, omonimi distinguibili, rimozione gestita, mount ro |
| U19 | Player WAV da microSD | U18 | Selezione e controlli player reali, file non supportato/corrotto e rimozione durante ascolto gestiti |
| U20 | Decoder MP3 | U19 | MP3 riprodotti dalla SD con campioni rappresentativi; limiti dei formati documentati |
| U21 | Pairing Bluetooth dal display | U05,U08 | Discovery, bond, connessione, disconnessione e rimozione da UI; nessun profilo ricevente |
| U22 | Matrice audio e priorita Bluetooth Web/CD | U10,U15,U17,U21 | Web/CD->BT ascoltati live e milestone accettata; CD speaker->BT durante Play resta da osservare dopo connessione BlueZ riuscita; quattro uscite descritte, FM->BT bloccata fino a cattura PCM T4B |
| U23 | Display, timeout e standby | U06,U10 | Chiusa live: slider a quattro livelli effettivi, timeout con FM ancora udibile, standby sicuro, primo touch consumato e Home senza autoplay; zero software resta acceso |
| U24 | Arresto ordinato | U23 | Pressione lunga chiude player/servizi e storage in sicurezza; comportamento elettrico osservato e documentato |
| U25 | Data/ora e diagnostica | U05,U07 | Modifica manuale e lettura ora, indicazione attendibilita, stati/errori reali; nessuna prova invasiva automatica |
| U26 | Identificazione storage e recupero | U01 | Partizione app e limiti identificati, bootloader preservato, configurazione di avvio registrata e rescue disponibile; nessun backup richiesto del contenuto app da sovrascrivere |
| U27 | Persistenza delle preferenze | U26,U13,U14,U21,U23 | Collaudata per v1 su p10: r16 riletta dopo POR con hash invariati di app, preferenze e rete, Wi-Fi con IP/DNS, bond e reconnect Beats al primo tentativo, Home silenziosa. Provati dati assenti/corrotti, rete/BT indisponibili e rollback U25; Italia fissa per v1 su decisione dell'utente. Limiti live espliciti sotto; boot RAM ancora possibile |
| U28a | Sistema di sviluppo su eMMC e app aggiornabile separatamente | U26,U05,U06,U07,U09 | Kernel/initramfs/DTB e userspace coerenti, periferiche validate preservate, boot automatico Linux/UI da eMMC ripetuto, aggiornamento seriale e ripristino app persistenti, recupero e arresto da shell verificati |
| U28b | Avvio e arresto del prodotto integrato | U28a,U24,U27 | Home silenziosa con preferenze persistenti, servizi integrati e arresto UI sicuro; recupero praticabile |
| U29 | Integrazione completa v1 | U12,U15,U17,U20,U22,U25,U28b | Matrice funzioni/uscite provata, cambi sorgente e uso contemporaneo rete/audio senza regressioni; indisponibili nascosti salvo DAB |
| U30 | Rifinitura e dimostrazione finale | U29 | Percorso dimostrativo ripetibile, nessun testo troncato, touch accurato, UI reattiva e arresto sicuro; evidenze e limiti aggiornati |

U26 e U28a hanno preceduto la ripresa delle schermate e di U10. U28 e stata
separata in U28a (ambiente di sviluppo) e U28b (prodotto integrato), senza
rinumerare i gate storici. U27 resta dedicata ai dati applicativi: installare
il sistema non dimostra la persistenza di preferenze, reti o bond.
Non modificare le baseline RAM congelate per aggiungervi mount.

### U27: persistenza preferenze, reti e bond — collaudata per v1

Scelte dell'utente: riconnettere automaticamente Wi-Fi e Bluetooth all'accensione;
salvare volume, luminosita, timeout, fuso orario, ultima stazione e posizione
UI; proteggere le password Wi-Fi con accesso locale limitato. La Home resta
silenziosa, senza autoplay, anche se entrambe le connessioni riescono. Per
"posizione UI" si salva la pagina/focus selezionati, ma al POR si mostra Home;
il ripristino della posizione avviene solo su richiesta dell'utente, per non
riaprire un player o avviare audio implicitamente.

Preflight iniziale: Git pulito a `5a7d50c`; la cattura COM8 U27
`firmware/evidence/serial/u27-preflight/` ha riconfermato app `current`,
`previous`, CID `150100384753443452137c5b58e83400`, p10 start `3272704`,
size `716800`, UUID `0d52e73e-cf1f-43d0-a574-ae29aab6fb90`, layout
`radio4g-u28a-v1`, mount `ro`, GPIO sicuri e `tainted=0`. L'ultima cattura U25
`firmware/evidence/serial/u25-title-fix/` registra app `current`
`4a6ecd783401115c0d973d6f49948216fcbf3ac8e56f1d353c1628c5c02ee5aa`,
`previous` `2eb57d429bbe7aae46b41967deb17f3f60c3e2587655e13e702c92ca350b4e4b`,
p10 `/dev/mmcblk2p10` ext4 `ro`, `tainted=0`, GPIO amplificatore sicuri,
`UI_READY ... autoplay=off`. p10 e l'unico target scrivibile; conservare bootloader, p6 rescue e
altre partizioni. Il vecchio ambiente U-Boot e in
`firmware/evidence/serial/u26-u28a-emmc-connected/uboot-environment-before.txt`;
`bootcmd_rescue` avvia p6 e il recupero manuale e
`setenv bootcmd 'run bootcmd_rescue'; saveenv`. Conservare anche la via YMODEM
RAM e gli artefatti U28a archiviati. Il nuovo percorso di boot richiedera
solo `radio4g_path`; la prova corrente lo imposta in RAM, senza `saveenv`.

**Formato e proprieta implementati.** La candidata crea in p10
`/radio4g-data/v1/`, fuori da `/app/releases/`, directory `0700` e file
`0600` root. `preferences.v1` e un record binario a campi a 32 bit little
endian con magic/versione, lunghezza e checksum, che contiene volume,
luminosita, timeout, fuso (Italia o UTC), ultima frequenza FM e posizione UI.
`wifi.v1` e separato e contiene fino a otto reti WPA2 (SSID esadecimale,
password, indice preferito) con gli stessi controlli; nessuna password e
stampata nei log. La protezione scelta e l'accesso locale limitato, non la
cifratura contro chi possiede accesso root o eMMC fisica. BlueZ continua a
scrivere in `/var/lib/bluetooth` nella RAM: `radio4g-data` ne salva un tar
privato nella p10 in due slot con hash SHA-256 e puntatore commutato con
rename, e lo ripristina prima di `bluetoothd`. La p10 non rimane `rw` per
la vita del servizio. Formati futuri devono mantenere un lettore v1 o
operare in sola lettura sulle versioni ignote; U25 rollback ignora questi dati.

**Scrittura e lettura implementate.** Un mutex e un lock file serializzano
le modifiche. I record usano file temporaneo nella stessa directory,
`fsync` del file, `rename` e `fsync` della directory. Le preferenze conservano
la generazione precedente valida; il Wi-Fi non la conserva, per evitare che
una rete dimenticata riemerga da una copia vecchia. I dati assenti/corrotti
portano a default sicuri e il record corrotto non viene sovrascritto. La UI
salva le preferenze dopo 2 s senza variazioni e alla chiusura; una rete dopo
WPA2, IP e DNS validi; Dimentica salva la lista aggiornata. Pair, Connect e
RemoveDevice BlueZ producono una nuova copia dei bond. Non si duplicano le
chiavi BlueZ nei record UI. La Home e immediata e silenziosa, la pagina
precedente si riapre solo con il pulsante esplicito senza avviare audio.

**Mount e lifecycle.** Il writer controlla mount p10 `ro`, CID, settori e
marker layout prima del remount `rw`; poi esegue `sync`, remount `ro` e rilascia
il lock. Errori di scrittura sono segnalati e non dichiarano persistenza.
Il launcher U24 continua a richiedere cleanup UI/audio, p10 `ro`, sync e
smontaggio prima dell'halt. Il riavvio automatico Wi-Fi/BT e annullabile e
non avvia player. Restano da verificare live il remount via syscall, spazio,
I/O, ciclo di arresto con servizi attivi e comportamento a perdita di potenza.

**Bundle e recupero.** `tools/prototype-ui/package-u27.py` ha prodotto
`firmware/ui-prototype/evidence-u27/bundle-r12/`, con app ARM
`e2359c73e285db5de7b173d343993c30098f4f2685e0a7506eef14546a9c2c3e`
e initramfs `2f85d138ea5269db5e7a7a74f275902783c774b149cf8d3d14d9da322d3b1e7f`.
Il packager verifica come base U24 `b2ad3206...ae78`; zImage e DTB mantengono
gli hash U24. Overlay initramfs limitato a `radio4g-app`, `radio4g-bluetooth`
e `radio4g-data`. `stage-u27.sh` verifica identita p10, vecchio trio e hash
del nuovo initramfs, ferma la UI, copia kernel/DTB U24 dalla p10 e installa
il nuovo initramfs nella directory versionata; lo stage
lascia il bootloader invariato. Prima di cambiare `radio4g_path` registrare
il valore live U24, provare il comando temporaneamente e conservare il
ritorno a `/boot/u24-b2ad320644ee`; `bootcmd_rescue` su p6 resta disponibile.
Installare la nuova app solo dopo il boot del nuovo initramfs. Update e
rollback della sola app condividono `/radio4g-data`, senza cancellarlo; il
rollback U25 ignora i record U27 e va collaudato live. Boot RAM senza UUID
p10 usa ancora default volatili.

**Primo stage e boot temporaneo COM8.** Il bundle r6 ha superato la verifica
SHA-256 sulla radio ed e stato copiato in `/boot/u27-489a75c9d7a5`; il
readback di kernel, DTB e initramfs e passato, p10 e tornata `ro` e
`tainted=0`. Dopo POR fisico U-Boot ha mostrato `Reset cause: POR`,
`radio4g_path=/boot/u24-b2ad320644ee` e `bootcmd_rescue` su p6. Un
`setenv radio4g_path /boot/u27-489a75c9d7a5; run bootcmd` senza
`saveenv` ha avviato Linux U27 con p10 `ro` e app U25. Il primo bootstrap
Bluetooth ha fallito prima della disponibilita del generatore casuale;
un secondo avvio del servizio ha dato `U27_SERVICES_READY`. Per questo r6
non e la candidata finale: r7 ritenta in modo limitato la creazione del
machine ID D-Bus. R7 e stata successivamente staged. Nessun
`saveenv` U27 eseguito in quel boot.

**App U27 e prime funzioni live.** Il boot temporaneo r7 successivo al
secondo POR ha dato `U27_SERVICES_READY` al primo avvio, p10 `ro`, nessun
`aplay`, `tainted=0`. L'app r6 `63eada10...3c0b8` e stata installata via
`radio4g-app update` e ha creato `preferences.v1` (`0600` sotto directory
`0700`). Dalla UI l'utente ha connesso Wi-Fi WPA2 con IP `10.99.2.70` e
DNS `10.99.2.23`, aggiornato l'ora da Internet e associato/connesso le
Beats Fit Pro. Sono stati osservati `WIFI_PERSIST committed=1`, snapshot
BlueZ nei due slot, p10 `ro` dopo i commit e Home `autoplay=off`. Il bond
risultava inizialmente `Trusted: no`: l'app r8 imposta esplicitamente il
trust dopo `Pair`, prima dello snapshot. R8 era installata come `current` in quella fase;
per il bond gia creato `bluetoothctl trust` ha dato `Trusted: yes` e un
nuovo snapshot privato `bt-a` e stato registrato. Un riavvio dell'app ha
letto `U27_PREFERENCES loaded=1` e riconnesso il Wi-Fi da credenziali
salvate con IP/DNS. Le preferenze osservate durante la prova includono
volume, luminosita, timeout, ultima FM e pagina UI; la prova del fuso
diverso dal default non e stata effettuata. In quella fase `previous` era r6.

**Rilettura dopo POR della r8/r7.** Dopo stop UI con audio FM attivo,
`UI_AUDIO_CLEANUP release_confirmed=1`, GPIO amplificatore e tuner sicuri,
nessun `aplay`, p10 `ro`, `tainted=0`; `radio4g-app shutdown` ha dato
`U24_SYNC_COMPLETE` e `U24_STORAGE_UNMOUNTED`. Il POR fisico ha mostrato
`Reset cause: POR`. In U-Boot, dopo aver rilevato ancora
`radio4g_path=/boot/u24-b2ad320644ee` e `bootcmd_rescue` su p6, e stato
salvato il solo `radio4g_path=/boot/u27-41710ad8312f` e avviato r7.
Dal nuovo boot COM8: `U27_PREFERENCES loaded=1`; volume 5, luminosita 90,
timeout 120 s, fuso Italia, ultima FM 87,9 MHz; Wi-Fi riconnesso da solo
con IP `10.99.2.70` e DNS `10.99.2.23`, `wifi.v1` con hash invariato;
`U27_BONDS restored=bt-a`, Beats `Paired: yes`, `Trusted: yes`, A2DP-source
disponibile, p10 `ro`, `tainted=0`, Home `autoplay=off`. Il primo tentativo
BT ha preceduto l'attivazione delle cuffie da parte dell'utente; la
connessione manuale successiva e riuscita. La lettura ha anche individuato
un difetto: Home riscriveva subito la pagina non Home salvata. R10 conserva
la pagina fino al comando esplicito Home/Riprendi; il nuovo initramfs
`2f85d138...3b1e7f` ripete in background il reconnect BT per coprire
la disponibilita ritardata delle cuffie. L'utente ha inoltre segnalato
due intestazioni Diagnostica: R10 rimuove quella interna duplicata.
R10 e stata installata come app separata e avviata; il nuovo initramfs
e stato staged in `/boot/u27-2f85d138ea52`, con readback hash,
p10 `ro`, GPIO sicuri e `tainted=0`. La prova successiva e riportata sotto.

**Stato al termine della sessione COM8.** Dopo un nuovo shutdown ordinato e
POR, U-Boot ha salvato il solo `radio4g_path=/boot/u27-2f85d138ea52`;
`bootcmd_rescue` continua a puntare a p6. L'app r10 ha riletto preferenze,
Wi-Fi e bond: SHA-256 di `preferences.v1` identico prima/dopo POR
`ab27094c8a57e4acf846c8b8024896fa9d3a78104872808be6d5e72810d97d7d`,
pagina `PAGE_DETAIL` conservata pur mostrando Home silenziosa, Wi-Fi
con IP/DNS e `U27_BONDS restored`. L'utente ha verificato sul display una
sola intestazione Diagnostica. Un successivo POR ha dato
`U27_RECONNECT attempt=1 result=connected` per le Beats, con
`Paired/Trusted/Connected: yes` e BlueALSA A2DP-source. La prima serie di
retry non aveva connesso le cuffie per un difetto separato: il runner
interno rifiutava 15 s pur accettati dalla CLI (`RC=2`); l'app r11 ha
allineato il limite a 20 s. Una disconnessione controllata e riavvio del
servizio hanno confermato `attempt=1 result=connected`, p10 `ro`, nessun
player e `tainted=0`. Il rollback app r11->r10 e il ritorno r10->r11
hanno superato hash, avvio Home e lettura preferenze, conservando i dati;
il rollback U25 resta da provare.

**Diagnosi Wi-Fi e correzione.** R12 falliva a tratti anche dopo POR:
`wlcore: firmware booted`, poi `wlcore: down`, `WIFI_RESULT action=1
connected=0` e `wlan0` assente. Il polling del netdev fino a 10 s non aveva
risolto. Nella ripresa COM8 `firmware/evidence/serial/u27-resume/`, con Git
inizialmente pulito a `245a63e` e identita p10 riconfermata, r13
`f00e2d0f21590de714a1aeac6d158137a71f37f24623f3b058a74c1c238fbb3c`
e stata installata come sola app. Un riavvio ha riprodotto
`WIFI_STAGE failed=supplicant` subito dopo il boot del firmware WL18xx:
il fallimento precede l'associazione. In `start_supplicant`, `ifconfig
wlan0 up` era limitato a 1500 ms, pur avviando anche il firmware radio.
R14 porta il limite a 6000 ms, sempre annullabile, e registra durata ed
esito senza credenziali. Un avvio live ha misurato `WIFI_IFUP rc=0
elapsed_ms=1590`, oltre il vecchio limite, seguito da IP `10.99.2.70` e
DNS `10.99.2.23`; altri avvii sono riusciti a 1260, 1470 e 1250 ms.
Questa misura sostiene la causa del timeout; il solo ordine dei messaggi
`wlcore` non la dimostrava. U25 usava Wi-Fi soltanto dopo una scelta UI,
quindi non esercitava l'avvio automatico insieme alla Home.

**Release e regressioni della ripresa.** R14
`8964e3f44d0db0f5ab1511f05e97cebcbfdfd70f44e536ee310778e1438fb7d4`
e stata installata come sola app; l'initramfs U27 rimane
`2f85d138ea5269db5e7a7a74f275902783c774b149cf8d3d14d9da322d3b1e7f`
e `radio4g_path=/boot/u27-2f85d138ea52`. La release U25
`4a6ecd783401115c0d973d6f49948216fcbf3ac8e56f1d353c1628c5c02ee5aa`
e stata avviata temporaneamente tramite update app: l'utente ha visto
Home silenziosa; le preferenze U27 sono rimaste intatte e r14 e stata
ripristinata. L'utente ha ascoltato FM e Web con Stop riuscito; Web usciva
dalle Beats (`WEB_OUTPUT bluetooth`, `WEB_CLEANUP safe=1`). Nessun CD era
disponibile per un nuovo ascolto U27; restano le qualifiche live U16/U17/U22.
La suite PC sulla versione sorgente finale passa 39/39 CTest.

Con app fermata, record preferenze e Wi-Fi originali sono stati tenuti
temporaneamente nella stessa p10. Dati assenti e record corrotti di 3 byte
hanno caricato default sicuri senza autoplay e senza sovrascrivere il file
corrotto; gli originali sono stati ripristinati con SHA-256 identici:
`preferences.v1` `ab27094c8a57e4acf846c8b8024896fa9d3a78104872808be6d5e72810d97d7d`,
`wifi.v1` `c4a8d92447649cd06971c989fcdef8065b4f21d1df0b06bfff48e6d0cacd2630`.
Directory root `0700`, file `0600`; nessuna password o chiave di bond
esportata. Con access point disattivato, `ifup` e riuscito ma
`WIFI_STAGE failed=association`, con Home silenziosa, p10 `ro` e
`tainted=0`. Con Beats nella custodia, BlueZ ha mostrato `Connected: no`.

**Reconnect Bluetooth.** Durante la prova con cuffie indisponibili,
`bluetoothctl connect` restituiva talvolta exit 0 stampando
`Failed to connect: org.bluez.Error.InProgress br-connection-busy`:
il vecchio helper lo segnava erroneamente come successo. R15 ha richiesto
un messaggio positivo; con cuffie nella custodia ha registrato quattro
`result=retry` e `result=unavailable`, coerenti con `Connected: no`.
Quando BlueZ completa il link dopo una risposta `InProgress`, il solo
messaggio di `connect` puo invece essere negativo mentre `Connected: yes`.
R16 verifica con un comando limitato `bluetoothctl info` lo stato reale
del dispositivo dopo ogni tentativo. Il test ARM/QEMU con CLI simulata
passa nei tre casi errore, successo immediato e connessione completata
dopo `InProgress`. R16 e installata come sola app da
`firmware/ui-prototype/evidence-u27/bundle-r16/`, SHA-256
`9116a929b7951ea4fed2a0f26f09eca4022c895a01d6fe3f935c349460a74154`;
`previous` e r15, p10 `ro`, `tainted=0`. Il primo riavvio r16 ha ottenuto
Wi-Fi IP/DNS ma ha trovato le Beats ancora non raggiungibili: erano nella
custodia e l'utente era assente. Un ulteriore tentativo ha registrato
`result=unavailable`, senza falso successo. R16 e stata fermata con
`preferences.v1` SHA-256
`1ef00f4a6ef172620a3ae8c3d9f202604392fbea54fdd7dbb360c4942bae79ac`,
`wifi.v1` invariato, GPIO tuner/amp sicuri, nessun `aplay`, p10 `ro` e
`tainted=0`; `radio4g-app shutdown` ha dato `U24_SYNC_COMPLETE` e
`U24_STORAGE_UNMOUNTED`, poi Linux halted.

**POR conclusivo della r16, 7 ottobre 2026.** Con le Beats disponibili,
la cattura COM8 mostra `Reset cause: POR`, autoboot non interrotto da p10
e `UI_READY ... autoplay=off`; l'utente conferma il buon funzionamento
dopo l'avvio. Identita p10 confermata:
CID `150100384753443452137c5b58e83400`, settori `3272704`/`716800`,
layout `radio4g-u28a-v1`. `current` resta r16 con SHA-256
`9116a929b7951ea4fed2a0f26f09eca4022c895a01d6fe3f935c349460a74154`,
`previous` r15. `U27_PREFERENCES loaded=1` e rilettura binaria danno volume
5, luminosita 90, timeout 120 s, fuso Italia, ultima FM 88,1 MHz e
posizione UI salvata; SHA-256 preferenze
`1ef00f4a6ef172620a3ae8c3d9f202604392fbea54fdd7dbb360c4942bae79ac`
e Wi-Fi `c4a8d92447649cd06971c989fcdef8065b4f21d1df0b06bfff48e6d0cacd2630`
identici a prima del POR. `WIFI_IFUP rc=0 elapsed_ms=1590` e
`WIFI_CONNECTED ip=10.99.2.70 dns=1`, resolver `10.99.2.23`.
`U27_RECONNECT attempt=1 result=connected`; BlueZ conferma Beats
`Paired: yes`, `Trusted: yes`, `Connected: yes` e BlueALSA espone
`A2DP-source`. Nessun `aplay`, amplificatore disattivo, p10 `ro`,
`tainted=0`. Questo chiude il gate di persistenza e reconnect U27 per v1;
la radio e rimasta accesa in Home per l'uso normale. Un controllo successivo
ha visto `Connected: no`; l'utente ha confermato di aver riposto le Beats
o averle usate con un altro dispositivo dopo il gate. Lo snapshot bond
attivo `bt-a` supera `sha256sum -c bond.sha256`.

**Limiti del collaudo v1.** L'utente ha scelto Italia fissa come fuso
v1: la selezione UTC non e visibile nella pagina Data e ora e non viene
dichiarata verificata. CD non e stato riascoltato per assenza disco.
Password Wi-Fi errata, Dimentica e fault ENOSPC/I/O eMMC sono coperti
solo da test PC o restano da indurre live; non inferire la loro riuscita
dalla connessione normale. Le catture precedenti sono in
`firmware/evidence/serial/u27-preflight/` con `MANIFEST.sha256`; la nuova
cattura COM8 e in `firmware/evidence/serial/u27-resume/` con manifesto
SHA-256. Conservati bootloader, p6 rescue, baseline RAM/U24 e altre
release p10. I limiti citati non sono prove positive; l'utente ha chiesto
di chiudere U27 con questo gate di reconnect riuscito. Se il difetto Wi-Fi
ricompare, il test discriminante piu semplice e confrontare `WIFI_IFUP rc`
e durata con lo stato di `wpa_supplicant`, senza attribuirlo al solo driver.

La matrice U22 descrive FM/CD/SD/Web per quattro uscite. L'app abilita
Web/CD->BT oltre ai percorsi speaker gia presenti; entrambe le coppie sono
state ascoltate live con Beats Fit Pro. Le altre nuove coppie restano
disabilitate. FM analogica verso speaker/cuffie non dimostra acquisizione
digitale e invio A2DP: la coppia FM->BT rimane bloccata.

## Verifica, evidenze e prossima decisione

Prima dei test live preservare UART5 PIO, compat time32, TinyALSA SYNC_PTR,
attese T4B, routing e sequenze power/fault/unmute della golden baseline.
Le nuove integrazioni non riducono il valore delle prove FM/audio gia riuscite.
Registrare firmware, build, log e dati riservati sotto `firmware/`, fuori Git.

Per ogni gate live annotare qui lo stato della milestone e aggiornare il
documento del modulo coinvolto e la matrice periferiche con il solo risultato
osservato. Verificare cleanup e `tainted=0`; dopo introduzione della persistenza
il criterio storage diventa chiusura/sync/smontaggio sicuri secondo la fase,
senza riscrivere retroattivamente i criteri delle prove RAM.

Confidenza alta sui requisiti raccolti, sui percorsi periferici citati e sui
gate UI U05/U06/U08/U09 verificati sull'unita. U10 FM/audio e verificata
dalla UI anche dopo POR: ascolto, volume, mute e Stop; metadati RDS UI
restano non verificati.
Restano da dimostrare prestazioni UI sotto carico, combinazioni audio, spegnimento elettrico,
affidabilita della persistenza e attendibilita dell'ora dopo perdita alimentazione.
U26/U28a ha installato Linux su p10, verificato l'autoboot da POR e
l'aggiornamento seriale separato dell'app con rollback. U10 FM/audio
e stata poi verificata senza promuovere RDS UI o altre funzioni aperte.
Per U01-U04 non e stata eseguita alcuna nuova prova hardware.
U05 ha chiuso il primo gate display/touch. Dopo U06, il test di integrazione
discriminante resta scorrimento/touch mentre FM e volume reali funzionano in U10.

### U14: catalogo Web, dalla preparazione PC alla prova live

Decisione dell'utente: nessun URL da digitare sulla radio; catalogo italiano
preinstallato nel backend, con selezione dedicata a Roma. Gli editor catalogo
nei wireframe storici U02 sono superati da questa decisione.
Lo script [prepare-web-catalog.py](../../../tools/prototype-ui/prepare-web-catalog.py)
acquisisce le voci IT da [Radio Browser](https://api.radio-browser.info/),
conserva la sorgente e genera JSON normalizzato, senza contattare gli stream.
Snapshot e catalogo candidato sono in `firmware/ui-prototype/catalog-web/`.
Il risultato distingue controlli della directory e verifica sul dispositivo;
non promette completezza di tutte le emittenti italiane. Deduplica gli URL
esatti, mantenendo le varianti di stream per successiva revisione sul PC.
La selezione Roma richiede verifica delle emittenti, non il solo nome della regione.
In questa prima preparazione restavano U14 per integrazione backend/UI e
U15 per decoder e ascolto reale; gli esiti successivi di U14 sono sotto.

Prima acquisizione: 1861 voci, 1617 URL distinti validi sintatticamente;
1531 con controllo positivo dichiarato dalla directory, nessuno collaudato
sulla radio. Ricostruzione offline e unicita URL verificate.
La [selezione Roma iniziale](../../../tools/prototype-ui/catalog-roma.json)
include Dimensione Suono Roma e Radio Rock 106.6 con fonti ufficiali;
e una base da ampliare, non un elenco completo delle emittenti romane.

**U14 implementata offline; gate sul pannello ancora aperto.** Il backend
`services/web_catalog.c` carica lo snapshot locale compilato nella sola app
da `compile-web-catalog.py`, che riusa la normalizzazione dello script sopra.
Sono inclusi 1617 stream, con 1531 controlli positivi dichiarati dalla directory
e zero stream verificati sulla radio. Roma comprende soltanto i due ID della
selezione documentata; il campo regione non assegna appartenenza a Roma.
Il catalogo originale resta sotto `firmware/ui-prototype/catalog-web/`.

La pagina Web espone Italia/Roma, elenco verticale scorrevole a pagine di
24 righe, selezione e dettaglio. Questa implementazione sostituisce il
carosello Web proposto con un elenco paginato per limitare gli oggetti LVGL
anche con l'intero catalogo; FM mantiene il carosello esistente. Posizione
e pagina sono conservate separatamente per Italia/Roma nella sessione.
La selezione e separata dal player: non apre stream, non avvia un mock audio
e non interrompe l'eventuale sorgente gia in ascolto. La UI indica che
l'ascolto Web non e disponibile e che gli stream non sono verificati sul
dispositivo. Nessun URL o editor e mostrato sul display.

Il formato interno versionato ammette al massimo 10000 righe/4 MB, rifiuta
struttura e UTF-8 invalidi, scarta duplicati per ID/URL e righe senza nome,
ID o URL HTTP(S) valido. Metadati secondari assenti sono ammessi. Un file
assente, vuoto o invalido produce uno stato esplicito senza dati dimostrativi
di ripiego. Il caricamento avviene all'avvio; durante esplorazione e selezione
non ci sono letture di file, rete o attese hardware. Il font attuale e Latin-1:
i caratteri non coperti sono sostituiti con `?` nel solo asset visualizzato;
lo snapshot originale e conservato. Nomi uguali con URL diversi restano
varianti distinte, non sono dichiarati automaticamente duplicati editoriali.

Verifiche **solo PC**: 20 test CTest, comprese regressioni FM/Wi-Fi,
normalizzazione, selezione Roma indipendente dalla regione, catalogo completo,
limite 10000 righe, duplicati, campi assenti, UTF-8/struttura errati e file
assente. Il simulatore SDL/LVGL verifica swipe senza selezione involontaria,
cambio pagina, ultima pagina, ritorno Home, mantenimento dello scorrimento,
selezione senza richieste audio e stati assente/invalido/vuoto. Snapshot RGB565
ispezionati sul PC; parser provato con ASan/UBSan. Build ARM statica riuscita.
Artefatti, log, sorgenti e manifesto: `firmware/ui-prototype/evidence-u14/`.
Binario finale offline SHA-256:
`bf95bbee098e54764dd78f90c3004f4748de855a252b317d47b70ec0cd6c52b7`.
Questa revisione finale non e stata trasferita alla radio.
Queste prove non certificano fluidita o resa sul pannello reale. Il warning
gia presente TinyALSA/glibc `dlopen` resta nel link statico; nessun nuovo
percorso plugin audio e stato introdotto.

Prima del rinvio delle prove, COM8 aveva osservato Linux 6.18.52, U13
`a5e3dd70...85db35`, p10 `ro`, GPIO sicuri e `tainted=0`. Lo stop U13
ha restituito 0 con rilascio Wi-Fi/audio confermato. La prima candidata
U14 `6f51cf00be23b87eb7ff6f3c4265e55edb5148192e86fd5268f4edf5084a87ac`
(1230864 byte) era arrivata esclusivamente in `/tmp` via XMODEM con hash
confermato. **Nessun update persistente o avvio U14 eseguito.** La sessione
si e chiusa; lo stato attuale della radio non e deducibile da quella cattura.
Evidenza: `firmware/evidence/serial/u14-web-ui-live/`. Per richiesta
dell'utente il completamento corrente e solo PC; non promuove U14 live o U15.

#### Ripresa seriale U14 preparata, non eseguita

1. Ricostruire con `build.sh` e `build-linux.sh`; il parametro CMake
   `RADIO_WEB_SOURCE` permette un altro snapshot locale. Gli aggiornamenti
   Roma si preparano nel JSON sul PC. Il catalogo compilato viaggia nel binario:
   update e rollback della sola app includono automaticamente gli stessi dati.
2. Aprire una nuova cattura COM8 e verificare stato reale, identita app,
   p10 `ro`, un solo boardctl, GPIO amp/T4B/speaker sicuri e `tainted=0`.
   Se l'app e attiva, fermarla con `radio4g-app stop` e verificare il cleanup.
   Non presumere presenti i file `/tmp` della sessione precedente.
3. Trasferire il binario finale da `evidence-u14/` con `push-xmodem`, rileggere
   SHA-256 e confrontarlo con `SHA256SUMS` locale. Registrare `current` e
   `previous`, quindi `radio4g-app update /tmp/radio4g-ui-u14 HASH`, controllare
   codice 0, hash della release, p10 tornata `ro`, GPIO e `tainted=0`.
   Avviare con `radio4g-app start`; attendere `WEB_CATALOG ... count=1617
   roma=2` e `UI_READY U14`. Kernel/initramfs/DTB non vengono aggiornati.
4. Richiedere touch: Home -> Web, swipe Italia, pagina successiva/precedente,
   scelta emittente, Roma e scelta delle due emittenti, Home -> Radio -> Web.
   Verificare selezione conservata e navigazione reattiva senza ascolto Web.
   La scansione FM silenziosa esistente puo aggiornare la UI durante il gesto;
   questo e un controllo mirato, non una nuova qualifica completa FM.
5. Dopo stop/cleanup e nuovo preflight, provare gli stati con override temporaneo
   `RADIO_WEB_CATALOG=/tmp/u14-catalog-test radio4g-app start`: percorso assente,
   file contenente solo `RADIO4G-WEB-1` e newline (vuoto), file malformato
   (invalido). Creare solo file in RAM; non modificare l'asset persistente.
   Ogni avvio richiede verifica sul pannello e stop con cleanup prima del
   successivo. Infine avviare senza override per ritrovare il catalogo incluso.
6. Controllare stop, GPIO sicuri, p10 `ro` e `tainted=0`. Il recupero e
   `radio4g-app rollback` seguito da `start`, con hash della precedente U13
   riletto. Un problema U14 richiede rollback, non reinstallazione Linux.

Confidenza alta nell'integrazione offline; risposta touch e aggiornamento U14
persistente restano da osservare. Il prossimo test discriminante e la prova
Italia/Roma sul pannello dopo update app-only. Il vecchio editor U02 e la
proposta di carosello Web non descrivono questa candidata; completezza Roma,
stream, decoder, buffering e ascolto restano fuori dalla verifica U14.

**Ripresa live successiva, 5 ottobre 2026:** cattura COM8 avviata prima del
POR (`firmware/evidence/serial/u14-web-ui-install/`). U-Boot ha riportato
`Reset cause: POR`; Linux 6.18.52 si e avviato da p10 `ro` con U13
`a5e3dd70...85db35` attiva. Preflight: `tainted=0`, un solo boardctl,
amplificatore/speaker sicuri. La scansione FM silenziosa era attiva; lo stop
U13 ha restituito 0, `UI_WIFI_CLEANUP release_confirmed=1`,
`FM_SCAN_CLEANUP safe=1 complete=0 cancelled=1 failed=0`,
`UI_AUDIO_CLEANUP release_confirmed=1`, T4B e amplificatore spenti, p10 `ro`.

Il **binario finale** `bf95bbee...52b7` (1230864 byte) e stato trasferito
via XMODEM in `/tmp` e verificato sul target con SHA-256. `radio4g-app update`
ha restituito 0; la release `current` e ora U14 con hash riletto corretto,
`previous` e U13 `a5e3dd70...85db35`; p10 e tornata `ro`, `tainted=0`.
`radio4g-app start` ha restituito 0; il log live riporta
`WEB_CATALOG status=0 count=1617 roma=2 skipped=0 device_verified=0` e
`UI_READY U14 ... autoplay=off`. Questa e una verifica live di installazione,
caricamento del backend e avvio UI, **non** ancora del percorso visivo/touch.
Al momento della verifica non era arrivata alcuna selezione `WEB_SELECTED`;
l'app U14 e stata lasciata attiva in attesa della prova dell'utente, con
`tainted=0`. Non attribuire il vecchio trasferimento in `/tmp` della sezione
precedente a questo binario finale. Stati assente/vuoto/invalido restano
provati sul PC; la loro prova sul pannello e ancora da effettuare. U15 resta
aperta e nessuno stream e stato contattato.

**U14 chiusa live per v1** nella successiva prova touch, cattura
`firmware/evidence/serial/u14-web-ui-touch-resume/`. L'utente ha confermato
elenco Italia leggibile e reattivo, scorrimento, pagina successiva e precedente,
selezione di una voce e ritorno a Roma senza blocchi. La console ha registrato
selezioni delle due emittenti Roma (`d5e27912...` e `24c13b56...`) e di una
voce Italia (`c88534de...`), ciascuna con `device_verified=0` e
`playback=unavailable`; la riproduzione non e stata attivata. Le due voci Roma
occupano una sola pagina, percio il cambio pagina e stato provato su Italia.
L'utente ha riferito connessione Internet attiva durante la prova: non e
una prova stream Web. Nessuna pretesa di completezza delle emittenti romane.

Per i tre stati di errore, l'app e stata fermata e riavviata con override
temporanei in `/tmp`, senza modifica della release persistente. Il backend
ha riportato rispettivamente `WEB_CATALOG status=2` (assente), `status=1`
(vuoto) e `status=3` (invalido), tutti con `count=0`; l'utente ha confermato
su display i messaggi corrispondenti e il ritorno alla Home. Ogni stop ha
restituito 0 con `UI_WIFI_CLEANUP release_confirmed=1`,
`UI_AUDIO_CLEANUP release_confirmed=1`, framebuffer ripristinato e nessun
errore input. Dopo la prova, i file temporanei sono stati rimossi e l'app
U14 inclusa e stata riavviata: `count=1617 roma=2 skipped=0`, p10 `ro`,
`tainted=0`, GPIO amplificatore/speaker sicuri. La scansione FM silenziosa
e ripartita e ha terminato con `FM_SCAN_CLEANUP safe=1 complete=1 failed=0
count=25`; il numero indica candidati non verificati all'ascolto, non una
nuova misura di qualita FM. Stato finale: UI U14 attiva, nessun
supplicant/DHCP, un solo boardctl, T4B e amplificatore spenti, speaker
disattivati, p10 `ro`, hash della app corretto e `tainted=0`. Non e stata
ripetuta la qualifica FM U11.

Confidenza alta per caricamento, navigazione e selezione U14 nel percorso
provato. Duplicati, formato errato e limite di 10000 voci restano test PC;
non sono stati iniettati cataloghi grandi o corrotti sul pannello oltre ai
tre stati vuoti. Il prossimo discriminante per U15 e uno stream noto,
con formato dichiarato, ascolto udibile e stop/cleanup dopo buffering.

### U15: prima release MP3 HTTP, poi estensione FFmpeg chiusa per v1

Il 5 ottobre 2026, cattura COM8 `firmware/evidence/serial/u15-web-stream/`:
preflight Linux `6.18.52-radionovelli-ram6-time32`, hash U14
`bf95bbee098e54764dd78f90c3004f4748de855a252b317d47b70ec0cd6c52b7`,
p10 `ro`, un solo boardctl, GPIO amp/speaker/T4B sicuri e `tainted=0`.
Wi-Fi inizialmente connesso; lo stop U14 ha restituito 0 e confermato
rilascio Wi-Fi/audio, senza errori input. Non e una nuova qualifica U13.

Trasferita la sola app via XMODEM, 1694728 byte, SHA-256 host e target
`2cc2a55072ec59c089acfbe98a209dce6ebf02b9fca6337bddd5229da053baff`.
`--version` eseguita sul target; update e start entrambi 0. Hash della
release riletto, p10 tornata `ro`, `tainted=0`; `previous` e U14
`bf95bbee...52b7`, mentre la release U13 resta conservata. Nessun
aggiornamento di Linux/kernel/initramfs/DTB o bootloader.
Avvio osservato: `UI_READY U15 ... autoplay=off`, catalogo 1617/2 caricato.
L'override volatile `RADIO_WEB_FOCUS_ID` ha selezionato senza playback
`c74405f4-c260-48f6-9074-88df76c4b18b`, Radio Rock Roma, variante MP3
del catalogo Italia; non modifica la selezione Roma di due voci.

La candidata espone MP3 Layer III via HTTP, 44,1/48 kHz, mono duplicato
o stereo, PCM S16_LE sugli speaker interni. HTTPS, AAC, HLS, playlist e
metadati ICY intercalati non sono supportati. Sono limiti del codice,
non formati gia qualificati sulla radio. Verifiche PC dello stream e test
offline sono separati in `firmware/ui-prototype/evidence-u15/`;
non attribuirli al dispositivo. La directory continua a dichiarare soltanto
il proprio controllo, con `device_verified=0`.

**Prima release U15 quasi completa**, su conferma dell'utente: audio udito per alcune
emittenti e pulsante Ascolta disabilitato per altre. Il pulsante e abilitato
solo per URL HTTP e codec dichiarato MP3: il suo stato disabilitato indica
un limite di supporto, non un tentativo di rete fallito. Non tutte le 1617
voci sono riproducibili con questa candidata.

La cattura registra tre percorsi con HTTP 200, decoder e scritture PCM:

| Voce del catalogo | ID | Formato osservato | Frame PCM prima del cleanup |
| --- | --- | --- | ---: |
| GR Ultima Ora | `a717be48-bebb-4d1d-b7fd-215c976f5856` | MP3 stereo 48 kHz, 192 kbit/s | 701440 |
| House Station Radio | `39f55ddf-ccb9-42bc-884e-e4053b0d0a7d` | MP3 stereo 44,1 kHz, 128 kbit/s | 2435072 |
| INmyradio - Discosauro | `964311be-0601-11e8-ae97-52543be04c81` | MP3 stereo 44,1 kHz, 128 kbit/s | 232448 |

L'utente conferma ascolto su alcune stazioni senza nominarle singolarmente:
non attribuire una conferma acustica distinta a ogni riga. Radio Rock Roma,
scelta e verificata sul PC, risulta selezionata ma non avviata nel log live.
Due avvii di GR Ultima Ora sono stati annullati prima della conferma HTTP,
con zero frame PCM e cleanup sicuro. I tre percorsi PCM sono terminati con
`WEB_CLEANUP safe=1 failed=0 cancelled=1`; registrate variazioni volume nei
due versi, raw 2..6. Questo prova applicazione dei controlli, non una misura
acustica del guadagno. Navigazione/selezione di altre voci durante playback
osservata senza avvio implicito.

Verifica finale: nessun ascolto attivo, GPIO amp/speaker/T4B sicuri, p10 `ro`
e `tainted=0`; UI e Wi-Fi lasciati attivi. U11/U13 non riqualificate.
Confidenza alta sul percorso Web->PCM->speaker interni effettivamente
ascoltato e sul cleanup osservato; nessuna promozione di speaker esterni,
cuffie o Bluetooth. Restano per la chiusura completa: conferma mute/unmute,
Stop specificamente durante buffering (gli annullamenti osservati erano
prima di HTTP), URL irraggiungibile e perdita rete indotti live. Questi
ultimi scenari restano coperti solo dai test PC. Il prossimo test
discriminante e Ascolta/Stop durante buffering su una voce gia udita,
seguito da mute/unmute e perdita rete controllata.
Recupero: `radio4g-app rollback` e `radio4g-app start`, verificando hash U14.

Ripresa COM8 in `firmware/evidence/serial/u15-web-final-tests/`: stessa app
`2cc2a550...3baff`, Linux/hash/p10 `ro`, un boardctl e `tainted=0` riconfermati.
Su Is Now Radio (`6c570b2b-7c25-11ea-8a3b-52543be04c81`) osservati due
annullamenti dopo HTTP 200, MP3 stereo 44,1 kHz/192 kbit/s e stato buffering:
entrambi zero frame PCM, `safe=1 failed=0 cancelled=1`. Un avvio intermedio
ha scritto 91136 frame PCM prima di Stop con lo stesso cleanup sicuro.
Stop durante buffering e quindi osservato dal backend; la conferma acustica
specifica e mute/unmute restano da raccogliere. INmyradio - Network Satellite
(`96431015-0601-11e8-ae97-52543be04c81`) ha restituito due volte `curl=1`,
HTTP 0 e zero frame, con stato errore e cleanup `safe=1`: errore di trasporto
osservato, non prova di URL irraggiungibile o perdita rete.

Nella stessa ripresa, Italia Music Live Radio
(`1344cee5-6376-4a7b-b6b6-c26cd94418a1`) ha raggiunto PCM MP3 stereo
44,1 kHz/128 kbit/s. Pressione destra: `muted=1 raw=0`, poi
`muted=0 raw=4`; Stop dopo 865280 frame con cleanup sicuro. L'utente
conferma che tutto funziona correttamente, rispondendo alla richiesta di
mute/unmute e silenzio dopo Stop durante buffering: questi controlli
sono ora confermati anche all'ascolto. La risposta comprendeva una proposta
condizionale di spegnere l'hotspot, ma non specifica se sia stata eseguita;
non basta per promuovere la perdita rete. Un successivo avvio della stessa
voce e terminato per errore network-or-format con zero frame e `safe=1`,
mentre gli stati Wi-Fi continuavano a riportare connected=1. La causa
remota non e dimostrata. Residui live: URL irraggiungibile controllato e
perdita rete durante playback, con confronto dello stato UI e cleanup.



#### Estensione U15 FFmpeg: HTTPS/AAC/HLS chiusa per v1

Preparata il 5 ottobre 2026 dopo verifica Git: la milestone precedente e
gia nel commit `d94d09f`; checkout iniziale pulito. La release installata
resta inizialmente `2cc2a550...3baff`, rollback U14 `bf95bbee...52b7`.
La nuova build app-only usa FFmpeg 8.0.3 e mbedTLS 3.6.7 statici nel
processo `--web-decode` dello stesso eseguibile. Si conserva l'isolamento
del decoder, il worker PCM, TinyALSA SYNC_PTR e il cleanup hardware U15.
Nessuna modifica kernel/initramfs/DTB, bootloader o altre partizioni.

Codice e limiti della build (le qualifiche acustiche sono riportate sotto):

- MP3 Layer III e AAC-LC/HE-AAC v1/v2, mono/stereo 8..96 kHz;
  ADTS, MP4/fMP4, MPEG-TS e HLS classico master/media. Decoder video,
  encoder, Ogg/Vorbis/Opus e protocolli locali non abilitati. HLS cifrato,
  DRM, LL-HLS e selezione adattiva non supportati. Le dipendenze interne
  del demuxer HLS includono AC3/EAC3, ma i relativi decoder non sono presenti
  e la whitelist dei formati non li espone come stream diretti.
- Probing sui dati; il codec dichiarato dal catalogo non disabilita Ascolta.
  Anche segmenti con suffisso opaco sono provati. HLS risolve URL relativi,
  rinnovi e discontinuita; sceglie la variante audio supportata con minor
  banda dichiarata, altrimenti la prima, senza cambio adattivo. La fase di
  probing puo leggere piu varianti prima della selezione.
- Conversione a PCM stereo S16_LE 48 kHz; guadagno fisso 0,5 prima della
  conversione intera per lasciare circa 6 dB di margine. Nessun AGC.
  Cambi frequenza/canali ricreano il resampler e scartano la sua breve coda:
  non si promette continuita gapless. Canali >2 e profili AAC diversi dai
  tre richiesti sono rifiutati. Livello finale da ascoltare sulla radio.
- Ring PCM 384000 byte, pacchetti <=1152 frame, prebuffer 1 s;
  processo decoder con spazio virtuale massimo 128 MiB, singola allocazione
  FFmpeg <=16 MiB, probe 64 KiB/64 pacchetti. Timeout rete 5 s,
  watchdog worker 8 s senza PCM e limite avvio 20 s. Stop spegne hardware,
  chiude PCM, termina e raccoglie il figlio prima del rilascio; nessun
  reconnect o autoplay. CPU/RSS decoder e durata massima ciclo UI sono
  registrate, ma non equivalgono a una misura touch-to-photon.
- Errori distinti per formato, URL irraggiungibile, TLS, ora incerta e
  interruzione stream/rete. La fine di uno stream finito e trattata come
  interruzione radio; non viene inferita una disconnessione Wi-Fi dal solo EOF.

HTTPS verifica catena, validita temporale e hostname, inclusi redirect e
URL annidati HLS. La patch locale rende obbligatoria la verifica mbedTLS;
nessun `verify=0`. Le CA Mozilla del 25 settembre 2026 sono incorporate
nel binario (MPL-2.0): aggiornare archivio/hash in `prepare-web-deps.py`
e `cmake/web.cmake`, ricostruire e usare il normale update/rollback app.
La copia temporanea CA e subito scollegata dal filesystem e resta tramite
fd, quindi scompare anche dopo SIGKILL. Nessun asset persistente separato.
Fonte: [CA curl/Mozilla](https://curl.se/docs/caextract.html).

Non si presume RTC o NTP qualificato. Per ogni boot, da console seriale
di manutenzione, eseguire `/persist/app/current/radio4g-ui --web-trust-time
EPOCH_UTC_CORRENTE`, usando l'ora verificata del PC e rileggendo `date -u`.
Il marker in `/run` contiene boot ID e tempo monotono, scade dopo 24 ore
e viene rifiutato per salto dell'orologio >5 s. Dopo POR HTTPS mostra
"Ora da verificare per HTTPS" finche non viene fornita questa attestazione.
Questo e un limite esplicito del prototipo, non una chiusura di U25/RTC.

### RTC: prova live e integrazione OS

Prova seriale del 6 ottobre 2026, radio gia accesa, senza reboot:
Linux `6.18.52-radionovelli-ram6-time32` espone `CONFIG_RTC_LIB=y` ma
`# CONFIG_RTC_CLASS is not set`; `/dev/rtc*` e la classe RTC sono assenti.
Questo corregge l'interpretazione precedente di semplice mancato caricamento:
nel kernel persistente osservato il sottosistema non e abilitato. Il binding
storico PCF85063 e confermato dal log vendor del 2 settembre (`0-0051`),
non dal kernel corrente.

Sonda riproducibile: [rtc-probe.sh](../../../tools/ram-test-6.18/common/rtc-probe.sh).
Usa soltanto I2C0 `0x51`, rifiuta un device gia posseduto dal driver, non
esegue scansioni/reset e non modifica allarmi/calibrazione. La sequenza
STOP/scrittura calendario/ripartenza segue il
[driver Linux 6.18](https://github.com/torvalds/linux/blob/v6.18/drivers/rtc/rtc-pcf85063.c).
La sonda e diagnostica, non un servizio di avvio; `set` scrive solo l'RTC,
`sync` legge l'RTC e imposta Linux solo senza OS/STOP e con data plausibile.

Risultati live:

- letture iniziali: CTRL1=0, OS=128, 2000-01-01; secondi avanzati di tre
  secondi in tre secondi; Linux fermo alla data 1970 con uptime in avanzamento;
- sonda trasferita in `/tmp`, SHA-256 PC/radio identico
  `4f3338d16c3a2c52de042f98709e952dbf849af4adbe1b9268cb87546338f022`;
- `sh /tmp/rtc-probe.sh set 1791306403`: scritto 2026-10-06 17:06:43 UTC,
  riferimento tool orario UTC concorde col PC al secondo, senza attestazione
  NTP del PC (servizio Windows Time non attivo); OS=0, CTRL1=0, exit 0;
- dopo tre secondi `sh /tmp/rtc-probe.sh sync`: RTC e Linux entrambi
  epoch `1791306406`, exit 0; successivo confronto entrambi 17:06:54 UTC;
- controllo dopo 76 secondi dalla scrittura: RTC 17:07:59, Linux 17:07:58,
  OS=0; scarto di un secondo compatibile con la risoluzione della copia
  software, non una misura di deriva;
- p10 sempre `ro`, `tainted=0`. Nessuna modifica a kernel/DTB/app o eMMC.

Cattura: `firmware/evidence/serial/rtc-live-test/`, manifesto SHA-256 locale.
Confidenza alta su accesso, avanzamento, scrittura e copia RTC -> OS nella
sessione; nessuna misura di deriva o prova elettrica della batteria.
Al successivo avvio da POR, dopo spegnimento sicuro e riaccensione dell'utente,
la prima lettura senza riscrittura e stata
`00 00 00 00 98 00 00 01 06 01 00`: 2000-01-01 00:00:18, OS=1.
La data impostata non e stata conservata nel ciclo osservato; Linux e al 1970.
Cattura: `firmware/evidence/serial/rtc-kernel-live/`. Questo non identifica
la causa elettrica e non dimostra l'assenza o il guasto della batteria.

Il passo kernel e stato completato sotto. Resta aggiornare l'app per usare
l'ora OS con origine/validita verificata e prevedere una fonte di rete quando
l'RTC perde alimentazione. Il marker manuale HTTPS attuale non e promosso o
aggirato da questa prova.

Build RTC isolata: `tools/prototype-ui/persistent/prepare-rtc-source.sh`,
`check-rtc-baseline.sh`, `build-rtc.sh` e `verify-rtc.py`. Il controllo ricompila
la configurazione originale e pretende lo SHA-256 del kernel installato:
il primo tentativo ha individuato `ipu-csi.o` diverso per il generatore
diagnostico ram23 nei sorgenti condivisi. La candidata iniziale e respinta,
trasferimento RAM interrotto, nessuna installazione. La copia isolata rimuove
quel diagnostico; i sorgenti camera condivisi restano invariati.
La candidata abilita classe RTC, PCF85063 built-in, hctosys su `rtc0` e
interfacce device/sysfs/proc; SYSTOHC automatico resta disabilitato. DT derivato
dal binario ram13q: solo nodo I2C0 `rtc@51` con compatible vendor
`nxp,pcf85063` e alias `rtc0`; nessun IRQ/wakeup inventato. Initramfs U28a r4
byte-identico. Lo schema DT e stato validato e due build hanno prodotto lo
stesso zImage SHA-256 `e5476c7b...643e58d92`; i moduli della baseline sono
identici. Il bundle locale e `firmware/ram-test-6.18/artifacts-u28a-rtc-r3/`.

La prima prova persistente da POR ha letto i tre file da p10 via U-Boot con
percorso solo temporaneo. RTC registrato `rtc0` su `0-0051`, ma OS=1:
`hctosys: unable to read the hardware clock`, `/sys/class/rtc/rtc0/hctosys=0`,
`hwclock` exit 1, Linux al 1970. La scrittura con driver (`hwclock -u -w`)
ha restituito 0; lettura e tre secondi di avanzamento confermati. Al POR
seguente U-Boot ha mostrato data recente con OS=1: un calendario plausibile
non basta a qualificare l'ora. U-Boot ha impostato 2026-10-06 18:22:54 UTC
con STOP/scrittura/ripartenza su bus 0 `0x51` e riletto OS=0. Il secondo boot
temporaneo ha registrato `setting system clock to 2026-10-06T18:23:00 UTC
(1791310980)`; `hctosys=1` e RTC/Linux entrambi 18:23:09 UTC, `tainted=0`.

Dopo due boot temporanei, p10 conteneva la directory separata
`/boot/rtc-e5476c7bb34261ea/`: zImage
`e5476c7bb34261ea1286e6dc144d155e40de0ac3e4d5a9dd97b50dc643e58d92`,
DTB `196dcfd22012946839b132e701fdde6f23b36d3c5ee52ad56b73bcef81fa6547`,
initramfs U28a invariato
`7817a7486963187497a97ce3be08aaf1b200069c7073247922fd553001a3ec31`.
CID/start/size/UUID p10 verificati prima della scrittura, hash riletti,
remount `ro`; vecchia directory boot, app e rescue p6 conservate. U-Boot aveva
`bootcmd=run bootcmd_radio4g` e `radio4g_path` precedente registrato in
`firmware/evidence/serial/rtc-kernel-corrected/`; il solo `radio4g_path` e
stato cambiato e salvato (`Writing to MMC(1)... done`). Il ripristino e
`setenv radio4g_path /boot/u28a-7817a7486963187497a97ce3be08aaf1b200069c7073247922fd553001a3ec31; saveenv`.
Il reset U-Boot (causa `WDOG`) ha lasciato scadere l'autoboot: tre file letti
con dimensioni nuove, Linux/UI avviati, hash e p10 `ro` confermati,
`tainted=0`. Anche in questo reset RTC e tornato OS=1 e il driver ha rifiutato
l'ora (`hctosys=0`). Non e stato eseguito un ulteriore POR non interrotto
dopo `saveenv`; il reset WDOG dimostra il percorso automatico dalla nuova
configurazione persistente. Sono state osservate ALSA, backlight, Bluetooth,
SDIO/eMMC e UI; nessun nuovo ascolto FM/Web/CD o sessione Wi-Fi in questa
milestone RTC.

La cattura e sotto `firmware/evidence/serial/rtc-kernel-corrected/` con
manifesto SHA-256 locale. Confidenza alta su entrambi i rami hctosys e
sull'autoboot WDOG. Contraddizione apparente risolta dal bit OS: il calendario
puo restare recente, ma il chip dichiara perdita di attendibilita. Il test
discriminante successivo piu semplice e misurare l'alimentazione di backup
dell'RTC mentre la radio e spenta, senza assumere che la batteria sia assente
o guasta. Sul piano software, configurare una fonte ora di rete e fare usare
all'app l'ora OS soltanto con provenienza/validita verificate.

Prova con batteria principale ricollegata, 6 ottobre 2026: la radio era nella
stessa sessione Linux, p10 smontata, RTC ancora OS=1 e `hwclock` exit 1.
Impostata l'ora 18:27:57 UTC con `hwclock -u -w`: scrittura/rilettura exit 0,
RTC avanzato di tre secondi in tre secondi. L'utente ha scollegato il solo
cavo di alimentazione diretta lasciando collegata la batteria. Alle 18:28:55
RTC e Linux erano concordi, `hwclock` exit 0; uptime Linux continuato fino
al controllo 18:31:08, ancora senza cavo diretto, con RTC/Linux concordi e
`tainted=0`. Questo dimostra funzionamento continuo a batteria, come previsto
per la radio standalone. Non e un test di retention con radio spenta: la
scheda e Linux sono rimasti alimentati. La causa del bit OS nei cicli precedenti
e coerente con la rimozione di ogni alimentazione quando la batteria era
scollegata, ma il percorso elettrico di backup non e stato misurato.
Cattura: `firmware/evidence/serial/rtc-battery-retention/` con manifesto locale.

L'utente chiarisce che la batteria principale e destinata ad alimentare la
radio standalone per lungo tempo: la prova senza cavo diretto e un normale
funzionamento a batteria, non una prova di backup RTC per pochi secondi.
Un ulteriore controllo alle 18:33:23 UTC ha trovato lo stesso uptime Linux
in crescita, RTC e ora OS concordi, `hwclock` exit 0 e `tainted=0`.
Il progetto meccanico indica Z5 `NM(ML-621S/ZTN)` come batteria RTC separata
non montata nella configurazione prevista; non si presume la popolazione
dell'unita osservata. Nei cicli senza batteria principale e senza cavo il
flag OS=1 era coerente con perdita totale di alimentazione. Con batteria
principale collegata non e emerso alcun problema d'ora nel percorso provato.

La radio non sa ancora spegnersi elettricamente via UI: la pressione lunga
del pulsante sinistro produce `CONTROL_SHUTDOWN_PREVIEW` e mostra "Arresto
simulato"; ferma il player ma non esegue halt/poweroff. `radio4g-app shutdown`
ferma l'app e smonta p10, lasciando Linux alimentato. U24 qualifichera
arresto ordinato, comando fisico e comportamento elettrico; solo dopo si
potra provare retention RTC con batteria collegata e radio davvero spenta.
Il percorso HTTPS U15 resta chiuso per v1 ma richiede ancora attestazione
manuale dell'ora a ogni boot: una futura integrazione U15/U25 dovra usare
stato di validita dell'ora OS, salvare nel RTC un'ora regolata e recuperarla
da rete quando la batteria e esaurita. Nessuna di queste integrazioni e stata
promossa con la prova a batteria. Il prossimo test discriminante semplice e
U24: spegnere realmente, lasciare la batteria collegata e leggere OS/ora al
riavvio prima di ogni riscrittura.

### Build Web offline

Build offline ripetibile (Ubuntu 24.04, GCC/ARM GCC 13.3, CMake/Ninja):

```sh
python3 tools/prototype-ui/prepare-web-deps.py
bash tools/prototype-ui/build-web-media.sh host
bash tools/prototype-ui/build-web-media.sh arm
python3 tools/prototype-ui/prepare-web-test-fixtures.py
bash tools/prototype-ui/build.sh
bash tools/prototype-ui/build-linux.sh
```

Le prime preparazioni scaricano soltanto dipendenze con hash fissati;
build senza rete. Il manifesto media lega librerie, configurazione e
ricetta/patch; CMake rifiuta una build obsoleta. FFmpeg e LGPL-3.0-or-later
in questa configurazione `--enable-version3`, senza GPL/nonfree; mbedTLS
Apache-2.0 OR GPL-2.0-or-later, usato sotto Apache-2.0. Archivi originali,
patch, licenze, sorgenti applicativi e oggetti di link restano locali per
ricostruzione/relink; non distribuire solo il binario statico senza il
materiale corrispondente. [Licenze FFmpeg](https://ffmpeg.org/legal.html).
Le fixture AAC di terzi sono soltanto test PC locali, con pacchetto completo
e licenza conservati; non sono incorporate nell'app.

Verifiche PC: 23 CTest superati, quindi test Web mirati ripetuti sulle
correzioni finali. Coperti MP3 HTTP, chunked, redirect HTTP/HTTPS nei due
versi, AAC-LC, HE-AAC v1/v2, mono/32 kHz, cambio formato, canali non
supportati, metadato codec assente/errato, master a due varianti, TS/fMP4,
rinnovo HLS, discontinuita, segmenti opachi e falliti, 404, CA sconosciuta,
hostname errato anche dentro HLS, certificato scaduto, ora assente/invalida,
Stop durante DNS bloccato, handshake TLS, playlist/segmenti in attesa,
buffering/playback, perdita stream, errore PCM e cleanup fallito.
I test worker simulano soltanto GPIO/PCM: non sono prove hardware.

Tre URL del catalogo hanno prodotto PCM sul PC, senza promozione sulla radio:

| ID/voce | Trasporto/contenitore osservato | Audio osservato |
| --- | --- | --- |
| `5cf3bd5f...`, ITALIA Rock Italiano | HTTPS diretto MP3 | MP3 stereo 44,1 kHz |
| `24c13b56...`, Radio Rock 106.6 | HTTPS ADTS | AAC-LC mono 44,1 kHz, non AAC+ come dichiarato dalla directory |
| `d5e27912...`, Dimensione Suono Roma | HTTPS HLS | AAC-LC stereo 48 kHz |

Il primo campione MP3 senza margine aveva 142 campioni saturati; il nuovo
campione con guadagno 0,5 ne ha zero (picco 18494). Sono contenuti live
diversi, non un confronto bit-identico. Fixture controllate finali senza
saturazioni. HE-AAC v1/v2 verificati con fixture identificate, non dedotti
dalla dicitura AAC+ di Radio Rock. Evidenze, URL e hash:
`firmware/ui-prototype/evidence-u15-ffmpeg/`.

Due build app ARM in directory distinte producono lo stesso binario
strippato, 2932224 byte, SHA-256
`0f01427568c1f2c2d37ff274489d8cdda7a79598371c636d49266339e62bd24a`.
Incremento 1237496 byte rispetto a U15. `--version` eseguito via QEMU;
questa verifica non misura CPU/RAM dell'ARM fisico. Restano warning glibc
statici `dlopen` TinyALSA e `getaddrinfo`: DNS da verificare sul target.

Riesame cattura finale precedente: nessun registratore host ancora attivo,
`u15-web-final-tests/MANIFEST.sha256` completato. La coda contiene
disassociazione WLAN durante playback, buffering, errore e `safe=1` dopo
542592 frame. E evidenza backend di perdita rete, non conferma specifica
di stato visuale/acustico o dell'azione che l'ha indotta; i due gate
controllati URL irraggiungibile/perdita rete rimangono aperti.

Ripresa COM8 in `firmware/evidence/serial/u15-ffmpeg-resume/`: il vecchio
`tail -f` aveva occupato la shell PID1 senza controlling tty, quindi i
caratteri Ctrl-C/Z non lo fermavano. Dopo Stop/POR richiesti e confermati
dall'utente, autoboot normale, Linux 6.18.52, U15 originale hash corretto,
p10 `ro`, un boardctl, `tainted=0`. Ora osservata: 1 gennaio 1970.
Stop app 0, Wi-Fi/audio rilasciati, scansione FM annullata safe=1, GPIO
tuner/amp/speaker sicuri. Trasferimento candidata in `/tmp` avviato;
installazione poi riuscita: XMODEM 2932224 byte con SHA-256 target corretto,
`--version` ARM reale, `radio4g-app update` exit 0, hash current riletto,
previous `2cc2a550...3baff`, p10 tornata `ro`, `tainted=0`.
App avviata senza autoplay con catalogo di collaudo temporaneo in `/tmp`
(7 voci, 3 candidate emittenti e 4 prove controllate; non modifica quello
incorporato). Sonda decoder senza audio con ora 1970: error=3, zero frame,
pacchetto errore da 16 byte. L'utente ha confermato il messaggio UI
"Ora da verificare per HTTPS" e la risposta touch.
Non usare nuovamente un `tail -f` in primo piano: letture finite del log.

L'app candidata e installata come sola app; rollback app-only verso
`2cc2a550...3baff`, con U14/U13 ancora archiviati. Sono stati superati
il blocco HTTPS con ora non attendibile, l'attestazione seriale dell'ora,
MP3 HTTPS e AAC-LC live. Restano HE-AAC v2, HLS e i due scenari controllati
URL irraggiungibile/perdita rete. Prima di cambiare sorgente verificare
cleanup completo, processi/rete player assenti e GPIO sicuri. Misurare
RSS/CPU con `WEB_DECODER_USAGE` e `/proc`, risposta touch con
`UI_LOOP_METRICS` piu osservazione dell'utente; p10 `ro` e `tainted=0`.

Prima qualifica live della candidata: utente conferma il messaggio di ora
non attendibile e touch corretto; log `error=3 frames=0`, cleanup safe=1.
Ora UTC attestata via seriale, comando exit 0 e rilettura corretta; non
scritta nel RTC. MP3 HTTPS ITALIA Rock Italiano: utente conferma audio,
volume nei due versi, mute/unmute, scorrimento e silenzio dopo Stop.
Log MP3 stereo 44,1 kHz -> PCM 48 kHz; due stop sicuri dopo 654507 e
131640 frame, nessun decoder residuo, GPIO sicuri, p10 ro, tainted=0.
Il primo ascolto ha registrato ritorni in buffering: non e prova di
continuita senza interruzioni, pur con giudizio acustico positivo dell'utente.
Decoder: maxrss 4656 KiB, CPU 1,226581 s in 27,688 s (circa 4,4% di un core,
include avvio e attese); app VmRSS 3548 KiB nel campione, ciclo UI massimo
48 ms durante controlli. Non e una misura strumentale della latenza touch.
`/proc/asound/card0/pcm0p/sub0/status` non e disponibile in questo kernel:
il controllo di chiusura usa cleanup confermato e assenza fd `/dev/snd`;
non attribuire al file proc assente un risultato PCM.

AAC-LC live: Radio Rock confermata dall'utente per audio, volume,
mute/unmute e touch; Stop poi confermato separatamente, con cleanup
`safe=1`, zero decoder/fd PCM/socket del player e GPIO amp sicuri, tainted=0.
AAC mono 44,1 kHz -> stereo 48 kHz; ultimo ascolto 2273280 frame,
53,109 s, decoder maxrss 4652 KiB, CPU 3,496864 s (circa 6,6% di un core).
Il primo "tutto funzionante" era arrivato con playback ancora attivo:
la chiusura si basa sul successivo Stop osservato, non su quella sola frase.

HE-AAC v1 live: voce di collaudo temporanea `Test HE-AAC v1`, MP4 con
profilo AAC 4, ingresso stereo 44,1 kHz e uscita PCM stereo 48 kHz.
L'utente ha confermato il funzionamento richiesto (ascolto e controlli).
Il file e finito spontaneamente: `WEB_DECODE_END error=5`, 868352 frame
inviati al PCM, picco 0,772705 prima del guadagno 0,5, zero clipping;
`WEB_CLEANUP safe=1 failed=1 cancelled=0`. L'indicazione "Stream
interrotto" e attesa per questo campione finito, non prova perdita rete.
Nessun decoder o fd audio residuo, amplificatore spento, `tainted=0`.
Maxrss decoder 5308 KiB; CPU 2,442654 s in 24,399 s; ciclo UI massimo
49 ms nel campione. Stop durante questo brano non e stato isolato come
prova, poiche il file e terminato prima del controllo finale. La sessione
COM8 e poi terminata con errore di lettura seriale quando la radio e stata
spenta; nessun esito ulteriore e attribuito a quella sessione.

Ripresa successiva: nuova cattura `firmware/evidence/serial/u15-ffmpeg-final/`,
Linux 6.18.52, app current `0f014275...62bd24a`, previous U15
`2cc2a550...3baff`, p10 `ro`, un boardctl e `tainted=0`; ora di nuovo
1970 dopo POR, poi attestata via seriale a UTC verificata. Il primo
catalogo di collaudo trasferito con CRLF e stato rifiutato
(`WEB_CATALOG status=3`): convertito in LF in `/tmp`, riavvio app,
`status=0 count=7`. Nessun cambiamento al catalogo incorporato.
HE-AAC v2 live: l'utente conferma audio e controlli; `codec=aac profile=28`,
ingresso stereo 44,1 kHz, uscita stereo 48 kHz. Prima richiesta annullata
durante avvio con zero PCM e cleanup sicuro, seconda 291840 frame PCM,
volume e mute nel log; il file e terminato spontaneamente con
`WEB_DECODE_END error=5` e `WEB_CLEANUP safe=1 failed=1 cancelled=0`.
Maxrss decoder 6148 KiB, CPU 1,770804 s in 12,992 s; zero clipping.
Nessun figlio/fd PCM residuo, GPIO amp sicuri, p10 `ro`, `tainted=0`.

Primo tentativo HLS live: dopo selezione, la scansione FM automatica era
ancora attiva; `FM_SCAN_STOP_UNCONFIRMED`, `FM_SCAN_CLEANUP safe=1
complete=0 cancelled=1 failed=1`. Il player ha mostrato "Rilascio non
confermato" e ha correttamente bloccato HLS senza audio. Il successivo
`radio4g-app stop` ha restituito 1 e lasciato il lock di sicurezza per
`UI_AUDIO_CLEANUP release_confirmed=0`. Verificati processo app/decoder
assente, un boardctl, nessun fd tuner del boardctl, GPIO tuner/speaker/amp
sicuri, p10 `ro` e `tainted=0`, il solo lock volatile e stato rimosso
manualmente per ripartire. Dopo riavvio e scansione completata
(`safe=1 complete=1 failed=0 count=71`), Dimensione Suono Roma HLS e
stata udibile secondo l'utente, con volume, mute, touch e Stop/silenzio.
Log: `container=hls codec=aac profile=1`, ingresso stereo 48 kHz,
1447936 frame PCM, `WEB_CLEANUP safe=1 failed=0 cancelled=1`, decoder
maxrss 4380 KiB, CPU 3,278761 s in 36,430 s. Nessun figlio/fd audio
residuo, GPIO sicuri, p10 `ro`, `tainted=0`. La prova HLS positiva non
cancella il difetto di arbitraggio osservato durante scansione FM.

Errori controllati live: `http://127.0.0.1:1/` produce zero PCM,
`error=1`, messaggio "URL non raggiungibile" confermato dall'utente;
hostname TLS errato produce zero PCM, `error=2`, messaggio "Connessione
non sicura" confermato. Entrambi `WEB_CLEANUP safe=1`, nessun decoder
residuo e GPIO amp sicuri. Un secondo tentativo HLS ha poi avuto due
timeout prima di PCM (`WEB_DECODER_USAGE wall_ms=8011/8010`, zero frame,
`safe=1`): disponibilita della sorgente variabile, non regressione
dimostrata del demuxer. Un tentativo seguente ha ripreso HLS con audio
confermato dall'utente. Durante quell'ascolto, disconnessione controllata
via `wpa_cli disable_network all`, `disconnect` e `ifconfig wlan0 down`:
link `down`, `WIFI_RESULT connected=0`, decoder terminato dopo 3250176
frame PCM, `WEB_CLEANUP safe=1`, nessun decoder residuo. L'utente ha
confermato "Stream interrotto", silenzio e touch reattivo. E una prova
specifica di perdita rete durante playback. La manomissione seriale
esterna al manager Wi-Fi ha prodotto `WIFI_RESULT safe=0` e
`UI_WIFI_CLEANUP release_confirmed=0` al successivo arresto, nonostante
moduli/processi Wi-Fi assenti, GPIO audio sicuri, p10 `ro` e `tainted=0`.
Dopo queste verifiche il lock volatile della sola app e stato rimosso
manualmente. Non si attribuisce un cleanup Wi-Fi pienamente confermato
a questo metodo di iniezione; la prova radio normale resta distinta.

Per il difetto di arbitraggio e stata installata una correzione minima: la
scansione registra separatamente il rilascio fisico (GPIO tuner off e
UART chiusa) e l'esito funzionale/ACK; Web puo partire solo dopo il
rilascio fisico confermato, anche se l'ACK Stop FM manca. Un rilascio
fisico non confermato continua a bloccare il player, anche se la scansione
era gia fallita prima della richiesta Web. 23 CTest PC superati dopo la
prima correzione, test mirato Web/FM superato dopo l'ultimo controllo;
due build ARM finali identiche, 2932224 byte, SHA-256
`baecf196c8e1a9447375a4bf6634a249b171dbb715ba885f17a3f91173fdff13`.
La release finale e stata installata come sola app via XMODEM e
`radio4g-app update`: SHA-256 current riletto
`baecf196c8e1a9447375a4bf6634a249b171dbb715ba885f17a3f91173fdff13`,
previous `0f014275...62bd24a` (la candidata precedente); U15 MP3 HTTP,
U14 e U13 restano fra le release precedenti. Update exit 0, p10 tornata
`ro`, `tainted=0`. Non sono stati toccati Linux, kernel, initramfs, DTB,
bootloader o altre partizioni. La build intermedia `4bd684e2...d666cf`
e stata trasferita in `/tmp` ma non installata.

Con release finale: richiesta Web su URL irraggiungibile mentre la
scansione FM era attiva. `FM_SCAN_CLEANUP safe=1 complete=0 cancelled=1
failed=0 count=14`, poi `WEB_START`, zero PCM, `WEB_CLEANUP safe=1`;
l'utente ha confermato "URL non raggiungibile", non "Rilascio non
confermato". In questa ripetizione l'ACK Stop FM e arrivato: il ramo di
ACK mancante ma hardware spento rimane coperto dal contratto PC, non da
una seconda osservazione live. Dopo connessione Wi-Fi, Dimensione Suono
Roma HLS ha riprodotto ancora audio udibile, touch e Stop/silenzio
confermati dall'utente; 308224 frame PCM, `WEB_CLEANUP safe=1`, decoder
maxrss 4380 KiB e CPU 0,954581 s in 11,748 s. Nessun processo decoder o
fd PCM residuo, GPIO sicuri, p10 `ro`, `tainted=0`. Stop app exit 0,
`UI_WIFI_CLEANUP release_confirmed=1` e
`UI_AUDIO_CLEANUP release_confirmed=1`. Riavvio normale senza variabili
di collaudo: catalogo incorporato `status=0 count=1617 roma=2`, UI attiva
senza autoplay, un boardctl, p10 `ro`, `tainted=0`. Cattura COM8 chiusa
e manifesto SHA-256: `firmware/evidence/serial/u15-ffmpeg-final/`.

**U15 chiusa per v1 nel solo percorso Web -> PCM -> speaker interni.**
Confidenza alta per MP3 HTTP/HTTPS, AAC-LC, HE-AAC v1/v2 e HLS classico
nelle condizioni provate, con limiti di contenitore/varianti indicati
sopra. I controlli della directory sono evidenze PC, non stream verificati
sulla radio. Restano limiti espliciti: ora HTTPS da attestare a ogni boot
senza RTC/NTP qualificato; HE-AAC v1/v2 provati con campioni finiti, quindi
Stop durante quei profili non isolato live; possibili timeout della singola
emittente HLS; ramo ACK FM mancante coperto solo sul PC; iniezione di
perdita rete via seriale provoca cleanup Wi-Fi non confermato pur con
cleanup audio sicuro. Il prossimo test discriminante minimo e ripetere
uno Stop FM senza ACK con la nuova release, verificando potenza tuner off,
UART chiusa, avvio Web e arresto app pulito. Non si promuovono altre
coppie sorgente/uscita, Ogg/Vorbis/Opus o U25.

### U21: pairing Bluetooth dal display

**Installata; percorso principale verificato live, gate di errore aperti.**
U21 dipende da U05/U08, non dal collaudo U18-U20. Questi ultimi restano
implementati ma non collaudati; il binario U21 installato li include senza
promuoverli. U16/U17 v1 e U26/U28a restano chiuse.
Working tree iniziale pulito; nessuna modifica a procedure RAM congelate,
kernel, DTB, initramfs, bootloader, routing audio o sorgenti U18-U20.

Implementazione in `core/bluetooth.*`, `platform/linux_bluetooth.*` e
`ui/view.*`: Impostazioni -> Bluetooth, lista scorrevole, Cerca, Associa,
Connetti, Disconnetti e Dimentica con conferma del solo dispositivo scelto.
Nomi mancanti usano l'indirizzo, duplicati sono uniti per path/indirizzo,
massimo 48 dispositivi con avviso. Le righe conservano il path renderizzato:
un aggiornamento/riordino durante il touch non cambia il destinatario.
Se il dispositivo sparisce dal backend, selezione e comandi diventano inerti.
Un dispositivo spento puo restare nella cache BlueZ: non e dichiarato
fisicamente presente dalla sola presenza in lista; connessione/timeout e
`Connected` sono i riscontri pertinenti. Nessuna cancellazione automatica.

Il worker possiede tutta la comunicazione; LVGL invia richieste e legge
snapshot con try-lock, senza attese hardware. Una sola operazione in corso,
discovery 20 s, Pair 45 s, connessione/disconnessione/rimozione 15 s e fino
a 10 s per confermare le proprieta. Letture D-Bus limitate a 0,75/1 s per
chiamata, autenticazione/Hello 1 s; aggiornamento ogni 0,5 s durante ricerca
e ogni 2 s a riposo. Ricerca/pairing/connessione sono annullabili;
disconnessione e rimozione gia inviate vengono riconciliate, non annullate.
Una risposta positiva al metodo non basta: stato, SDP e PCM vengono riletti.
La chiusura attende al massimo 12 s; errore o cleanup non confermato produce
exit nonzero, bloccando l'update del gestore U28a.

L'adattatore usa [BlueZ Device1](https://bluez.readthedocs.io/en/latest/device-api/)/Adapter1
e [BlueALSA 4.3.1 ObjectManager](https://github.com/arkq/bluez-alsa/blob/v4.3.1/src/bluealsa-dbus.c),
non la vecchia API GetPCMs. Verifica che `Profiles` contenga esclusivamente
`A2DP-source`; Connetti usa `ConnectProfile` col UUID remoto Audio Sink
`0000110b-0000-1000-8000-00805f9b34fb`. Non esclude device con UUID mancanti
prima del pairing: dopo SDP richiede `ServicesResolved` e Audio Sink.
Connessione A2DP confermata soltanto con `Connected` e PCM BlueALSA di quel
device, Transport `A2DP-source`, Mode `sink`. Nessuna apertura PCM, autoplay,
modifica dell'uscita, trust globale o fallback agli speaker. U22 resta separata.

[Agent privato](https://bluez.readthedocs.io/en/latest/agent-api/) `NoInputNoOutput`, come la baseline, mai default: autorizza
soltanto Just Works del pairing locale selezionato, nel relativo intervallo,
con sender uguale all'owner univoco BlueZ. Rifiuta device/sender estranei,
richieste tardive e profili non ammessi. PIN/passkey/numeric comparison
non sono supportati da questa candidata e sono rifiutati, non confermati
automaticamente; vanno qualificati separatamente se necessari al dispositivo.
Timeout/cancel del Pair pendente invia CancelPairing e, se la connessione
non preesisteva, Disconnect sul solo selezionato. Un bond creato prima
dell'annullamento viene conservato e mostrato dopo rilettura. Un collegamento
preesistente non viene abbattuto dal cleanup di un nuovo tentativo fallito.
Discovery e agent appartengono alla connessione D-Bus privata; chiudere
l'app non elimina bond, non termina daemon e non disconnette link riusciti.

**Stack persistente:** il packager
ha verificato l'initramfs U28a archiviata, hash
`7817a7486963187497a97ce3be08aaf1b200069c7073247922fd553001a3ec31`, gia
identificata nell'installazione documentata sopra. Contiene BlueZ 5.85,
BlueALSA 4.3.1, D-Bus, firmware TI e relative librerie ram13q; il manifesto
del bundle elenca gli hash dei programmi/config/firmware richiesti.
La disponibilita e stata poi verificata nel boot live U21 con i nove hash
runtime e l'avvio del helper; vedere il risultato sotto.
L'app incorpora il solo client libdbus 1.14.10 statico; builder dedicato,
archivio fissato SHA-256 e licenza nel pacchetto. Nessuna nuova libreria
dinamica da installare. Restano warning del linker statico glibc su NSS,
oltre ai preesistenti media/TinyALSA: trasporto Unix/EXTERNAL provato anche
ARM-QEMU. Il percorso principale live e riuscito; latenza SoC e casi NSS
non coperti restano fuori dalla prova.

**Servizi esterni all'app:** `persistent/bluetooth-services.sh` prepara
esplicitamente i daemon della baseline, verifica `hci0`, power/bondable e
avvia BlueALSA soltanto con `-p a2dp-source`. Rifiuta processi Bluetooth
estranei; riusa solo quelli posseduti, confrontando PID, starttime e exe.
Il bus condiviso viene conservato. Errori di avvio conservano log/processi
gia avviati per ispezione; non eseguono cleanup globale o tentativi hardware.
Stop e un comando operatore separato, richiede UI ferma e nessun dispositivo
connesso; non rimuove bond, moduli o bus. Nessun rfkill, unbind/rebind o comando
Wi-Fi. Il controller resta bound: lo stato sicuro applicativo non significa
BT_EN basso. Dopo qualsiasi unbind fatto esternamente serve POR, mai rebind.
I bond restano nella rootfs RAM `/var/lib/bluetooth`: nessuna prova U27.
Il helper va rieseguito dopo POR; non si modifica l'autoboot U28a in U21.

Verifiche offline: **35/35 CTest passati**, incluso il simulatore con
worker Bluetooth reale e adattatore fittizio; test mirati dopo le correzioni.
Copertura: stati, duplicati/limite,
UUID pre/post SDP, errore/timeout, servizio assente, bus che non completa
autenticazione, agent estraneo, profilo ricevente rifiutato, cancel e bond
tardivo, shutdown durante pairing, ACK di cleanup senza disconnessione,
preservazione link estranei, ownership/PID riciclati e rifiuto stop con link.
AddressSanitizer/UndefinedBehaviorSanitizer sul contratto backend senza errori.
Il test D-Bus usa un daemon reale privato e servizi BlueZ/BlueALSA simulati;
backend/adattatore passano anche compilati ARM sotto QEMU. Il simulatore
verifica azioni touch, conferma/annulla, navigazione durante operazione,
assenza autoplay e schermate 1024x600; simulatore normale con demo Bluetooth
pilotata dallo stesso worker. FM, Wi-Fi, Web HTTP/HTTPS/AAC/HLS, CD, indice
SD e decoder U18-U20 restano nella suite; campioni/seek SD verificati anche
col binario ARM finale. Cinque test update/rollback passati; sintassi helper
verificata col BusyBox estratto dall'immagine U28a via QEMU, non col receiver
seriale ridotto (quest'ultimo non supporta l'aritmetica shell).
La BusyBox di U28a non include `timeout`: il helper usa il comando separato
`radio4g-ui --bt-run SECONDI COMANDO...`, implementato con posix_spawn,
gruppo di processi posseduto, SIGTERM/SIGKILL e waitpid non bloccante.
Non viene chiamato dal ciclo LVGL; sono provati successo, errore, eseguibile
assente e processo che ignora SIGTERM. In caso di rollback si puo indicare
`RADIO_U21_RUNNER=/tmp/radio4g-ui` per usare la copia U21 verificata rimasta
in RAM, poiche le release precedenti non hanno questo comando.

Build: preparare in `firmware/ui-prototype/deps/` l'archivio
`https://dbus.freedesktop.org/releases/dbus/dbus-1.14.10.tar.xz`, SHA-256
`ba1f21d2bd9d339da2d4aa8780c09df32fea87998b73da24f49ab9df1e36a50f`.
Da WSL eseguire `bash tools/prototype-ui/build-bluetooth-client.sh host`,
poi `arm`, quindi i builder host/ARM esistenti `build.sh` e `build-linux.sh`.
I test del bus privato richiedono `dbus-daemon`, `/usr/bin/python3` con
`dbus` e `gi`; i test ARM usano `verify-bluetooth-arm.sh` e QEMU.
Il packager `package-bluetooth.py --help` espone app, source D-Bus,
media-root e directory di output nuova, rifiutando di sovrascrivere bundle.

Bundle, log, schermate, manifesti e hash sotto
`firmware/ui-prototype/evidence-u21/`, fuori Git. Il bundle contiene app ARM,
copia gzip per seriale, helper servizi, hash runtime, manifesti e licenze:
**non e app-only**, anche se l'aggiornamento persistente sostituisce solo
l'eseguibile. Il helper resta in `/tmp` per il collaudo e non cambia il sistema
installato. Artefatto finale e hash sono riportati nel manifesto locale e
nella sezione U21 del [documento Bluetooth](bluetooth-status.md#u21-integrazione-ui-bluetooth).

**Risultato live U21.** Da POR, Linux 6.18.52 ha avviato la UI su eMMC p10
`ro`, `tainted=0` e `hci0` presente. Il bundle `r2` sul PC ha superato SHA-256
`1febde91...871b023`; i nove hash di programmi/config/firmware Bluetooth
sono stati riletti sulla radio e confrontati col manifesto. Il file
`RUNTIME-SHA256SUMS` non e stato trasferito per un `sha256sum -c` remoto.
App e helper sono stati trasferiti via XMODEM in `/tmp`, ciascuno con SHA
target verificato. `radio4g-app update` ha installato la release
`6f6ea885f17bf4ec031eef4e7ccad8009f4e9f6d7d28e97cc8a2d3a0e214695e`, lasciando
`070711b2...b3b0312` come previous; p10 e tornata `ro`. Helper `start`
ha avviato `bluetoothd`, BlueALSA solo A2DP Source e D-Bus posseduti;
la nuova UI e partita senza autoplay.

L'utente ha trovato le Beats Fit Pro fra 48 righe, quasi tutte con nome pari
all'indirizzo. Cerca, Associa, Connetti, Disconnetti e riconnessione dalla UI
sono riusciti. La perdita fisica del link e stata mostrata dalla UI con un
ritardo: BlueZ era gia `Connected: no` e il PCM assente, poi la pagina si e
aggiornata; dopo il ritorno delle cuffie Connetti e riuscito. Dimentica ->
Annulla ha conservato il bond; Dimentica -> conferma lo ha rimosso; nuova
associazione/connessione riuscita. Sul target sono stati osservati
`Paired: yes`, `Connected: yes`, UUID Audio Sink e PCM BlueALSA
`/org/bluealsa/hci0/dev_F0_D3_1F_3D_29_F7/a2dpsrc/sink` dopo i collegamenti
confermati. Lo stop/start della sola app ha registrato
`UI_BLUETOOTH_CLEANUP confirmed=1` e `UI_AUDIO_CLEANUP release_confirmed=1`,
preservando link, bond e PCM; la UI e stata riavviata. Wi-Fi e tornato con
IP `10.99.2.70`, ping 3/3 e Web riprodotto sugli speaker mentre Beats restava
collegata. Il primo tentativo Web prima dell'IP ha fallito; un passaggio
FM -> Web ha registrato `FM_SCAN_STOP_UNCONFIRMED`, residuo gia noto del
percorso FM. Il log BlueALSA ha segnalato `/usr/var/lib/bluealsa` assente;
nessun effetto sul pairing/PCM e stato osservato. Nessun audio Web o CD e
stato inviato alle Beats. Alla fine dell'osservazione app e servizi erano
attivi, Beats collegate con PCM, p10 `ro`, `tainted=0`. La seriale e stata
chiusa; log e hash sono in `firmware/evidence/serial/u21-live*` e nel
manifesto seriale, fuori Git.

**Gate U21 ancora aperti:** annullamento durante Pair, device assente o che
rifiuta, secondo bond per rimozione selettiva, servizio indisponibile/helper
stop, ripetizione e POR. Il bond resta in RAM; non attribuire persistenza U27.
Il prossimo test discriminante U21 e un Pair annullato con un dispositivo
in pairing, seguito da verifica di agent/discovery e cleanup. L'utente ha
fissato per U22 il routing automatico di Web e CD verso le cuffie connesse,
senza suono dagli speaker; FM segue una prova PCM T4B separata. Nessuna
modifica sperimentale U22 e stata lasciata nei sorgenti o installata.

#### Procedura di installazione e collaudo U21, con gate residui

1. Avviare cattura seriale; rilevare `uname -a`, `tainted`, p10 `ro`,
   `readlink /persist/app/current`, `previous`, SHA dell'app, GPIO audio sicuri,
   presenza `hci0`, processi/command line Bluetooth e stato Wi-Fi. Se hci0
   manca dopo unbind, arresto sicuro e POR. Non usare gli script RAM start,
   pair o cleanup sul sistema persistente.
2. Estrarre il bundle sul PC, verificarne SHA e manifesto; trasferire app,
   helper e `RUNTIME-SHA256SUMS` in `/tmp` con il trasporto seriale gia
   qualificato. Verificare SHA trasferiti e `sha256sum -c` del manifesto
   runtime sulla radio. Se il runtime differisce, fermarsi e identificarlo:
   il bundle non aggiorna kernel/userspace di sistema.
3. Annotare current/previous prima dell'update. Eseguire
   `radio4g-app update /tmp/radio4g-ui HASH_APP_DEL_MANIFESTO`, poi
   `sh /tmp/bluetooth-services.sh start` e `radio4g-app start`.
   Confermare versione U21, Home silenziosa, p10 `ro`, `tainted=0`.
   In caso di errore del helper non abbattere daemon estranei; conservare
   `/run/radio4g-bluetooth/` e identificare il processo/configurazione.
4. Impostazioni -> Bluetooth: Cerca con Beats in pairing; osservare stato
   ricerca e lista senza duplicati, nome/indirizzo e scorrimento. Navigare
   Home e tornare mentre cerca; Annulla deve terminare soltanto la discovery
   di questo client. Ripetere una ricerca lasciandola scadere dopo 20 s.
5. Selezionare Beats, Associa; confermare `Paired`, `ServicesResolved` e UUID
   Audio Sink via `bluetoothctl info MAC`. Provare cancel durante pairing
   e device non raggiungibile/che rifiuta: UI reattiva, esito coerente,
   eventuale bond tardivo conservato. Un telefono non deve diventare una
   sorgente audio: i servizi non Audio Sink sono rifiutati dopo SDP.
6. Connetti: confrontare UI, `bluetoothctl info MAC` e
   `bluealsa-cli list-pcms`; nessun suono o cambio uscita. Disconnetti e
   reconnect senza nuovo pairing, due cicli; chiudere/riaprire app con
   connessione riuscita e verificare che il link non venga interrotto.
7. Spegnere/allontanare Beats: dopo la rilevazione BlueZ la UI deve perdere
   lo stato connesso; il device puo restare in cache come associato.
   Riconnettere esplicitamente dopo il ritorno. Dimentica -> Annulla conserva
   il bond; Dimentica -> conferma rimuove solo Beats, poi nuovo pairing.
   Con un secondo device/bond di prova, confrontare prima/dopo e preservarlo.
8. Con Wi-Fi gia connesso eseguire discovery/pair/reconnect mantenendo ping
   e, separatamente, Web sugli speaker. Bluetooth non deve interrompere
   Wi-Fi, Web o cambiare uscita. Regressioni FM, CD e controlli UI; test SD
   solo con reader identificato, mantenendo distinti i gate U18-U20.
   Nessun routing di queste sorgenti verso Bluetooth: appartiene a U22.
9. Provare servizio indisponibile solo in finestra senza link estranei:
   UI ferma, helper stop, riavvio UI -> messaggio indisponibile; helper start
   -> recupero tramite polling. Non simulare il guasto con unbind.
10. Stop UI anche durante ricerca/pairing; verificare
    `UI_BLUETOOTH_CLEANUP confirmed=1`, audio safe, Wi-Fi ancora operativo,
    nessun agent/discovery applicativo residuo, bond conservati. Disconnettere
    dal display soltanto i device di prova prima di fermare i servizi.
    `sh /tmp/bluetooth-services.sh stop` deve rifiutare link residui, conservare
    bus e hci0 e lasciare `tainted=0`. Per spegnere seguire U28a sync/umount,
    non i criteri di storage delle prove RAM congelate.

Rollback: `radio4g-app rollback` verifica e ripristina la release precedente;
`radio4g-app start` riparte senza modificare i tre artefatti di sistema.
Il helper/daemon hanno vita separata: non vengono fermati dal rollback;
arrestarli prima del rollback alle condizioni del punto 10, oppure usare
`RADIO_U21_RUNNER=/tmp/radio4g-ui sh /tmp/bluetooth-services.sh stop` dopo
il rollback, conservando la copia U21 verificata. Non eliminare
`/var/lib/bluetooth` e non eseguire remove su device non selezionati.
Confidenza alta sui contratti offline coperti, moderata sull'integrazione
nel sistema reale finche manca il gate. Primo discriminante: verifica hash
runtime, helper start e discovery dalla nuova UI con Wi-Fi connesso, senza
audio Bluetooth. Nessuna garanzia di coprire ogni comportamento RF/BlueZ o
endpoint: i residui e gli errori osservati live vanno registrati prima di
dichiarare U21 conclusa.

### U23: display, timeout e standby — conclusa live

U23 parte dalla release U22 r9 verificata prima dell'update, SHA-256
`7aaad88978c14df26e3bc4c98a0f581f89c1a3df6daa19adaf9026aeabfd54d0`.
La release finale r4, installata come sola app, e
`firmware/ui-prototype/evidence-u23/radio4g-ui-r4`, SHA-256
`50b89fd78a4165b9b11bb60d0c53673e29a32d45583f4a21e39154110d33b633`.
I binari r1/r2/r3 e i log di build restano sotto `firmware/ui-prototype/`;
r2 e stata trasferita soltanto in `/tmp`, mai installata. Kernel,
initramfs, DTB, launcher e backend FM/Web/CD/Bluetooth non sono stati cambiati.
`radio4g-app update` ha verificato ogni hash sul target e rimontato p10 `ro`.
La `previous` immediata e r3; r9 resta archiviata come release separata.

Impostazioni -> Display offre uno slider che riusa costruzione e stile di
quello FM. L'unita osservata ha `max_brightness=10`, ma l'utente vede la
stessa luminosita ai valori PWM 0..7: lo slider finale espone quindi i
quattro livelli percepibili 0, 8, 9 e 10, con anteprima immediata e
etichetta 1/4..4/4. Al livello 1/4, con **zero software**, il backlight
resta acceso al minimo; non e uno spegnimento elettrico. Il timeout ciclico
30/60/120/300 s e la luminosita sono volatili fino a U27. Il dispositivo
backlight e identificato come unica istanza sysfs e il massimo e letto live;
un errore di scrittura fa uscire l'app mediante cleanup.

Il timer usa il clock monotono. Touch, entrambi gli encoder, tasto sinistro
breve/lungo e mute azzerano il tempo inattivo. Playback, notifiche Wi-Fi/BT,
scansione FM e aggiornamenti dello schermo non lo azzerano. Al timeout il
PWM va a zero software e il player rimane attivo: il primo touch ripristina
la luce ma viene consumato, incluso il rilascio; un nuovo tocco puo azionare
la UI. Encoder e mute risvegliano il display consumando l'azione; il tasto
sinistro breve entra direttamente in standby anche a display attenuato.

Standby ferma la sorgente, scarta richieste audio accodate e cancella la
scansione FM. Encoder e mute non risvegliano ne avviano audio. Touch o tasto
sinistro breve chiedono il wake; la Home appare soltanto dopo rilascio
player e fine scansione. Il primo touch e consumato, senza autoplay. Un
`PLAYER_FAULT` impedisce il wake e richiede cleanup. U24 resta l'arresto
ordinato di Linux: la pressione lunga conserva soltanto l'anteprima attuale,
non realizza U24.

**Prove live COM8.** Dopo aver chiuso una sessione Plink residua, la radio
era in una shell RAM di prova RTC, p10 non montata, GPIO sicuri e `tainted=0`.
Il tentativo di `reboot -f` e terminato con `Reboot failed -- System halted`;
il POR eseguito dall'utente ha avviato automaticamente Linux 6.18.52 e la
UI persistente r9. Preflight: hash r9 riletto, p10 `ro`, Home senza player,
amplificatore sicuro, `tainted=0`; il tuner poteva essere alimentato dalla
scansione FM silenziosa. Cattura e comandi in
`firmware/evidence/serial/u23-live2/`, con manifesto SHA-256. Il primo
tentativo di apertura COM8 rifiutato e separato in `u23-live/` e non e una
prova della radio.

Su r1 l'utente ha ascoltato FM dagli speaker. Il timeout a 60 s ha portato
backlight a 0, mantenuto player `PLAYING`/`owned=1` e amplificatore attivo;
l'utente ha confermato che la FM continuava e che il primo touch era
consumato. Il tasto sinistro ha fermato la FM; l'utente ha confermato
silenzio, minimo display e wake touch in Home senza autoplay. Una seconda
prova ha misurato **durante** standby: nessun `aplay`, PWM 0, tuner spento,
amp power/unmute bassi, fault alto, p10 `ro`, `tainted=0`. Dopo wake la
scansione FM silenziosa ha potuto riaccendere il tuner: non e autoplay audio.

Su r3 l'utente ha confermato che lo slider seguiva il dito e che zero
restava acceso; ha osservato che 0..7 erano indistinguibili mentre 8/9/10
scalavano. Questa contraddizione tra scala sysfs e luminosita percepita ha
portato alle quattro posizioni di r4. Su r4 l'utente ha confermato tutte le
quattro variazioni visibili e FM udibile con timeout e standby corretti.
Il log r4 registra `UI_DISPLAY_TIMEOUT player=2 owned=1`, poi player fermo,
GPIO audio sicuri, p10 `ro`, `tainted=0`; non registra una nuova sequenza
`UI_STANDBY`/`UI_WAKE` r4 distinta dalla prova completa r1. La chiusura
U23 e accettata dall'utente su queste evidenze combinate. Nessun nuovo
ascolto Web/CD/Bluetooth e stato eseguito con r4: i loro percorsi U22
restano qualificati dalle prove precedenti, senza attribuire loro una
regressione acustica U23.

Verifiche offline: build ARM statica, `--version` QEMU, 36/36 CTest PC sulla
prima candidata e test mirati input/navigazione sulle revisioni successive.
Stop finale r4: `radio4g-app stop` exit 0, `UI_AUDIO_CLEANUP
release_confirmed=1`, scansione `safe=1`, nessun player/`aplay`, PWM 0,
GPIO tuner/amp sicuri, hash current r4 riletto, p10 `ro`, `tainted=0`.
L'app e lasciata fermata in shell sicura. Per U24 il test discriminante piu
semplice resta pressione lunga con prova di arresto Linux, storage smontato
e comportamento elettrico osservato; per U27, riavvio e rilettura di
preferenze salvate. Per Web/CD/BT su U23, se richiesta una regressione
acustica specifica, ripetere selezione, ascolto e Stop dalla UI r4 con
conferma dell'utente e stesso snapshot finale.

### U24: arresto ordinato — percorso FM e boot persistente verificati live

U24 parte dalla release U23 r4 `50b89fd78a4165b9b11bb60d0c53673e29a32d45583f4a21e39154110d33b633`.
Il preflight live in shell ha riletto Linux `6.18.52-radionovelli-ram6-time32`,
hash current r4, p10 `ro`, nessun player o `aplay`, backlight software 0,
GPIO T4B/amplificatore sicuri e `tainted=0`. La cattura e in
`firmware/evidence/serial/u24-live/`.

La candidata r2 `e39422d1c804012f00c4af20c4802b869884bd0e58fe51cbd27fd591568dfca5`
e stata trasferita via COM8 con hash riletto e installata come sola app con
`radio4g-app update`, exit 0. `radio4g-app start` ha mostrato `UI_READY U24`,
Home senza autoplay, p10 `ro`, `tainted=0`. L'utente ha confermato FM udibile
dagli speaker su r2; lo stop successivo e riuscito con scansione `safe=1`,
ricevuta audio, GPIO sicuri, p10 `ro` e `tainted=0`. Un'ulteriore correzione
impedisce a un wake tardivo di riaprire la schermata di arresto: r3
`63a13d102e6e037c7b35d02ac05db07205ee2541c5b0179131a04e8c1f782dd7`
e stata installata, con r2 come `previous`. La r3 ha avviato Home senza autoplay,
p10 `ro`, `tainted=0`; la sua prova di arresto e descritta sotto.
Il launcher U24, hash `7ad594c41d53ec73e45987b59d784533c190356905ecebe3d1ad0aee1546470d`,
e stato copiato per la prima prova nel rootfs RAM. L'initramfs candidato offline
`firmware/ui-prototype/evidence-u24/system/initramfs.cpio.gz`, SHA-256
`b2ad320644eeac7972dff21c9c74dfd3d527384c85cdcfd7787fa81bf1dfae78`,
differisce dalla baseline RTC solo per `/usr/bin/radio4g-app`. E stato
trasferito via seriale con hash riletto, poi lo script di staging ha creato
`/persist/boot/u24-b2ad320644ee` e verificato ancora gli hash di
zImage/DTB/initramfs. Staging exit 0, p10 tornata `ro`, `tainted=0`;
in questa fase la configurazione U-Boot puntava ancora alla directory RTC.

Pressione breve sinistra conserva standby U23. Il livello input emette la
pressione lunga una volta sola dopo 2 s, senza una seconda azione al rilascio;
vale anche dallo standby. La UI mostra "Arresto in corso", ferma la sorgente,
cancella la scansione FM, chiude i servizi posseduti e attende al massimo 15 s
per player e scansione. Emette `UI_SHUTDOWN_REQUEST` solo dopo cleanup senza
fault. Il launcher richiede exit 0, ricevuta audio, GPIO sicuri, nessun
`aplay`, p10 `ro`, `tainted=0`; poi `sync`, `umount /persist`, verifica
l'assenza del mount e chiama `poweroff -f`. Ogni fallimento prima dell'halt
lascia Linux attivo per diagnosi. L'indicazione a display precede il cleanup;
il backlight a zero software non garantisce spegnimento elettrico.

**Prova live r3.** L'utente ha confermato FM udibile dagli speaker; durante
il playback il log mostrava player `2` (`PLAYING`), tuner e amplificatore
attivi, backlight 8, p10 `ro` e `tainted=0`. Pressione lunga sinistra:
`UI_SHUTDOWN_PREPARE player=4 owned=1`, indicazione "Arresto in corso",
audio fermato secondo l'utente. La sua prima impressione di radio spenta
era dovuta a silenzio/display attenuato: la shell seriale ha continuato a
rispondere. Il log ha mostrato `FM_STEP_FAILED phase=shutdown step=0
operation=0 elapsed_ms=2248`, poi `UI_AUDIO_CLEANUP release_confirmed=0`
ed exit 1. Il launcher ha correttamente lasciato il lock di errore e non
ha eseguito sync/umount/halt. Lo snapshot immediato mostrava tuner spento,
unmute basso ma amplificatore ancora alimentato e fault rilasciato:
cleanup U24 **non qualificato**.

La causa riproducibile nel codice e l'attesa bloccante di 2 s per il
messaggio a display, inserita dopo il primo `player_poll`: il primo passo
FM aveva gia avviato il proprio deadline di 1 s. Il ritardo osservato di
2248 ms e coerente con questa sequenza. Non e una prova che UART/T4B o
hardware abbiano fallito. La sorgente PC e stata corretta per mostrare
il messaggio prima del primo poll di cleanup e aggiunge un tentativo
di GPIO sicuri se il cleanup audio fallisce. La correzione e stata poi
installata come r4 e collaudata nella ripresa descritta sotto.

Recupero live: dopo aver constatato UI e `aplay` assenti, i GPIO sono stati
riportati manualmente via FIFO `boardctl` a tuner/amp/speaker sicuri; la
lettura debugfs ha confermato i livelli, p10 `ro`, `tainted=0`. Il PID nel
lock era inesistente; il lock e stato rimosso senza creare una falsa
ricevuta di cleanup. Snapshot finale: r3 current, r2 previous, initramfs
U24 staged con hash riletto, nessun player, GPIO sicuri, PWM 0, p10 `ro`,
`tainted=0`. `radio4g-app shutdown` ha completato `sync` e `umount /persist`
con exit 0; il mount p10 risultava assente, GPIO ancora sicuri e
`tainted=0`. `poweroff -f` ha chiuso i bus USB e il kernel ha scritto
`Power off not available: System halted instead`. Lo spegnimento elettrico
non e stato dimostrato. COM8 e stata chiusa; la radio e lasciata in halt,
pronta per togliere alimentazione fisicamente. Cattura e manifesto SHA-256
in `firmware/evidence/serial/u24-live/`.

**Ripresa con r4.** Un nuovo POR con cattura COM8 ha riavviato automaticamente
la directory RTC e l'app r3 in Home, senza autoplay, p10 `ro`, GPIO amplificatore
sicuri e `tainted=0`. La correzione evita l'attesa bloccante: mantiene
"Arresto in corso" per 2 s continuando a chiamare `player_poll` e
`fm_scan_poll`; mantiene il tentativo di GPIO sicuri se il cleanup audio
fallisce. Build ARM statica riuscita; test input e nove test host del
gestore persistente passati. La release r4
`0767e48e23e8e1682a0c73ec0a059d8b77cfc415f12af32a56f9ae03fc8d5ac3`
e stata trasferita con hash verificato sul target, installata con exit 0
e avviata in Home senza autoplay. r3 e `previous`, p10 `ro`, `tainted=0`.
La nuova cattura e in `firmware/evidence/serial/u24-live2/`. Il gate
successivo ha confermato FM udibile su r4 durante player `PLAYING`, tuner e
amplificatore attivi, p10 `ro`, `tainted=0`. La pressione lunga ha mostrato
il messaggio per poco piu di un secondo secondo l'utente e fermato l'audio.
Il log registra `FM_UART_REPLY request=1/2`, player fermo,
`UI_AUDIO_CLEANUP release_confirmed=1`, `UI_SHUTDOWN_REQUEST
cleanup=confirmed`; GPIO tuner/amp sicuri, p10 ancora `ro`, `tainted=0`.
Questa prima esecuzione usava il launcher RTC e quindi lasciava Linux in
shell. Il launcher U24 verificato `7ad594c4...6470d` e stato poi copiato nel
solo rootfs RAM e la UI r4 riavviata. L'utente ha confermato di nuovo FM
udibile. Alla seconda pressione lunga il display ha mostrato il messaggio,
l'audio si e fermato e la console ha registrato cleanup UI/audio/BT,
GPIO sicuri, `U24_TAINTED 0`, p10 `ro`, `U24_SYNC_COMPLETE`, unmount ext4
e `U24_STORAGE_UNMOUNTED`, poi `poweroff -f`. Il kernel ha terminato con
`Power off not available: System halted instead`. Il percorso ordinato e
verificato; non e dimostrato lo spegnimento elettrico.

Dopo POR il valore U-Boot precedente `radio4g_path=/boot/rtc-e5476c7bb34261ea`
e stato registrato. Un primo POR ha fallito prima del prompt con
`Set switch31 mode error!` / `setup pmic mode error!`; il POR successivo
ha raggiunto U-Boot, senza indicare la causa del primo errore. Con
`radio4g_path` soltanto volatile la directory staged U24 ha superato
caricamento, boot Linux e Home silenziosa: launcher/app/immagine letti con
hash corretti, GPIO audio sicuri, p10 `ro`, `tainted=0`. Dopo stop e
smontaggio ordinati, `saveenv` ha salvato la sola modifica
`radio4g_path=/boot/u24-b2ad320644ee`, lasciando `bootcmd` e rescue
invariati. Un `run bootcmd` manuale e poi un POR con autoboot non interrotto
hanno entrambi avviato Linux/UI dalla directory U24. Snapshot finale dopo
POR: launcher `7ad594c4...6470d`, app r4 `0767e48e...d5ac3`,
initramfs `b2ad3206...ae78`, Home senza autoplay, nessun player/`aplay`,
amplificatore sicuro, p10 `ro`, `tainted=0`. Il tuner era acceso per la
scansione FM silenziosa automatica, come su U23. La radio resta accesa in
Home. Per ripristinare il boot RTC precedente:
`setenv radio4g_path /boot/rtc-e5476c7bb34261ea; saveenv` in U-Boot.
L'app `previous` e r3; rollback richiede `radio4g-app stop` e stato sicuro.

Verifiche PC: build ARM statica e `--version` live; test input per soglia,
repeat, release, standby e wake; nove test del gestore persistente per
update/rollback, rifiuto GPIO/player residui, storage non montato ed errore
di umount. La suite PC completa non e passata per warning GCC preesistenti
in `sd_catalog.c` con `-Werror`, esterni alla modifica U24. Il percorso
FM end to end e il boot persistente sono verificati. Restano da qualificare
la pressione lunga durante Web/CD/Bluetooth, timeout ed errori di cleanup
indotti live, e un secondo arresto partendo **dal** boot automatico U24
(la prova end to end usava lo stesso launcher e app, ma launcher copiato
nel rootfs RAM). Il test discriminante piu semplice per quest'ultimo
limite e FM udibile dopo POR, pressione lunga e cattura di ricevuta audio,
GPIO, sync, unmount e halt. Per le altre sorgenti: una riproduzione udibile
ciascuna, pressione lunga e medesimo snapshot finale. Il messaggio kernel
`System halted instead` dimostra che il poweroff Linux non e disponibile;
una misura delle rail o osservazione alimentazione separata resta necessaria
per qualificare lo spegnimento elettrico. Il fallimento PMIC al primo POR
non e stato riprodotto: discriminante piu semplice e registrare il prossimo
POR normale con cattura seriale, senza cambiare configurazione.

### U25: data/ora e diagnostica — candidata U24 r4

La modifica applicativa parte dalla release U24 r4 senza modificare kernel,
initramfs, bootloader, launcher o altre partizioni. In Impostazioni > Data e ora
la UI mostra separatamente l'ora Linux UTC, la lettura RTC, l'origine e la
validita. L'inserimento manuale richiede `AAAA-MM-GG HH:MM` UTC con calendario
valido (2020–2099): scrive l'RTC, lo rilegge, aggiorna `CLOCK_REALTIME` e
mostra eventuali fallimenti distinti. Un'azione separata conferma che l'utente
ha confrontato l'ora con una fonte esterna affidabile; solo dopo una nuova
rilettura concorde RTC/Linux crea il marker HTTPS volatile di U15, valido al
massimo 24 ore e legato a boot ID e tempo monotono. L'impostazione non prova
la retention RTC. Il marker seriale U15 resta disponibile.

Diagnostica legge passivamente stati reali di player, Wi-Fi, Bluetooth e ora;
non avvia sonde periferiche. Il pulsante **Aggiorna ora da Internet** avvia su
richiesta tre query SNTP indipendenti (`time.cloudflare.com`,
`time.google.com`, `pool.ntp.org`), pretende almeno due risposte valide
concordi entro 2 s, poi scrive e rilegge RTC, aggiorna Linux e crea il marker
HTTPS soltanto dopo confronto RTC/Linux. Le risposte NTP non sono autenticate
crittograficamente: la convergenza di due sorgenti e un controllo operativo,
non una prova contro un avversario di rete. Assenza rete, disaccordo e guasti
RTC/Linux lasciano HTTPS bloccato. Nessuna sonda invasiva e automatica.

Preflight U25 su COM8, prima dell'update: Linux
`6.18.52-radionovelli-ram6-time32`, app U24 r4
`0767e48e23e8e1682a0c73ec0a059d8b77cfc415f12af32a56f9ae03fc8d5ac3`,
`hctosys=0`, RTC con `Power loss detected, invalid time`, Linux al 1970,
p10 `ro`, `tainted=0`. Questo boot e il ramo in cui una data RTC plausibile
non puo sbloccare HTTPS da sola. Build e catture locali in
`firmware/ui-prototype/evidence-u25/` e `firmware/evidence/serial/u25-live/`.
La release applicativa U25 r2 `74bc79dba83e3f890b44d514230cfe953264565960de07fb8520d7ccd86fd820`
e stata trasferita via COM8, decompressa e verificata, installata con
`radio4g-app update` e riletta identica su p10. `previous` punta alla prima
candidata U25 `2c5efe42...65076`; la release U24 r4 resta conservata sotto
`/persist/app/releases/0767e48e...d5ac3`. Launcher/initramfs U24 invariati.
La UI r2 e ripartita in Home senza autoplay, con
`time_source=Origine non verificata`, `time_validity=Ora non attendibile per HTTPS`.
Sul display sono stati confermati ora Linux 1970, origine e validita attese,
e i pulsanti di aggiornamento richiesti. Il controllo seriale dopo update
trova `hctosys=0`, p10 `ro`, `tainted=0`, nessun `aplay`, amplificatore
power/unmute bassi e fault alto; tuner acceso dalla scansione silenziosa FM.
La r1 leggeva RTC ogni secondo con la pagina aperta: con OS=1 il driver
stampava ripetutamente `Power loss detected`. La r2 rilegge all'apertura,
su comando e dopo transizione della sincronizzazione; il problema e stato
corretto prima del collaudo funzionale.

PC: build ARM statica riuscita; QEMU `--version` e `--time-status` eseguiti;
test del parser (date bisestili, intervalli e input malformati) passato; 36/37
CTest passati, inclusi Web/FM/CD/BT/Wi-Fi/standby, con unica failure
`simulator-navigation` alla vecchia asserzione che un tocco riporta
`CONTROL_SHUTDOWN_PREVIEW` ad `AWAKE` dopo U24. L'arresto U24 live non e
annullabile in quel modo. Il test isolato Web stream e il form passano anche
dopo le modifiche U25. L'input non valido `2026-02-30 10:00` provato live via
CLI ha restituito errore e lasciato Linux al 1970. Una regolazione valida
via CLI con riferimento all'ora UTC del PC ha prodotto `UI_TIME_SET
source=manual rtc_write_read=ok os_set=ok https_trusted=0`,
Linux e RTC `2026-10-06 22:39:00 UTC`, `hwclock` exit 0. Il flag
`hctosys` resta 0: descrive il boot prima della regolazione, non la validita
corrente dell'RTC. Un secondo controllo 16 s dopo ha trovato RTC/Linux in
avanzamento concorde; il marker HTTPS era ancora assente. Il comando rete
senza Wi-Fi (`wlan0` assente) ha riportato meno di due risposte NTP valide,
exit 1, senza cambiare i due orologi o creare il marker.

La modifica touch su r3 ha funzionato con il pulsante Salva: il display ha
mostrato `2026-10-07 00:50`, confermato dall'utente. Quel valore era stato
trattato come UTC, mentre era l'ora italiana; la discrepanza di due ore e
stata rilevata con l'orologio del PC. Il CLI ha ripristinato Linux/RTC a
`2026-10-06 22:51 UTC`, scrittura e rilettura riuscite. La release finale
converte l'input **Ora italiana** (CET/CEST) in UTC, mostra insieme Italia,
Linux e RTC e rifiuta l'ora inesistente o ambigua dei cambi stagionali;
test PC della conversione superati.

La sincronizzazione Internet su r2 e riuscita live dalla Diagnostica dopo
connessione Wi-Fi: log `UI_TIME_NETWORK result=success rtc_os_match=1
https_trusted=1`, marker volatile `ui-network-ntp`, Linux/RTC concordi alle
22:48 UTC, Wi-Fi con IP `10.99.2.70/24` e default route. L'utente conferma
HTTPS operativo e audio Web udibile; log Web mostra decoder MP3 e AAC attivi.
Durante l'ascolto l'amplificatore era acceso, p10 `ro`, `tainted=0`. Il gate
rete→ora→HTTPS/Web e verificato per la sessione, senza dimostrare retention
RTC dopo arresto elettrico. L'update successivo ha fermato Web/Wi-Fi con
cleanup, senza autoplay alla ripartenza.

Release corrente r4 `2eb57d429bbe7aae46b41967deb17f3f60c3e2587655e13e702c92ca350b4e4b`:
transfer COM8 e hash riletti, current r4, previous r3
`1422f9ffe5276702cee11595a845d13cd222ecf81e6269421655d2d9aa288eb6`,
p10 `ro`, `tainted=0`, Home senza autoplay. Il launcher U24 e il boot
persistente non sono cambiati. R4 aggiunge conversione Italia→UTC, mostra
il pulsante Internet anche in Data e ora e rimuove un marker HTTPS preesistente
prima di cambiare l'orologio; la sola regolazione resta non attestata.
Il controllo passivo r4 trova Linux/RTC concordi alle 22:58 UTC,
`hctosys=0` storico del boot, nessun `aplay`, tuner e amplificatore sicuri.
Il vecchio file marker di r3 esiste, ma `--time-status` lo respinge dopo il
salto d'ora: `https_trusted=0`. Il prossimo collaudo mirato e il confronto
visivo Italia/UTC e una breve regressione FM/Stop su r4. CD non ripetuto:
nessun disco disponibile; Bluetooth disponibile ma non necessario a chiudere
il percorso temporale, mantenendo i gate U22 gia verificati.

Il controllo mirato r4 e riuscito su conferma dell'utente: ora italiana
mostrata coerente con Linux/RTC UTC a due ore di distanza, FM udibile e Stop.
La cattura seriale finale mostra `FM_SCAN_CLEANUP safe=1`, nessun `aplay`,
tuner e speaker disabilitati, amplificatore power/unmute bassi e fault alto,
p10 `ro`, `tainted=0`, Linux e RTC concordi. La UI resta in Home e la radio
alimentata; non e stato eseguito un nuovo POR ne un arresto U24. Confidenza
alta per la sincronizzazione rete e Web/HTTPS osservati su r2 e per la
conversione Italia/UTC con FM/Stop su r4. Il limite piu semplice da
discriminare in futuro e la retention RTC dopo arresto elettrico reale;
serve prima una modalita di spegnimento elettrico qualificata. Il sync NTP
multi-server non e autenticato; una fonte temporale autenticata richiede
un gate separato se diventa requisito di sicurezza.

Rifinitura finale richiesta dall'utente: nella pagina Data e ora due chiamate
adiacenti disegnavano lo stesso titolo nel corpo. Rimossa la seconda, senza
cambiare logica temporale o layout dei controlli. Build ARM riuscita;
nessun nuovo test visivo richiesto. Release corrente
`4a6ecd783401115c0d973d6f49948216fcbf3ac8e56f1d353c1628c5c02ee5aa`
trasferita su COM8, hash letto dopo installazione, `previous` r4
`2eb57d42...0b4e4b`, Home senza autoplay, p10 `ro`, `tainted=0`, nessun
`aplay`, amplificatore sicuro. Cattura e manifesto in
`firmware/evidence/serial/u25-title-fix/`. La validazione funzionale U25
rimane quella della sessione precedente; la riga di titolo rimossa e
verificata nel diff e dalla compilazione, senza nuova osservazione visiva.

### U22: Web e CD verso Bluetooth, ascolto live verificato

La candidata U22 parte dalla release U21 pulita
`6f6ea885f17bf4ec031eef4e7ccad8009f4e9f6d7d28e97cc8a2d3a0e214695e`.
Il primo bundle installato `bundle-u22-r6.tar.gz` sotto
`firmware/ui-prototype/evidence-u22/` ha SHA-256
`6d2bc9774d83c3acf7a644dba201ebbc4b8aaa4a55adf1322bfb608a6c237cc1`;
l'app ARM ha SHA-256
`6971f8ad55a01302fc6045cd60c6e5861d1d14d2c651531cd9e67abfa69eaab3`.
Le candidate `bundle-u22` e `bundle-u22-r2`..`r8` sono superate: la release
corrente e r9, descritta sotto. r6 ha superato i test offline ed e stata
trasferita come sola app; Web->BT e stato ascoltato live con r6.
Il rollback precedente a U21 (`070711b2...b3b0312`) e distinto dalla release
U21 inizialmente registrata come `previous` dopo l'installazione r6.

La UI pubblica come target soltanto un dispositivo BlueZ `Connected`, con
servizi risolti, Audio Sink e PCM BlueALSA A2DP Source/sink. Il sink condiviso
apre `/usr/bin/aplay` senza shell, con MAC esplicito e PCM `bluealsa` che
incorpora `plug` nella configurazione U28a. Invia campioni S16_LE stereo:
CD fornisce 44,1 kHz e Web conserva il rate decodificato
44,1/48 kHz. Il primo tentativo CD a 44,1 kHz e stato rifiutato da BlueALSA
nonostante `plug`; da r8 l'app converte esplicitamente ciascun settore CD
di 588 frame a 640 frame/48 kHz prima di `aplay`. Volume e mute sono
applicati ai campioni Bluetooth; l'attenuazione CD preesistente di 12 dB
precede questo controllo. L'amplificatore rimane spento nel percorso BT.
Il banner mostra speaker, Bluetooth candidato, attesa o errore d'uscita.

Quando le cuffie si connettono durante Web/CD sugli speaker, il worker spegne
prima amplificatore e route speaker, poi apre il sink BT. Lo ricontrolla anche
prima dell'unmute dopo le attese hardware. Dopo il primo uso BT la sessione
rimane vincolata al medesimo MAC: perdita link e disconnessione chiudono
`aplay` senza fallback. Web scarta campioni durante l'attesa; CD sospende la
lettura sul settore corrente. Il ritorno del medesimo PCM riapre BT
automaticamente. Stop chiude decoder/lettore, sink e GPIO; un nuovo Play
senza link costituisce una nuova sessione speaker. Un errore di apertura o
scrittura BT e mostrato e ritentato in silenzio, mai trasferito agli speaker.
La posizione CD e il settore gia consegnato alla pipe, non la posizione
acustica dentro la cuffia; l'eventuale buffer A2DP resta da misurare live.

La build PC ha superato 36/36 CTest, inclusi i nuovi test con sink
simulato per link iniziale, switch Web/CD, perdita/ritorno Web/CD, apertura
fallita, GPIO spenti, Stop, 44,1/48 kHz, MAC esplicito e attenuazione/mute.
La build ARM statica e `--version` sotto QEMU sono riuscite. `aplay` ARM con
configurazione ALSA U28a ha accettato la stringa `bluealsa:DEV=...,PROFILE=a2dp`
a 44,1 e 48 kHz e ha raggiunto la richiesta D-Bus; senza daemon BT in QEMU
l'apertura del PCM termina come previsto. Queste verifiche non provano codec,
conversione o ascolto reali. Il packager U22 confronta l'initramfs
U28a archiviata e inserisce nel manifesto gli hash di `aplay`, libasound,
plugin/config ALSA/BlueALSA e stack U21. Il bundle comprende app, copia gzip
e helper volatile U21, ma l'update persistente sostituisce la sola app.

**Gate live residui:** CD speaker->Bluetooth durante Play richiede un link
BlueZ riuscito (il tentativo live ha restituito `le-connection-abort-by-local`);
misurare latenza e indurre un errore A2DP persistente. `radio4g-app rollback`
ora ritorna a r8; U21 resta archiviata come release separata e va ripristinata
con update esplicito dopo verifica SHA. FM->BT attende la cattura PCM T4B.

**Installazione live, 6 ottobre 2026:** cattura seriale avviata su COM8 con
`tools/serial/plink-session.mjs` in `firmware/evidence/serial/u22-live/`.
Preflight: Linux 6.18.52, current U21
`6f6ea885f17bf4ec031eef4e7ccad8009f4e9f6d7d28e97cc8a2d3a0e214695e`,
previous `070711b2...b3b0312`, p10 `ro`, `tainted=0`, player=0 e GPIO
amplificatore sicuri. `RUNTIME-SHA256SUMS` trasferito in `/tmp`: tutti i
15 file richiesti, inclusi ALSA/BlueALSA, hanno restituito `OK` e il comando
`sha256sum -c` e terminato con zero. L'app U22 trasferita in `/tmp` via XMODEM
ha superato SHA-256 e `--version`. `radio4g-app update` ha restituito zero:
current `6971f8ad55a01302fc6045cd60c6e5861d1d14d2c651531cd9e67abfa69eaab3`,
previous U21 `6f6ea885...14695e`, hash current riletto uguale, p10 tornata
`ro`, `tainted=0`. Helper U21 `status` ha confermato BlueZ 5.85 e BlueALSA
4.3.1 con solo A2DP Source; `radio4g-app start` riuscito, Home senza autoplay,
`player=0`, Beats associate ma disconnesse, speaker power/unmute bassi e fault
alto. L'utente ha poi connesso Beats e Wi-Fi. L'orologio era al 1970:
`date -u` da solo non ha sbloccato HTTPS; il comando documentato
`--web-trust-time` con epoch UTC da console seriale ha creato il marker
volatile del boot (`RC=0`). Web ha quindi aperto decoder HTTPS e
`aplay -q -D bluealsa:DEV=F0:D3:1F:3D:29:F7,PROFILE=a2dp -t raw -f S16_LE
-c 2 -r 48000 -`. L'utente ha ascoltato Web nelle Beats con speaker muti;
ha confermato volume, mute e Stop, silenzio speaker durante la perdita del
link, ripresa nelle stesse Beats e passaggio speaker->Beats a Web gia avviato.
La seriale ha mostrato GPIO amplificatore spenti durante BT e perdita.
Dopo Stop nessun decoder o `aplay` era attivo; current hash U22 integro,
previous U21, p10 `ro`, GPIO sicuri e `tainted=0`. CD non e stato provato:
l'utente non aveva un disco. La cattura e in
`firmware/evidence/serial/u22-live/`, con SHA-256 dei cinque file in
`firmware/evidence/serial/SHA256SUMS.txt`; FM->BT e U18-U20 restano ai loro gate.

**CD live e release finale, 6 ottobre 2026:** dopo POR con lettore Initio
`13fd:1140` e disco inserito, la radio ha avviato U22 r6 integra; p10 `ro`,
GPIO sicuri, `tainted=0`. Il helper volatile U21 e stato trasferito in `/tmp`
e riavviato; 15 hash runtime hanno restituito `OK`. I bond erano persi perche
in RAM: l'utente ha riassociato le Beats. Il primo Play CD ha letto la TOC
di 10 tracce e prodotto PCM S16 stereo a 44,1 kHz, ma BlueALSA ha rifiutato
gli hw params a 44,1 kHz. La r8 ha introdotto conversione esplicita
588 frame/settore a 640 frame/48 kHz; l'utente ha ascoltato il CD nelle Beats
con speaker muti e verificato volume, mute e Stop. Letture CD successive hanno
mostrato arresti intermittenti; una lettura diretta di cinque secondi della
traccia 5 e riuscita. La r9 ritenta fino a cinque volte lo stesso settore
e registra settore/`errno`: `CD_READ_RETRY ... last_errno=5` e stato osservato
live e recuperato, seguito da oltre un minuto di ascolto CD continuo nelle
Beats senza suono speaker.

La r9 corrente e `bundle-u22-r9.tar.gz` in
`firmware/ui-prototype/evidence-u22/`, SHA-256
`07588e21ac74fb597408ce08dbb1fd5cfec8c893d5d9dded31b1aac031585374`;
app ARM SHA-256
`7aaad88978c14df26e3bc4c98a0f581f89c1a3df6daa19adaf9026aeabfd54d0`.
Il test PC completo r8 ha dato 36/36 CTest; dopo il retry r9 il test CD
mirato, incluso un `EIO` transitorio simulato, e passato. Build ARM e
`--version` QEMU riusciti. r8 e r9 sono state trasferite via XMODEM con SHA
verificato sul target e installate come sola app. Con r9 in Play CD,
`aplay` usava `bluealsa:DEV=F0:D3:1F:3D:29:F7,PROFILE=a2dp`, S16 stereo
48 kHz; GPIO amplificatore spenti. La disconnessione seriale delle Beats ha
chiuso il sink e lasciato speaker muti; la riconnessione nella stessa sessione
ha riaperto `aplay` e l'utente ha sentito riprendere il CD nelle Beats.
Un nuovo Play senza link ha suonato sugli speaker, come previsto. Il tentativo
di connettere le Beats durante quella sessione non ha stabilito il link
(`le-connection-abort-by-local`): il passaggio CD speaker->BT non e prova
acustica live, pur coperto offline. La navigazione in Impostazioni non ferma
di per se la riproduzione nella r9 osservata; gli arresti CD iniziali
coincidevano con errori di lettura non recuperati.

Su richiesta dell'utente U22 e accettata con questi limiti registrati.
Stop/start finale dell'app ha lasciato Home senza autoplay, nessun `aplay`,
DVD e amplificatore spenti, p10 `ro`, `tainted=0`; current r9 con SHA riletto,
previous r8 `55482126fc546d3e0c4f3366c7aef9a6a8e00f4d1005426e398b8fe27e916216`.
Cattura CD in `firmware/evidence/serial/u22-cd-live2/`; hash nel manifesto
seriale. FM->BT e U18-U20 restano fuori da questa promozione.

### U18, U19 e U20: bundle microSD, candidata offline

**Bundle separato preparato e verificato offline; U18-U20 mantengono tre gate
live aperti.** Il binario U22 installato ne incorpora il codice senza
costituire collaudo microSD. Il 6 ottobre 2026 l'utente aveva rinviato
installazione e prove del bundle separato sulla radio.
U16/U17 restano concluse per v1; questa candidata non le riapre. Il working
tree iniziale era pulito su `main`, HEAD `966ef4dd209c38c4860eae61cf493e54c9572f04`.
Prima del rinvio il solo preflight seriale ha riletto la app installata
`070711b23d6560849309976191a96cdf1438b8a967c6d11d55f00a974b3b0312`,
previous `d2da3575...de15398`, Linux 6.18.52, p10 `ro`, un solo boardctl,
amplificatore sicuro, player fermo e `tainted=0`. Non sono stati eseguiti
update o playback microSD. COM8, inizialmente occupata dalla precedente
cattura U17, e stata riaperta solo dopo averla chiusa; anche la nuova cattura
e ora chiusa. Il reader `0424:2240` **non compariva** nel preflight, mentre
hub e lettore CD erano presenti: non attribuire questo alla sola assenza
della scheda e non dichiarare verificata la sua enumerazione persistente.

La candidata ARM statica e `firmware/ui-prototype/evidence-u18-u20/radio4g-ui-u18-u20`;
SHA-256 `8fd505ea185254b87a7984147fe9e108956ac6027548baea0ef02c9b1be5ea2c`.
La cartella contiene log build/test, campioni, schermate, manifesti e
configurazione media. La cattura preliminare e in
`firmware/evidence/serial/u18-u20-live/`; entrambi i percorsi sono fuori Git.
Kernel, initramfs, DTB, bootloader, launcher persistente e procedure RAM
congelate non sono modificati. Il bundle aggiorna soltanto il binario app.

**U18, indice:** worker indipendente dall'audio; reader identificato da
`0424:2240`, hub `0424:2514`, porta `*-1.4`, controller `2184200.usb` e
disco rimovibile. Nessun `/dev/sda` fissato o fallback MMC. Impone
`BLKROSET`/`BLKROGET` su disco e partizione prima dei metadati; ammette un
solo filesystem sul disco intero o una sola partizione. Mount exFAT/FAT o
ext4 in `ro,nosuid,nodev,noexec,noatime`, con `noload` per ext; rilettura
`/proc/mounts`. Rifiuta mount gia presenti e partizioni ambigue; nessun
fsck, formato, scrittura o reset globale USB. SCSI TEST UNIT READY
read-only rileva anche rimozione con capacita kernel ancora memorizzata.
L'estrazione invalida la generazione dell'indice e le selezioni in coda;
lo smontaggio attende il rilascio del file da parte del player.

Scansione ricorsiva progressiva e annullabile, estensioni MP3/WAV senza
distinzione maiuscole, symlink esclusi. Lista verticale unica con nome e
percorso secondario, ordinamento finale nome/percorso, sette righe grafiche
riutilizzate durante lo scorrimento. Limiti espliciti: 2048 file, 1023 byte
per percorso relativo e profondita 64; limite raggiunto e percorsi saltati
sono segnalati. Durante la scansione la lista e esplorabile; la selezione
audio si abilita a completamento o annullamento, sull'indice parziale.
Aprire Musica/cambiare scheda avvia solo l'esplorazione, senza autoplay
o interruzione di FM/Web/CD. Rileggi e disabilitato durante playback SD.

**U19, WAV:** RIFF/WAVE PCM unsigned 8 bit, signed little-endian 16/24/32 bit
e float little-endian 32 bit; mono/stereo, 8..96 kHz. Campioni PC e ARM/QEMU
a 8, 44,1, 48 e 96 kHz per ciascun tipo. A-law, multicanale, file invalidi
e WAV troncato della fixture sono rifiutati; altri codec WAV, RIFX, RF64 e
varianti non campionate non sono qualificati. FFmpeg converte in S16 stereo
48 kHz con attenuazione fissa di circa 12 dB; sink PCM condiviso col Web,
volume iniziale 33%, massimo raw 12/31, soli speaker interni. Worker audio
e decoder figlio isolato, buffer PCM limitato, sequenza sicura
power/fault/unmute e cleanup inverso; nulla nel callback touch.

**U20, MP3:** stesso indice/player/sink, FFmpeg 8.0.3 gia usato dal Web,
decoder `mp3float`; nessuno stack alternativo. CBR/VBR mono/stereo,
frequenze campionate 8/11,025/12/16/22,05/24/32/44,1/48 kHz. I campioni
con Xing/LAME verificano durata entro 120 ms e seek confrontato byte per
byte con la decodifica completa. Durata visualizzata a secondi interi;
MP3 senza indice affidabile puo avere durata stimata. Non si garantisce
il rilevamento di ogni MP3 parzialmente corrotto accettato da FFmpeg.

Pausa/ripresa, Stop, precedente/successiva, seek +/-10 s, Repeat traccia,
Casuale senza duplicati nello stesso ordine e fine elenco condividono la
semantica CD. Il decoder finito scarica i frame residui a EOF. Seek e
ripresa riaprono il file e decodificano/scartano dall'inizio fino al frame
PCM richiesto: esatti nei campioni provati, ma costo proporzionale alla
posizione; dopo 15 s senza progresso si ferma con errore. Latenza su brani
lunghi e throughput del SoC restano da misurare live; file oltre 2 GiB
non qualificati. Una syscall storage
gia nel kernel puo ritardare il worker; join limitato e cleanup non
confermato bloccano la promozione/nuove partenze. Nessun riavvio automatico
del playback alla reinserzione.

Verifiche offline: **30/30 CTest passati**, con contratti storage/scanner,
player con decoder reale e GPIO/PCM simulati, selezione obsoleta dopo
reinserzione, controlli e transizioni verso FM/Web/CD; test LVGL con tutti
i cataloghi collegati, 2048 righe virtuali e ID senza sovrapposizioni.
Regressioni FM, Wi-Fi, Web MP3/HTTPS/AAC/HLS e CD incluse. Un ulteriore
test mirato passa anche due ripetizioni reali della stessa traccia e un
ciclo shuffle completo senza duplicati, fino a fine elenco, con decoder
reale e sink simulato. Build ARM,
`--version` e decodifica/seek dei campioni con **lo stesso binario ARM**
sotto QEMU. Questi test non provano audio acustico, touch, mount o tempi
hardware. Script riproducibili: `prepare-sd-fixtures.py`,
`build-web-media.sh host|arm`, `build.sh`, `build-linux.sh` e
`tests/sd_media_test.py` (opzione
`--arm` per QEMU); directory di build e media come in U15.

Su successiva richiesta esplicita dell'utente la microSD e stata preparata
**sul PC**, volume D: exFAT `UBUNTU 24_0`, reader USB SD da 64.021.856.256 byte.
Solo la cartella `Radio4G-U18-U20` e stata aggiunta, con 50 campioni audio
(48 supportati, due negativi), tre file invalidi/troncati e manifesti.
Il WAV originale e preservato con hash prima/dopo; copie verificate con
SHA-256. Questa autorizzazione alla preparazione PC non cambia il vincolo
read-only sulla radio.

Gate da eseguire **sulla medesima release finale**, dopo preflight e update
app-only con hash riletto e rollback `070711b2...b3b0312` disponibile:

- **U18:** prima enumerazione certa del reader sotto Linux persistente;
  supporto assente/presente, sottocartelle/omonimi, annullamento, rimozione
  durante scansione e reinserzione; mount/flag RO e touch reattivo.
- **U19:** WAV udibile sugli speaker, tutti i controlli, volume/mute,
  fine elenco, file negativo, rimozione durante playback/pausa e cambio
  sorgente con rilascio sicuro; conferma acustica esplicita dell'utente.
- **U20:** CBR/VBR mono/stereo e frequenze rappresentative, durata/seek,
  EOF ed errori, ascolto e controlli dalla medesima lista; misurare il seek
  su un brano lungo, senza estendere il supporto per deduzione.

Regressioni mirate FM, Wi-Fi/catalogo/playback Web e CD; cleanup con nessun
decoder/file SD residuo, scheda smontata, GPIO sicuri, p10 `ro`, `tainted=0`.
Confidenza alta nei test offline descritti; nessuna nuova qualifica live.
Il prossimo discriminante e identificare il reader USB persistente senza
toccare kernel o risorse condivise col CD.

### U16 e U17: bundle CD applicativo

**Stato finale: U16 e U17 concluse per v1 (6 ottobre 2026).** L'utente
conferma che tutti i punti del collaudo sono gia stati verificati con esito
positivo anche in un'altra chat e richiede di registrarne la chiusura.
Sono quindi accettati come superati: TOC e durate, selezione e scorrimento
tracce, ascolto CD sugli speaker interni, Stop, Pausa/Riprendi,
Precedente/Successiva, Seek nei due versi, Repeat della traccia corrente,
Casuale, fine disco ed Espelli con stato disco assente.

La chiusura funzionale si basa sulla conferma esplicita dell'utente;
le sezioni successive conservano la cronologia delle prove e dei gate
allora aperti, superati da questa conferma finale. Ultima release
identificata in questa sessione:
`070711b23d6560849309976191a96cdf1438b8a967c6d11d55f00a974b3b0312`.
Su questa release sono osservati localmente i comandi Pausa/Riprendi e
Precedente/Successiva correttamente instradati, oltre a 25/25 CTest,
update con hash riletto, rollback disponibile, p10 `ro` e `tainted=0`.
I transcript e l'hash delle ulteriori prove nell'altra chat non sono
stati acquisiti qui: non si attribuisce loro una nuova cattura locale.
Il cleanup sicuro e documentato nelle prove precedenti; non e stata
eseguita una nuova verifica finale hardware per questo aggiornamento
documentale. Nessuna estensione della qualifica a uscite diverse dagli
speaker interni. Confidenza alta nella correzione del dispatch osservata
live; completamento degli altri test attestato dall'utente.

U16 e U17 condividono una sola release dell'app, ma hanno gate separati.
Il codice ora offre in Musica una lista TOC con numero e durata, selezione
traccia e player CD-DA sugli speaker interni; stato disco assente,
rilettura automatica e Stop appartengono a U16. Pausa/ripresa, traccia precedente e
successiva, seek a passi di 10 s, repeat della traccia corrente, shuffle senza duplicati
nello stesso ciclo, fine disco ed eject appartengono a U17. Aprire Musica
non avvia audio. Il cambio sorgente usa il proprietario unico del player;
non abilita nuove uscite.

Il worker CD mantiene TOC, ioctl e PCM fuori dal ciclo touch. Alimenta J8
solo quando richiesto, usa `CDROMREADAUDIO` per 2352 byte/settore senza
byte swap, TinyALSA a 44,1 kHz S16_LE stereo con 588 frame per periodo,
attenuazione digitale di 12 dB e volume iniziale 6/31; il volume e limitato
al massimo 12/31 gia provato con la manopola. Route DAC e sequenza
power/fault/unmute seguono la prova CD congelata; Stop applica mute subito
e il cleanup inverso nel worker. Il player impone 30 s all'avvio e 12 s
al rilascio CD. L'attesa del device e limitata a 10 s e quella per lo
spin-up a 10 s; una ioctl CD-ROM gia entrata nel kernel non e annullabile
sincronamente. In quel caso il player passa a fault, blocca altre partenze,
e l'uscita dell'app tenta il ripristino GPIO con join limitato a 5 s.

**Verifiche offline:** build host con 25 CTest passati, incluso contratto CD
con supporto assente, TOC sintetica, 12 settori CD-DA e controllo dei byte
attenuati, pausa/ripresa, seek, fine disco, rilascio ed eject; test UI simulato con selezione,
controlli e schermate TOC/disco assente. Build ARM statica e `--version`
via QEMU riusciti. Il binario stripped candidato ha SHA-256
`6ba0cbc1e61bcd459c21782110704d7259ec1c7617a858006021ade167a851b3`
ed e conservato in `firmware/ui-prototype/evidence-u16-u17/` con build,
test e screenshot. Il test PC non dimostra tempi reali del drive, audio
acustico, touch fisico, eject meccanico o cleanup sulla radio.

**Gate live U16 ancora aperto:** identificare la release U15 in p10 `ro`,
unico boardctl, GPIO sicuri e `tainted=0`; installare solo l'app con hash
verificato e rollback; vedere TOC e stato assente, selezionare una traccia,
udire musica dagli speaker, Stop e cleanup. **Gate live U17 ancora aperto:**
provare ciascun controllo, limite traccia, fine disco, eject e reinserimento
nella stessa release, con risposta touch e cleanup. I controlli mirati FM,
Wi-Fi/catalogo e Web restano separati da una nuova qualifica completa.

Primo tentativo di preflight COM8: la porta era presente e non risultava
occupata, ma la cattura non ha ricevuto prompt Linux ne risposte verificabili
ai comandi read-only. Non si deduce da questo se la radio fosse spenta o se
la seriale non rispondesse. Nessun trasferimento, update, mount o prova
acustica e stato eseguito; Plink e stato chiuso e COM8 liberata. Cattura
e manifesto SHA-256: `firmware/evidence/serial/u16-u17-live/`. Confidenza
alta nella build e nei contratti PC, nulla per U16/U17 sulla release live.
Il discriminante piu semplice e un avvio normale osservato su COM8, poi
preflight U15/p10/GPIO prima di inviare l'unico binario U16+U17.

Il successivo cold boot automatico e stato catturato su COM8: Linux
`6.18.52-radionovelli-ram6-time32`, app U15 con SHA-256
`baecf196c8e1a9447375a4bf6634a249b171dbb715ba885f17a3f91173fdff13`,
p10 `ro`, boardctl unico e `tainted=0`. La scansione FM silenziosa rendeva
`dab_power=1` ma l'amplificatore era sicuro; `radio4g-app stop` ha chiuso
con codice 0, `FM_SCAN_CLEANUP safe=1` e `UI_AUDIO_CLEANUP release_confirmed=1`,
quindi `dab_power=0`. La sola app U16+U17 e stata inviata in `/tmp` via
XMODEM con hash target uguale al candidato, poi `radio4g-app update` ha
restituito 0. Current e `6ba0cbc1...67a851b3`, previous e la U15
`baecf196...fdff13`, p10 ancora `ro`. `start` ha riportato
`UI_READY U16+U17 ... autoplay=off`, catalogo 1617/2, `tainted=0`.

**U16 live sulla prima release:** il TOC ha letto 10 tracce (`1..10`);
l'utente ha visto numeri e durate, udito musica corretta dagli speaker,
confermato touch e Stop. L'eject ha prodotto `CD_EJECT ok=1` e stato
disco assente; l'utente conferma il funzionamento delle altre azioni U16.
Stop app finale 0, 183 report touch, 48 press/release, cleanup audio e Wi-Fi
confermati, p10 `ro` e `tainted=0`. Confidenza alta per il percorso U16
provato. Restava un difetto UI: l'elenco aveva pagine da quattro tracce
anziche scorrimento verticale desiderato; U16 verra chiusa solo dopo la
verifica sul pannello della correzione.

**U17 live sulla prima release:** sono comparsi comandi seek, next,
repeat/shuffle ed eject nel log, con player e touch reattivi; l'utente
conferma musica e controlli generalmente funzionanti. Repeat pero
ripeteva il disco a fine elenco, mentre l'utente chiede la traccia
corrente. La correzione cambia il limite della traccia e mostra
`Ripeti 1`/`Ripeti 1 ON`, con chiarimento sul display. I test PC
verificano il riavvio della stessa traccia e lo scorrimento verticale
con 10 elementi. Fine traccia con Repeat, shuffle e fine disco restano
da qualificare acusticamente live, quindi U17 non e chiusa.

La correzione e stata costruita come solo binario app, 25/25 CTest PC e
build ARM/QEMU riusciti. SHA-256 della release corretta:
`5467086aa01e545ba40639e3ce23814a17c81001a2326c51f99da3985ecd81ea`.
Preflight dopo Stop della prima release: p10 `ro`, un boardctl, amp, speaker,
DVD e tuner spenti, `tainted=0`. La stessa cattura COM8 ha trasferito il
binario corretto in `/tmp` con hash target uguale; `radio4g-app update`
ha restituito 0, current riletto uguale, `previous` ora punta a
`6ba0cbc1...67a851b3`, p10 tornata `ro`. `start` ha riportato
`UI_READY U16+U17 ... autoplay=off`, `tainted=0`. Sulla release corretta
l'utente ha percorso verticalmente la lista fino alle tracce basse,
selezionato una traccia e confermato ascolto corretto; non ci sono piu
pagine ne pulsante Rileggi. Il log registra `CD_PLAY track=8` e cicli touch
reattivi (massimo osservato 52 ms). **U16 chiusa** sul percorso CD verso
speaker interni: TOC/durate, selezione, ascolto, Stop, disco assente e
scorrimento sono verificati live, con cleanup sicuro osservato sulla prima
release dello stesso bundle.

Per U17, il log della release corretta registra due `CD_REPEAT track=6` e
l'utente conferma di aver udito ripartire la stessa traccia. La prima
conferma della fine disco non coincideva con la telemetria, ancora sulla
traccia 6 con Repeat attivo. Ripetuta la prova in modo mirato, l'utente ha
letto 10 sul player e udito il fermo a fine disco; il log registra
`CD_PLAY track=10`, Seek +, `CD_END repeat=0` e `CD_CLEANUP safe=1`.
Pausa/ripresa, precedente/successiva, seek, shuffle ed eject sono stati
esercitati nella prima release, con conferma generale dell'utente per
audio e controlli; l'utente conferma in particolare che Casuale ha scelto
una traccia diversa e che l'audio l'ha seguita. Repeat traccia corrente e
fine disco sono stati qualificati sulla correzione. Stop app finale sulla correzione: codice 0,
`UI_AUDIO_CLEANUP release_confirmed=1`, `UI_WIFI_CLEANUP release_confirmed=1`,
323 report touch, 75 press/release, `CD_CLEANUP safe=1`, p10 `ro`, un solo
boardctl, GPIO amp/speaker/DVD/T4B sicuri e `tainted=0`. **U17 resta aperta**
finche pausa/ripresa, precedente/successiva ed eject sono riconfermati
sulla release corretta: la prova specifica di questi comandi era sulla
prima versione del bundle. Confidenza alta per Repeat,
fine disco ed eject, media per shuffle (selezione e ascolto live di una
traccia diversa, ma nessuna sequenza casuale completa ascoltata). Il prossimo test
discriminante per shuffle e ascoltare un ciclo completo verificando che
ogni traccia compaia una sola volta.

L'app corretta e stata riavviata in Home: current verificato
`5467086aa01e545ba40639e3ce23814a17c81001a2326c51f99da3985ecd81ea`,
previous `6ba0cbc1e61bcd459c21782110704d7259ec1c7617a858006021ade167a851b3`,
`UI_READY ... autoplay=off`, player 0, catalogo 1617 Italia/2 Roma,
FM scan silenzioso con candidate unverified, p10 `ro`, `tainted=0`.
Questi sono controlli mirati; non ripetono la qualifica acustica FM/Web
o di connessione Wi-Fi. La correzione ha richiesto una seconda build ARM
e un secondo update app nella stessa sessione COM8, dopo il difetto di
scorrimento e Repeat trovato durante la prima prova live.
La cattura unica della sessione e chiusa e archiviata in
`firmware/evidence/serial/u16-u17-boot/` con `MANIFEST.sha256`; i binari,
test PC, build ARM e schermate sono in
`firmware/ui-prototype/evidence-u16-u17/` con manifesto SHA-256 aggiornato.
Il campo `phase` nel `session.json` proviene da una stringa statica del
tool seriale e menziona U26/U28a: non descrive le operazioni di questa
sessione U16/U17; valgono comandi, log e hash acquisiti.

**Ripresa diagnostica U17, gate aperto.** Alla verifica finale sulla release
`5467086a...ecd81ea`, l'utente ha riferito che Pausa e i tasti estremi
precedente/successiva non funzionavano durante musica udibile con pulsanti
attivi. Una nuova cattura COM8, dopo aver verificato che la precedente era
chiusa, ha osservato player 2, tocchi in aumento, ma nessun `CD_ACTION`
per questi tre comandi; Seek + continuava a produrre `CD_ACTION command=5`.
La lettura indipendente di `/dev/input/event2` ha registrato una pressione
su Pausa da x653,y235 fino a x674,y228 prima del rilascio: il tocco cade
nel rettangolo previsto dal codice, con deriva di 21 pixel. Questa e
evidenza di mancata consegna al callback, non prova da sola la causa LVGL.

Una correzione circoscritta ha collegato Pausa/Riprendi, precedente,
successiva, seek, Repeat, Casuale ed Espelli a `LV_EVENT_PRESSED`, lasciando
le righe TOC a `LV_EVENT_CLICKED` per lo scorrimento. Build ARM/QEMU e 25/25
CTest PC riusciti; il test UI mirato simula anche una deriva di 21 pixel e
passa. Binario stripped `f36a8d4ad51a37624a05916bb44966b220fd20a3906902d7603fcf656ea1055e`.
Dopo Stop e preflight sicuro, il binario e stato trasferito via XMODEM
con hash target uguale e installato con `radio4g-app update` RC 0, solo
app. Current riletto `f36a8d4a...ea1055e`, previous
`5467086a...ecd81ea`, p10 `ro`, un boardctl, `tainted=0`.

**Esito live della correzione touch:** l'utente conferma che Espelli e
Stop funzionano, ma Pausa e precedente/successiva ancora no. Il log
mostra `CD_ACTION command=5` e `command=4` (seek), `command=8` con
`CD_EJECT ok=1`, ma nessun comando 0/1/2/3 per Pausa/Riprendi o
precedente/successiva. Un secondo tentativo di eject a disco gia assente
ha prodotto `CD_EJECT ok=0 errno=6`; non usare questo errore come prova
di guasto dell'espulsione iniziale. Il difetto non e risolto e non e
lecito chiudere U17. Il prossimo test discriminante e registrare in modo
mirato l'oggetto restituito da `lv_indev_search_obj` per le coordinate
dei tre pulsanti, le sue coordinate e lo stato `LV_STATE_DISABLED`, poi
confrontarlo col callback ricevuto. Un'aggiunta diagnostica a
`linux_main.c` e stata preparata ma non costruita/installata ed e stata
rimossa dal working tree prima dell'handoff.

Dopo la prova la app e stata fermata con RC 0: `CD_CLEANUP safe=1`,
`UI_AUDIO_CLEANUP release_confirmed=1`, `UI_WIFI_CLEANUP release_confirmed=1`,
26 report touch/13 press-release, GPIO amp/speaker/DVD/T4B sicuri. E stata
riavviata in Home senza autoplay: catalogo 1617 Italia/2 Roma, p10 `ro`,
`tainted=0`. La seconda cattura e in
`firmware/evidence/serial/u16-u17-controls/` con manifesto SHA-256; il
binario touchfix e il test PC mirato sono in
`firmware/ui-prototype/evidence-u16-u17/`.

**Diagnostica oggetto/dispatch U17:** preflight COM8 conferma current
`f36a8d4a...ea1055e`, previous `5467086a...ecd81ea`, p10 `ro`, un boardctl,
GPIO sicuri e `tainted=0`. La build diagnostica app-only
`d2da3575be661eff6625bc2050bb8daa465606c7c2fafe5b2f212a980de15398`
registra alle transizioni touch l'oggetto di `lv_indev_search_obj`, coordinate,
rettangolo, label e disabled; il callback registra action, player, stato CD
e appartenenza all'intervallo righe Web. Non modifica il dispatch.
Stop/cleanup, trasferimento XMODEM, update e start riusciti; hash current
riletto, previous `f36a8d4a...ea1055e`, p10 `ro`, `tainted=0`, Home senza
autoplay e catalogo 1617/2. Cattura: `firmware/evidence/serial/u17-hit-test/`.

Sul PC, collegando anche nel test CD il catalogo Web come sul target,
Pausa arriva al callback con `action=320`, `disabled=0`, `player=2`,
`web_row=1` e produce `WEB_SELECTED`: gli ID 320..323 coincidono con le
ultime quattro righe Web (300..323). Il vecchio test CD lasciava `view.web`
nullo. Il test ora riproduce il difetto; gli altri 24 CTest passano,
build ARM e avvio `--version` QEMU riusciti. Log di riproduzione in
`firmware/ui-prototype/evidence-u16-u17/hitdiag-cd-reproduction.log`.
**Conferma live sulla diagnostica:** musica udibile riferita dall'utente,
Pausa e tracce ancora inefficaci. Pausa a (668,233) colpisce il pulsante
`0x16aefd8`, rettangolo (604,210)-(721,257); Successiva a (936,284) colpisce
`0x16b6460`, (892,270)-(983,317); Precedente a (644,293) colpisce
`0x16afb98`, (604,270)-(691,317). Tutti hanno `disabled=0`; il callback
riceve rispettivamente action 320/323/322 con `player=2`, `cd=4` e
`web_row=1`, seguito da `WEB_SELECTED`, senza `CD_ACTION` corrispondente.
Quindi la consegna touch funziona: l'assenza di `CD_ACTION` nelle prove
precedenti non dimostrava l'assenza del callback. Confidenza alta nella
collisione degli ID CD/Web; deriva del dito esclusa come spiegazione di
questi tre tocchi. Stop utente ha dato `CD_CLEANUP safe=1`; Stop app RC 0,
cleanup audio/Wi-Fi confermati, GPIO sicuri, p10 `ro`, `tainted=0`.

Correzione circoscritta: gli ID dei controlli CD iniziano dopo l'intervallo
righe Web e quelli delle righe CD seguono i controlli, senza sovrapposizioni.
Il test mantiene il catalogo Web collegato, verifica la consegna di Pausa
e che i comandi CD non cambino la selezione Web. La diagnostica generica
touch e rimossa dalla candidata, conservata nei sorgenti locali `hitdiag-*`;
resta il log mirato del dispatch CD. Nessuna modifica ai worker audio,
Linux, kernel, DTB, bootloader o altre partizioni. U17 resta aperta fino
alla riqualifica live completa sulla stessa release corretta.

La candidata corretta ha superato 25/25 CTest, build ARM e `--version`
QEMU. SHA-256 `070711b23d6560849309976191a96cdf1438b8a967c6d11d55f00a974b3b0312`.
Trasferita via XMODEM compressa in `/tmp`, verificata anche dopo
decompressione, installata con update RC 0 e hash current riletto uguale.
Previous `d2da3575...de15398`, start RC 0, p10 `ro`, `tainted=0`.
La prova touch/ascolto di Pausa/Riprendi, Next/Previous e Seek e richiesta
all'utente; Repeat, Casuale, fine disco ed Espelli devono seguire sulla
medesima release, con cleanup finale prima della chiusura U17.

Prima prova sulla `070711b2...b3b0312`: l'utente conferma funzionamento
corretto di display e musica. Il log registra Pausa `command=0`, stato 5,
Riprendi `command=1`, stato 4, Next `command=3` e Previous `command=2`,
tutti con `web_row=0`. Il difetto di dispatch e risolto live. Seek/Stop
non compaiono ancora nel segmento letto e sono richiesti esplicitamente
insieme ai gate restanti; la conferma generale non chiude da sola U17.

### U08 completata: tastiera e password

Modello di validazione indipendente da LVGL e componente modale
`tools/prototype-ui/ui/form.c`, provato dalla pagina Wi-Fi simulata.
Annullamento, password mascherata, rivelazione durante la pressione,
campo vuoto rifiutato e callback temporanea verificati; la prova scarta
la password senza connessione o persistenza. Standby/arresto chiudono
il modulo. Nessuna password nei messaggi applicativi.

Sette test PC superati, inclusi inserimento tramite puntatore, mascheramento,
conferma/annullamento e azzeramento della bozza. Snapshot 1024x600 ispezionato:
corretti allineamento, icone e contrasto dei tasti speciali. Build ARM statica
riuscita. Artefatti e sorgenti congelati con SHA-256 in
`firmware/ui-prototype/evidence-u08/`.

Applicazione stripped: 923196 byte, SHA-256
`da3e7aa7ee0c0e6d23ef7a5481d48b252f9b0bf1981eea7e48a224b578cd1740`,
verificata sul target dopo trasferimento in tre parti. Prova nella stessa
baseline Linux RAM, storage interno non montato, audio mock e autoplay off.
Sessione: `firmware/evidence/serial/2026-10-01T-ui-u08-live/`.
Il marcatore UI_READY riporta ancora U06: identifica U08 l'hash sopra.

L'utente conferma funzionamento completo e approva lo stile sul pannello.
Primo avvio senza interazioni terminato regolarmente; secondo avvio
interattivo: 108 report, 45 pressioni e 45 rilasci, nessun resync o errore
input/controlli. Framebuffer ripristinato, rilascio audio confermato,
brightness=0, tainted=0, U08_RETEST_RESULT=0. U08 completata live.

### U09 completata: carosello Radio

Creato `ui/carousel.c` separato dal player: metadati presi in prestito dal
catalogo, callback distinte per focus e attivazione, scorrimento orizzontale
con aggancio centrale, ripristino della selezione e navigazione da encoder.
Integrato nelle schede FM/Web simulate; DAB resta inerte. Il testo secondario
puo essere assente. Sette test di regressione passano dopo integrazione;
snapshot FM ispezionato sul PC in `firmware/ui-prototype/u09-fm.png`.
Verificati sul PC: trascinamento via SDL senza avvio al rilascio, aggiornamento
del player durante il gesto senza ricreare il carosello, ritorno al primo
elemento, catalogo vuoto e catalogo di 80 elementi senza metadati secondari.
Ultima card centrata e indici fuori limite limitati correttamente. Sette test
passano e build ARM statica riuscita. A quel punto U09 attendeva la prova
sul pannello, completata sotto; 80 elementi non qualificano prestazioni del
futuro catalogo Web completo.
U09 trasferita e avviata in RAM dopo verifica SHA-256 sul target:
`f95c334f37e96a75ad4984e0c7aba6feb383ea704928cd5d5ef8ea8d02783543`,
923196 byte. Artefatti congelati in `firmware/ui-prototype/evidence-u09/`.
La cattura continua nella sessione seriale U08, dal marcatore U09_PREFLIGHT.
Preflight tainted=0, nessun player attivo o mount interno; framebuffer,
touch e controlli aperti regolarmente. Audio mock, durata 600 secondi.
Feedback utente ricevuto: U09 funziona bene, tutto corretto.
Interazione e resa sul pannello approvate; cleanup finale ricevuto:
441 report, 24 pressioni/rilasci, nessun resync o errore input/controlli,
framebuffer ripristinato, rilascio audio confermato, brightness=0, tainted=0
e U09_RUN_RESULT=0. U09 completata live.

Card U09: titolo, dettaglio e indicatore di ascolto ora hanno aree separate.
Titoli/dettagli lunghi scorrono nella propria riga senza troncamento del
buffer o sovrapposizione allo stato. Il test usa 80 nomi lunghi e verifica
i limiti delle etichette; verifica inoltre FM -> DAB -> FM conservando
focus e ascolto senza nuovi avvii. Prova sul display ancora da effettuare.

### U13: impostazioni Wi-Fi chiuse per v1

La candidata `Wi-Fi 1` riusa supplicant, driver WL18xx e DHCP gia presenti
nel sistema U28a. Aggiunge ricerca reti, selezione WPA2-PSK/CCMP, password
mascherata, stato IP/DNS, annullamento e dimentica con conferma. Operazioni
asincrone e limitate nel tempo; credenziali in RAM con permessi 0600,
senza password nei log o negli argomenti dei processi. Persistenza reti
rinviata a U27; reti nascoste, enterprise, WPA3-only e captive portal
non sono supportati dalla candidata. Password: 8..63 caratteri ASCII.

Offline: build ARM statica e 18 test PC superati, compresi parser SSID,
escaping, timeout associazione/DHCP, errore DNS, proprietario esterno,
annullamento e cleanup; pagina LVGL, selezione, tastiera, scorrimento e
conferma dimentica verificati nel simulatore. Snapshot PC ispezionati in
`firmware/ui-prototype/evidence-u13/`. Queste prove non qualificano il Wi-Fi
dalla UI sull'hardware.

Osservato live su COM8: preflight Linux 6.18.52, U11 `slider-scan 4`, p10
`ro`, GPIO amp/T4B/speaker sicuri e `tainted=0`. La sola app U13, 1042440
byte, SHA-256 `c15dde7a7e26238d6ab610996fbe0051fd3b9bed012b2b8099b78b783a627449`,
e arrivata in `/tmp` via XMODEM con hash verificato. Update/start conclusi
con codice 0, p10 rimontata `ro`, `tainted=0`, versione U13 riletta; U11
`080ff4a6...` resta `previous`. Nessuna reinstallazione Linux: hash dei tre
artefatti di boot coincidono con U28a. Cattura locale:
`firmware/evidence/serial/u13-wifi-ui-live/`.

Prima prova touch U13: l'utente vede le reti, ma con quattro risultati la
lista non scorre verticalmente e il trascinamento seleziona la prima rete.
La scansione ha riportato `WIFI_RESULT action=0 connected=0 count=4 safe=1`;
p10 `ro`, GPIO amp/T4B sicuri, `tainted=0`. Il simulatore usava 12 reti e
mascherava il problema: 4 righe da 58 px superavano di soli 6 px l'area
visibile di 226 px. Correzione offline: area alta 168 px, istruzione di
scorrimento e test SDL con quattro reti. Il trascinamento ora sposta la lista
senza selezione. Build ARM statica `a5e3dd70be74aa509ac7234dcd0a23780e9ec582f0ff7bfe45a00bd62185db35`
trasferita via XMODEM con SHA-256 verificato. `radio4g-app update` e
`start` hanno restituito 0; U13 precedente resta disponibile come
`previous`. Lo stop ha confermato `UI_WIFI_CLEANUP release_confirmed=1`,
`UI_AUDIO_CLEANUP release_confirmed=1`, nessun supplicant/udhcpc residuo,
directory temporanea rimossa, p10 `ro` e `tainted=0`.

Riprova live: l'utente conferma che la lista scorre senza aprire la tastiera
e che la connessione alla propria rete funziona. La console osserva
`wpa_state=COMPLETED`, indirizzo DHCP su `wlan0`, route default, resolver e
`WIFI_CONNECTED ... dns=1`; p10 `ro`, GPIO amp/T4B sicuri e `tainted=0`.
La password non compare nella cattura. `radio4g-app shutdown` ha chiuso
Wi-Fi e audio con `release_confirmed=1`, disconnesso `wlan0`, eliminato
supplicant/DHCP e la directory credenziali, smontato p10 e riportato
`U28A_STORAGE_UNMOUNTED`, codice 0 e `tainted=0`.

Cold boot fisico successivo: U-Boot `Reset cause: POR`, autoboot 2..0 senza
intervento, Linux 6.18.52 da p10 `ro`, hash della release U13 corretta e
`UI_READY ... autoplay=off`. L'utente conferma Home visibile. Nessun
supplicant o DHCP avviato automaticamente; Wi-Fi richiede una nuova selezione
perche le credenziali non persistono prima di U27. Dopo la Home, l'utente ha
avviato manualmente FM: il log mostra che questa richiesta ha interrotto
temporaneamente la scansione; non e autoplay. Lo stop applicativo finale
ha confermato cleanup Wi-Fi/audio, GPIO sicuri, p10 `ro` e `tainted=0`.
L'app e stata riavviata in Home; la scansione FM silenziosa si e conclusa
con `FM_SCAN_CLEANUP safe=1 complete=1 failed=0`, 78 candidati di qualita
non verificata. Stato finale: UI attiva, nessun supplicant/DHCP, p10 `ro`,
GPIO amp/T4B/speaker sicuri e `tainted=0`. Le scansioni U13 hanno prodotto
70..78 candidati in momenti diversi; non indicano una nuova misura del
fruscio o una regressione FM dimostrata.

**U13 chiusa per v1** nel percorso WPA2 domestico provato, con conferma
esplicita dell'utente della connessione Wi-Fi. Password errata, rete assente,
timeout ed errore DNS alla connessione sono gestiti nei test PC ma non indotti
live; questo limite resta distinto dal risultato positivo sul dispositivo.
Reti nascoste, enterprise, WPA3-only e captive portal non sono qualificati.
Golden FM/audio e U11 restano invariati; filtro del fruscio e nomi/RDS UI
restano raffinamenti futuri.

### U12: qualita del catalogo e RDS same-tune

**U12 chiusa per v1 nel perimetro dimostrato.** La decisione prevista in
assenza di una misura discriminante e conservare il catalogo U11; il ramo
RDS assente usa la frequenza. Filtro di qualita e nome RDS valido sulla UI
non sono qualificati live, come specificato sotto.

Ripresa sulla U27 r16, senza avviare U18-U30. Preflight COM8: CID
`150100384753443452137c5b58e83400`, p10 settori `3272704`/`716800`,
UUID `0d52e73e-cf1f-43d0-a574-ae29aab6fb90`, layout `radio4g-u28a-v1`,
app `9116a929b7951ea4fed2a0f26f09eca4022c895a01d6fe3f935c349460a74154`,
initramfs `2f85d138ea5269db5e7a7a74f275902783c774b149cf8d3d14d9da322d3b1e7f`,
p10 `ro`, GPIO sicuri e `tainted=0`. Recupero U-Boot via `bootcmd_rescue`,
p6 rescue, baseline RAM/U24 e release versionate rimangono disponibili.
La cattura e in `firmware/evidence/serial/u12-live/` (controllo finale
in `post-por/`, entrambi con `MANIFEST.sha256` verificato); i diagnostici statici
sono stati trasferiti con SHA-256 e lanciati da `/tmp`, con amplificatore
spento e proprieta esclusiva della UART5. Stop della UI e cleanup T4B sono
stati confermati prima di ogni sonda.

Nello stesso boot, due passate hanno letto indice con `GetPlayIndex`, stato
fermo/Playing, strength ogni secondo e stereo raw dopo sintonia esplicita.
Nella tabella, gli intervalli sono i campioni assestati dei secondi 2-4;
il primo secondo era spesso strength 0/stereo raw 3 anche per stazioni buone.
Il giudizio e dell'utente sulla UI e resta distinto dalla sonda, che non
accende lo speaker. `0` e `3` sono valori stereo raw T4B: non si attribuisce
loro una qualita audio senza calibrazione.

| MHz | Ascolto utente | Strength passata 1 / 2 | Stereo raw passata 1 / 2 |
| ---: | --- | --- | --- |
| 89,50 | buona, poco fruscio (U11) | 96 / 86-91 | 0 / 3 |
| 90,50 | buona, poco fruscio (U11) | 92 / 46-56 | 3 / 3 |
| 99,60 | 9/10 | 98 / 79-91 | 0 / 3 |
| 101,90 | 10/10 | 99 / 99 | 0 / 0 |
| 104,50 | 8-9/10 | 98 / 98 | 0 / 0 |
| 106,10 | buona, poco fruscio (U11) | 98 / 97-98 | 0 / 0 |
| 97,10 | 1/10, stazione riconoscibile | 0 / 0-1 | 3 / 3 |
| 94,80 | 3/10, stazione riconoscibile | 63-66 / 61 | 3 / 3 |
| 89,85 | 4/10, stazione riconoscibile | 0 / 0 | 3 / 3 |
| 98,85 | 3/10, stazione riconoscibile | 8-11 / 4-8 | 3 / 3 |
| 101,80 | 2/10, stazione riconoscibile | 20 / 21 | 3 / 3 |
| 97,90 | 5/10, stazione riconoscibile | 62-63 / 77-78 | 3 / 3 |
| 104,95 | 6/10, stazione riconoscibile | 10-11 / 2-5 | 3 / 3 |

Il voto corrente 99,6 (9/10) differisce dal fruscio annotato in una
sessione precedente: le condizioni RF e temporali non sono state isolate,
quindi nessuno dei due giudizi diventa una regola per la frequenza. Dopo
l'installazione U12 l'utente ha confermato 101,9 e 104,5 a 9/10 entrambe.

La UI cercando da 98,8 arriva a **98,85 MHz**: la sonda diretta a 98,8
misura un altro indice e non viene accoppiata al voto 3/10. La prima sonda
aveva misurato 89,5, 90,5, 101,9, 104,5 e 106,1 in due passate; le
frequenze sopra hanno altre due passate nella sonda mirata. La variabilita
tra le sonde e reale nel log, senza prova della sua causa RF/temporale.
90,5 buona e 94,8 scarsa si sovrappongono nello strength (46-92 contro
61-66) con stereo raw 3; 99,6 buona cambia da 98/0 a 79-91/3. Non esiste
quindi un discriminante ripetibile da questi due campi. Nessuna frequenza
ascoltata e stata giudicata *solo fruscio*: manca anche il gruppo negativo
richiesto per qualificare un filtro binario. **Il catalogo U11 resta
completo, ordinato e senza soglia di qualita.** Il test discriminante piu
semplice e acquisire audio T4B dalla stessa sintonia, con ascolto etichettato
nello stesso boot, e confrontare caratteristiche audio su stazioni buone e
frequenze di solo fruscio prima di fissare un criterio. La cattura PCM T4B
riconoscibile non e ancora qualificata.

RDS nella sonda: in tutte le 46 osservazioni delle due prove U12
`rds_same_tune=0`; quando PI era disponibile, PS ha dato NAK `fa` (10
richieste nella prima sonda, 8 nella seconda). A 87,6 MHz il PI era NAK
nelle due passate attuali; non annulla la prova storica PI `0x5201`, PS
`R1` e radiotext coerente. Il caso 98,7 con PI `0x5241`/PS NAK `fa`
resta senza nome. Il manuale locale PRO2 espone `GetSignalStrength` con
parametro `biterror` nella DLL, ma il frame UART `0x15` osservato qui ha
un solo byte; nessuna misura BER FM addizionale e documentata per questo
percorso live e non e stata inventata.

La candidata applicativa U12 legge RDS **solo durante l'ascolto FM**:
attende la sintonia confermata, confronta indice/PI prima e dopo, legge
due volte PS e radiotext identici separati da 1 s, e pubblica il nome
soltanto se le stringhe UTF-16 sono valide e PS non e vuoto. Cambio
sintonia e Stop azzerano subito i metadati; la card attiva, la riga player
e il radiotext usano soltanto la sintonia corrente e ripiegano sulla
frequenza. Il tuner potrebbe comunque non esporre un indicatore esplicito
di freschezza dei propri buffer RDS: nessun nome e promosso live finche
non compare un'osservazione positiva coerente. Il catalogo non conserva
nomi RDS tra gli ascolti.

PC: 5/5 contratti FM passati (PI/indice, PS valido, instabile e NAK,
cleanup) e navigazione simulata superata; build ARM statica riuscita.
Artefatto, patch sorgente e ricetta di build sotto
`firmware/ui-prototype/evidence-u12/` con `SHA256SUMS`; la candidata app
stripped e `30e5f7bfd85684255856043632619fcb7f5838d08a76e7aad28c201fac9adb88`.
La sonda non viene installata in p10. Update della **sola app** completato
via COM8: `current` U12 con SHA-256 sopra, `previous` r16
`9116a929b7951ea4fed2a0f26f09eca4022c895a01d6fe3f935c349460a74154`.
Kernel `e5476c7bb34261ea1286e6dc144d155e40de0ac3e4d5a9dd97b50dc643e58d92`,
DTB `196dcfd22012946839b132e701fdde6f23b36d3c5ee52ad56b73bcef81fa6547`
e initramfs invariati. All'avvio U12, Home silenziosa e scansione ordinata
di 66 candidati, senza inversioni, con
`FM_SCAN_CLEANUP safe=1 complete=1 cancelled=0 failed=0 count=66`.
Il conteggio diverso da U11 (76/79 in altri boot) non dimostra da solo un
peggioramento, e il catalogo minimo non e stato filtrato. L'utente ha
confermato catalogo, aggiornamento dalle Impostazioni, slider/card, ascolto
101,9 e 104,5 (9/10), Stop, Home senza autoplay e frequenza al posto di un
nome RDS assente. Il log ha confermato sintonia 101900/104500 e
`FM_RDS_UNAVAILABLE` per PS NAK; nessun nome inventato o cache vista.
La UI richiesta non espone pulsanti separati Cerca indietro/avanti, come
confermato dall'utente. In questa release il log mostra sintonie dirette
della selezione manuale ma nessun `FM_SEARCH`: il ramo di ricerca T4B
avanti/indietro, pur collaudato in U11, non e stato riesercitato su U12.
Stop ha lasciato amp/T4B/speaker sicuri, nessun `aplay`, p10 `ro` e
`tainted=0`. `radio4g-app shutdown` ha prodotto `U24_SYNC_COMPLETE`, smontato
p10 ed e uscito 0; l'utente ha quindi eseguito il POR. La cattura riporta
`Reset cause: POR`, boot Linux automatico, p10 `ro`, app `current` U12 con
SHA-256 riletto identico e `previous` r16. La UI ha emesso `autoplay=off`
e una nuova scansione ordinata di 67 candidati, conclusa con
`FM_SCAN_CLEANUP safe=1 complete=1 cancelled=0 failed=0 count=67`.
Alla fine: amp, speaker e T4B spenti, nessun `aplay`, p10 `ro`, `tainted=0`.
La differenza 66/67 tra i due boot e un'osservazione, non una misura di
qualita. L'utente conferma visivamente Home silenziosa e catalogo popolato
dopo il POR. Ha poi selezionato 92,0 MHz e premuto Stop: la cattura finale
conferma T4B, amp e speaker spenti, nessun `aplay`, p10 `ro`, `tainted=0` e
hash U12 ancora corretto. I gate live su RDS valido e su un criterio che separi stazioni
ascoltabili dal solo fruscio restano aperti; la ricerca T4B nei due versi
non e stata riesercitata sulla release U12.

### U11: sintonia, ricerca e catalogo FM chiusi per v1

Partendo dalla release U10 `8141d958...`, l'app U11 aggiunge nella pagina FM
passi manuali di 50 kHz, sintonia esplicita e `STREAM_Search` avanti/indietro.
La ricerca inversa usa direzione `0`, quella avanti `1`: codifica riscontrata
nel codice Monkeyboard e confermata poi dalla ricerca live nei due versi.
Il backend legge
`GetPlayStatus`, `GetPlayMode` e `GetPlayIndex` prima di mostrare la frequenza
risultante; una risposta fuori banda, identica alla partenza, un NAK o un
timeout ferma il percorso e richiede cleanup. Stop resta prioritario. Il
comando manuale della prima build non avvia audio mentre si modificano le
cifre; il tuner parte soltanto con Sintonizza o Cerca. Ogni richiesta
riusa l'avvio completo U10, con una pausa durante le attese del tuner.
Slider e scansione dinamica sono arrivati nella revisione `slider-scan 4`
descritta sotto.

Offline: 16 test PC superati, inclusi sintonia ai limiti, due direzioni,
NAK, timeout, indice inatteso, Stop durante ricerca, GPIO sicuri e UI touch
simulata; build ARM statica riuscita. Snapshot 1024x600 ispezionato in
`firmware/ui-prototype/evidence-u11/u11-fm-controls.bmp`. Il binario stripped
e `firmware/ui-prototype/evidence-u11/radio4g-ui`, 993068 byte, SHA-256
`95b0e8f30f48cd882d167b17d8c584fa4337bd441d2e499ba67cde2a8f78cceb`.

Preflight COM8: Linux `6.18.52-radionovelli-ram6-time32`, release U10 attiva
con hash corretto, UI in Home, p10 montata `ro`, GPIO audio/T4B sicuri e
`tainted=0`. Trasferita U11 in `/tmp` via XMODEM con SHA-256 verificato sul
target; `radio4g-app update` ha restituito 0, mantenuto U10 come `previous`
e rimontato p10 `ro`. `radio4g-app start` ha avviato `UI_READY U11`, senza
autoplay, `tainted=0`. Dalla UI, il tuner ha confermato sintonia manuale a
98,60 e 98,65 MHz, ricerca avanti da 98,65 a 99,00 MHz e ricerca indietro
da 99,00 a 98,70 MHz. Prima di ogni unmute il log conferma
`FM_CODEC_INITIALIZE` riuscito. L'utente conferma audio udibile e ricerca
funzionante, senza identificare le stazioni mediante RDS. `radio4g-app stop`
ha terminato 0: Stop tuner ACK, `UI_AUDIO_CLEANUP release_confirmed=1`,
GPIO amp/T4B sicuri, p10 `ro` e `tainted=0`; l'app e stata poi riavviata
in Home silenziosa (`UI_READY U11`, `tainted=0`). La prova di timeout/NAK
resta simulata sul PC: nessun guasto e stato indotto sull'hardware.
Cattura e manifesto SHA-256: `firmware/evidence/serial/u11-preflight/`.

Feedback dell'utente: i pulsanti a incrementi non sono l'interazione
desiderata. Richiede slider FM che al rilascio trovi una stazione valida
nelle vicinanze, catalogo ordinato per frequenza popolato silenziosamente
all'avvio e un unico aggiornamento catalogo nelle Impostazioni. Confermato:
scansione silenziosa in background, Home disponibile subito, intorno dello
slider pari a +/-0,5 MHz. La selezione utente ha priorita sulla scansione e
deve fermarla con cleanup prima di prendere UART5/T4B. Nessun autoplay.
Nessuna soglia di rumore e stata qualificata: strength T4B `0` e gia
comparso durante ascolto udibile. La sonda gia documentata sotto ha dato
strength `0` a 98,7 MHz, poi `36..40` a 98,8 e 104,95 MHz; 98,8 era solo
statico nella ripresa storica e i valori stereo erano uguali. Non applicare
una soglia strength che escluda 98,7 e ammetta 98,8. Il discriminante minimo
e confrontare nello stesso boot una stazione pulita e una rumorosa con una
misura diversa, idealmente audio T4B acquisito e ascoltato/analizzato, prima
di promuovere il catalogo a elenco di stazioni valide. La vecchia sonda
`92227c80...` e stata riconosciuta prima del trasferimento e non rieseguita.
In questa fase U11 restava aperta per la revisione UI; la soglia
quantitativa del rumore era ancora da qualificare.

Revisione slider/catalogo: la build ARM statica e i 16 test PC passano,
inclusa una regressione in cui il catalogo cresce durante lo swipe. Il
primo aggiornamento app via COM8 (SHA-256 `70736c16...`) ha avviato la
scansione ma e terminato con segmentation fault dopo 32 candidati durante
lo scorrimento touch delle card. Il crash ha lasciato il lock del servizio
e il T4B alimentato; amplificatore muto, `tainted=0`, p10 `ro`. Dopo aver
verificato il PID assente, il T4B e stato disalimentato tramite boardctl,
il lock orfano rimosso e il rollback alla U11 precedente eseguito con
esito 0. Causa riprodotta nel componente carosello: una callback usava
il conteggio del catalogo gia cresciuto per accedere a card non ancora
renderizzate. La correzione usa il conteggio renderizzato.

La build corretta `slider-scan 3`, SHA-256
`aaef6976ee5922a5119e33972f78a2b737ea4c567ab6f9daa8554971d57b52fb`,
e stata aggiornata via COM8 con verifica hash, senza reinstallare il
sistema. `UI_READY` e `tainted=0` confermati, p10 e tornata `ro`. La
scansione silenziosa ha pubblicato 76 candidati in ordine crescente e
terminato con `FM_SCAN_CLEANUP safe=1 complete=1 failed=0`. Questo prova
il protocollo di ricerca e il cleanup, non la qualita audio delle 76
frequenze. In questa build la prova slider/ascolto/Stop restava da
registrare. Il T4B singolo impedisce scansione e ascolto simultanei: su scelta dell'utente
il popolamento si sospende durante l'ascolto e riprende dopo Stop dal
cursore conservato. Il pulsante nelle Impostazioni azzera e ricostruisce
il catalogo; in questa build restava da collaudare live.

Revisione ulteriore: nella build 3 il pulsante nelle Impostazioni era
visibile solo con player attivo. La build `slider-scan 4` corregge la
posizione del pulsante, con test UI simulato; 16 test PC e build ARM
statica superati. Aggiornamento app-only con SHA-256
`080ff4a625ef4891314f38f235e2bdc293fec32db07d43c9503d425d6b1ed7c5`
verificato in `/tmp`; `radio4g-app update` e `start` entrambi 0,
`UI_READY U11 slider-scan=4`, p10 `ro`, `tainted=0`. Nella
prima scansione della build 4 sono stati pubblicati 79 candidati;
`FM_SCAN_CLEANUP safe=1 complete=1 failed=0`. La differenza rispetto ai
76 candidati della build 3 non e una misura di qualita o regressione
dimostrata: le scansioni sono state eseguite in momenti diversi e manca
un confronto audio delle singole frequenze.

Cattura seriale della revisione, compreso il crash, il rollback e le due
scansioni complete: `firmware/evidence/serial/u11-slider-scan2/`, con
`MANIFEST.sha256`. Stato finale osservato: app 4 attiva in Home senza
ascolto, tuner e amplificatore sicuri, p10 `ro`, `tainted=0`; COM8 liberata.

**U11 chiusa per v1 sulla build `slider-scan 4`.** L'utente ha verificato
live lo scorrimento delle card e lo slider senza nuovi crash, con buona
popolazione del catalogo. Ha ascoltato bene, con poco fruscio, 89,5,
90,5, 101,9, 104,5 e 106,1 MHz e altre frequenze non elencate. Ha
confermato il funzionamento di "Aggiorna stazioni FM" nelle Impostazioni
e la ripresa del popolamento dopo Stop dell'ascolto. Le due ricerche
complete hanno pubblicato 76 e 79 candidati ordinati; questa verifica
d'ascolto riguarda le frequenze nominate e le altre provate dall'utente,
non ogni elemento del catalogo. Timeout/NAK restano coperti dai test PC,
non da guasti indotti live. La soglia numerica contro il fruscio e un
raffinamento futuro: il valore `strength` T4B osservato non separa in
modo affidabile una stazione pulita da una rumorosa. Anche recupero del
nome stazione e UI RDS restano separati da U11 v1.

RDS e indipendente: la prova a 98,7 MHz ha letto PI `0x5241` ma PS ha dato
NAK `fa`; nessuna identita di stazione o UI RDS e qualificata da U11.

### U10: FM reale collaudata (RDS UI residuo)

**U10 FM/audio collaudata dopo U28a:** POR automatico da p10, app precedente
`23b6f576...4b0bd65`, stop regolare, p10 `ro` e `tainted=0`. Con route INB
attive e amplificatore spento, regmap `2-0010` riporta `2b=08`, `2c=10`,
`4c=48`, `4d=30`, ma `51=01`: il routing non toglie lo shutdown globale.
La sonda ARM `865167ae...7d2952cc`, trasferita con SHA-256, apre/chiude PCM
senza campioni e termina 0. Il diff registra `11:00->80`, `12:00->60`,
`2f:00->80`, `51:01->81`; i registri della route restano identici.
Subito dopo, ascolto diretto 98,7 MHz per 10 s, T4B 2 e speaker 16/16:
l'utente conferma stazione chiaramente udibile. Strength resta 0, quindi
non e un criterio di assenza ricezione. Stop ACK, exit 0, GPIO sicuri e
`tainted=0`. Identita Virgin e RDS non ancora verificati dal tuner.
Catture: `firmware/evidence/serial/u10-codec-resume/` (POR) e
`firmware/evidence/serial/u10-codec-live/` (confronto e ascolto).

Sonda RDS separata dopo Stop UI, 98,7 MHz, amplificatore spento:
indice 98700 riletto, strength 0 iniziale poi 95, PI same-tune `0x5241`,
richiesta PS NAK `fa`. La sonda scarta i metadati (`rds_same_tune=0`),
Stop ACK, exit 0, GPIO sicuri e `tainted=0`. Non attribuire a Virgin il PI
senza PS/radiotext coerenti. UI riavviata in Home silenziosa, p10 `ro`.
La milestone U10 e collaudata per ascolto/volume/mute/Stop FM; metadati RDS
UI da integrare solo quando una stazione fornisce una risposta valida.

Correzione applicativa installata: `fm_codec_initialize()` esegue la stessa
configurazione ALSA prima della route FM, verificando amp spento/mutato e
fault sicuro; fallimento impedisce l'accensione amp e attiva cleanup.
Il modo persistente abilita FM reale su selezione, senza autoplay; gli altri
backend restano simulati. La terza card ora e FM 98,7. Build ARM e 16 test
host passano, incluso errore codec senza unmute. Dopo update, l'utente ha
confermato ascolto chiaro, volume nei due versi e mute/unmute dalla UI su
FM 98,7. Log con inizializzazione codec riuscita e input volume/mute coerenti;
volume finale 58% riletto come 9/9. Dopo shutdown con p10 smontata
e GPIO sicuri, un POR automatico ha ritrovato la stessa app e p10 ro.
Prima della selezione FM: `51=01`, route Off, volume 0/0, tuner/amp
spenti, `tainted=0`. Primo avvio FM 98,7 dalla UI: log `FM_CODEC_INITIALIZE`
senza PCM precedente, `51=81`, route `2b=08`/`2c=10`, raw 5/5 e
stazione chiaramente udita dall'utente. Questo chiude il confronto del bug
e la prova di avvio pulito. Stop dalla UI e stato confermato dall'utente; rilascio audio=1, GPIO
sicuri e `tainted=0` anche dopo POR. RDS UI resta un limite distinto.

Il sorgente Linux 6.18.52 `max98088.c` imposta `PWR_SYS(0x51)=PWRSV(0x01)`
nel probe; `SHDNRUN(0x80)` viene attivato dai due `hw_params` PCM, non dal
routing analogico o da `set_bias_level`. Le catture riuscite storiche
includevano PCM capture/CD prima dell'ascolto FM. Non usare scritture I2C
dirette contro il driver: la correzione usa il percorso ALSA qualificato.
`codec-snapshot.sh` conserva la diagnostica read-only; la procedura RAM
congelata resta separata dal regime p10 persistente.

La candidata `8141d95845906f9e7e823807040936d34878a8eaf4f147e778a5822b6c0d1d2a`
e stata installata con `radio4g-app update`, hash verificato e release precedente
conservata. `start` riporta `audio=fm-real autoplay=off`; p10 rimontata `ro`,
`tainted=0`. Nessun aggiornamento di kernel/initramfs/DTB.

**Prove precedenti U10 in RAM (storiche):**
Il percorso reale era attivabile con `radio4g-ui-run 180 --fm-real` in
RAM. La Home resta silenziosa; un tocco su una card FM avvia la sequenza
asincrona. L'adattatore isola framing T4B, UART5 PIO, GPIO affidati a
boardctl, mixer TinyALSA e player. La sequenza mantiene Reset/Ready/versione,
volume T4B 2, verifica modo/indice, routing INB1/INB2, attese amp 2 s e
fault 1 s prima dell'unmute. Stop esegue mute/fault/power, Stop tuner e
power off prima di confermare il rilascio. Il launcher ripete il cleanup
anche dopo errore; nuove partenze sono bloccate se il cleanup fallisce.

Il volume iniziale richiesto dall'utente e 33%, equivalente a raw 5/16;
il massimo resta raw 16/16. La prima card e `FM 87,9`, frequenza
precedentemente udita ma senza identita stazione verificata; R1 a 87,6
resta seconda. Le altre sorgenti rimangono simulate. I messaggi della UI
indicano `In ascolto FM` o `Errore FM` nel percorso reale. RDS same-tune
non e ancora integrato.

Quindici test PC passano, inclusi framing, transaction, timeout, GPIO,
mixer, stop durante startup e rilascio prima di Web; la build ARM statica
riesce. Il test usa la risposta live `GetPlayStatus` da 3 byte (il primo
adattatore richiedeva erroneamente 1 byte). Il binario ARM corrente,
compreso il volume iniziale 33%, e conservato in
`firmware/ui-prototype/evidence-u10/` con manifest e sorgenti. Questa
ultima variazione del volume e verificata su PC ma non ancora live.

Prova live da POR su COM8: zImage e initramfs U05 hanno dato CRC attesi;
il DTB ha richiesto una ritrasmissione, dopo cui anche il suo CRC era
corretto. Il preflight ha trovato 1024x600 RGB565, touch/encoder,
MAX98089, un boardctl, storage interno non montato e `tainted=0`.
L'app U10 ha eseguito reset, Ready, versione MCU 0.0.8.10, volume 2,
Play FM, `GetPlayStatus` (3 byte), GetPlayMode e GetPlayIndex corretti;
poi route, alimentazione amp, fault release e unmute. Stop ha ottenuto
ACK dal tuner e cleanup con `release_confirmed=1`, GPIO sicuri,
framebuffer ripristinato, luminosita 0 e `tainted=0`.

**L'audio di stazione non e verificato.** L'utente non ha sentito audio
con la UI a 87,6 e 87,9 MHz, anche quando il display mostrava
`In ascolto FM`. La sonda FM/audio gia validata, nello stesso boot e a
raw 16/16, ha dato silenzio a 87,9, statico a 99,6 e 98,7 MHz e
statico a 89,55 MHz, indice trovato con `STREAM_Search Forward`.
Il tono PCM sullo speaker interno a raw 15 era udibile: speaker, DAC e
amplificatore funzionavano. Lo statico conferma anche un percorso
analogico T4B->codec->speaker attivo; non prova ricezione utile di una
stazione. L'utente ha confermato l'antenna FM visibilmente collegata come
nelle prove riuscite. Strength T4B era 0 anche nelle prove audio passate
e non va usata da sola per dichiarare assenza RF. Confidenza alta nel
controllo FM e nel cleanup, bassa sulla causa della mancata ricezione.

Gate storico U10, ora risolto: trovare una stazione udibile con la sonda
validata nella stessa sessione, poi provarla nell'app con volume/mute e
Stop e confermare l'ascolto con l'utente. RDS same-tune resta un secondo
gate; U11 ricerca/manuale non sostituisce l'ascolto richiesto da U10.

Stato alla pausa richiesta dall'utente: radio lasciata accesa nella shell
RAM sicura; Plink chiuso e COM8 liberata. Cattura locale
`firmware/evidence/serial/2026-10-01T1444-ui-u10-live/`. L'ultimo
controllo live ha dato `tainted=0`, nessun mount `/dev/mmcblk`,
`amp_unmute=0`, `amp_fault=1`, `amp_power=0`, `dab_power=0`,
backlight=0. Il binario attualmente in RAM e la versione precedente
con volume iniziale 100% usata nelle prove a 87,9 MHz. Il binario
con default 33% e solo nell'artefatto locale `evidence-u10/` e non e
stato trasferito: non attribuire a esso le prove live. Se la radio
viene spenta, avviare una nuova cattura prima del POR e ripetere il
boot RAM U05 con i tre CRC documentati; non presumere che `/tmp` o la
UI U10 siano persistenti. Se resta accesa, verificare comunque identita,
stato GPIO e hash della UI prima di ogni nuovo ascolto.

Ripresa nella stessa RAM, confermata dall'utente e dal preflight seriale:
`firmware/evidence/serial/2026-10-01T-u10-resume/`. Nessun nuovo POR.
Un solo boardctl, nessun player residuo, nessun mount eMMC, GPIO sicuri e
`tainted=0`; hash UI ancora `4fa4900b0056870d2d7b369c4ee81509c726250e955d69f713f9907c55ab47d2`.
Il nuovo binario al 33% non e stato trasferito. La sonda indipendente
`fm-video-test.sh`, con speaker raw 5/16 e T4B volume 2, ha prodotto solo
fruscio/statico confermato dall'utente a 87,9 e 101,25 MHz, per 10 s ciascuna.
101,25 MHz e l'indice riletto dopo Search Forward da 99,6 MHz; non e una
stazione identificata. Entrambi gli ascolti hanno terminato Stop e cleanup
con codice 0. Verifica finale: volume 0/0, tuner/amp spenti, nessuna sonda
residua, eMMC non montata e `tainted=0`. Una richiesta iniziale di 45 s e
terminata prima della sintonia con codice 1 e log tuner vuoto; non vale come
prova di ricezione. Nessuna di queste prove chiude il gate audio U10.

Su richiesta dell'utente, migliorata la diagnosi della ricerca prima di
promuoverla nella UI: `radio4g-fm-survey FREQUENZA_KHZ NUMERO_PUNTI`
(1..12, primo punto diretto e successivi Search Forward). Riusa UART,
framing, transazioni e GPIO dell'app; mantiene l'amplificatore spento,
campiona per 8 s dopo Searching e legge PI/frequenza prima e dopo PS/RT.
`services/fm_rds.c` decodifica UTF-16BE e scarta osservazioni discordanti o
malformate; non e ancora integrato nel polling/display della UI.
Sedici test PC superati, build ARM statica riuscita. Sonda trasferita con
SHA-256 `92227c80cca79aa4224b10d0a04e0de16bdee7f6d0c9d3e4151b3d6f6c268f78`.
Preflight senza UI/player, un boardctl, nessuna eMMC montata, `tainted=0`.
Live, partendo da 98,7 MHz: prima sintonia 98700, poi indici 98800 e 104950.
Strength a 98700 sempre 0; a 98800 sale dopo due secondi a 36..37, a 104950
a 37..40. Tutte le risposte stereo hanno valore raw 3; PI restituisce NAK
`fd` su tutti e tre, quindi nessun nome in cache viene accettato. Stop ACK,
GPIO tuner sicuri e uscita 0. Questi dati qualificano la sonda diagnostica
nel percorso provato, non la ricezione di una stazione o lo scanner UI U11.
L'utente riferisce una posizione diversa dalla prova riuscita e indica
98,7 MHz/Virgin Radio ricevibile sulla propria autoradio a Roma; non e una
misura RF effettuata sulla Radio4G. La causa del diverso ascolto resta aperta.
Anche il successivo ascolto diretto a 98,8 MHz (10 s, raw 5/16) ha prodotto
solo statico, confermato dall'utente. Cleanup e preflight per POR: speaker
0/0, amp/tuner spenti, nessun player residuo, backlight 0, nessun mount
eMMC e `tainted=0`. Prossimo test discriminante preparato: cold boot della
golden ram6b senza UI, con artefatti originali verificati via SHA-256;
richiesto all'utente il POR, da osservare e confermare sulla seriale.
Il POR e stato poi confermato dall'utente e da U-Boot. Trasferiti gli
artefatti ram6b originali: CRC live `d1a63470`, `8a539637`, `7894ba43`,
poi boot RAM con initramfs `0x2cda9c`. Preflight positivo: UART5 senza
`dmas`/`dma-names`, attesa di 2 s reale, codec ALSA presente, un boardctl
avviato esplicitamente, volume 0/0, GPIO sicuri, nessuna eMMC montata e
`tainted=0`. Questa baseline non contiene l'app UI; la prova audio di
confronto resta da eseguire dopo il trasferimento della sonda in `/tmp`.
Trasferimento sonda intera rifiutato per gzip corrotto/hash errato: file
non eseguito. Ritrasferimento in quattro parti verificato, hash ricomposto
`a765472fe73f8cfad39247ea13c74c53049390daeade876a47ca4870190224f0`.
Primo ascolto ram6b dopo POR, senza UI: 98,7 MHz per 10 s a raw 5/16,
T4B volume 2. Utente: silenzio. Modo/indice 98700 riletti, Stop ACK,
cleanup e codice 0. Questo esito non dimostra una regressione della UI;
restano da distinguere condizioni di ricezione e livello rispetto alle
prove storiche udibili a raw 14/16. La golden baseline resta qualificata
per le prove storiche documentate; all'epoca U10 rimaneva aperta.
Nello stesso cold boot ram6b, 87,9 MHz e silenziosa sia a raw 5 sia a
raw 14 (quest'ultimo autorizzato dall'utente), 10 s per prova. Il tono PCM
originale e invece udibile a raw 14, confermato dall'utente: 148800 frame,
3,092 s, codice 0. Usata solo una copia in `/tmp` dello script speaker
per accettare 14; originale invariato. Cleanup confermato: amp/tuner off,
volume 0/0, Speaker Switch e route DAC Off, nessuna eMMC montata,
`tainted=0`. Confidenza alta nel percorso DAC->amp->speaker; ricezione
T4B e percorso analogico INB restano da discriminare. Preparata una riprova
FM dopo PCM, per verificare un possibile effetto dello stato del codec.
Riprova effettuata: 87,9 MHz per 10 s a raw 14 dopo il tono PCM produce
**statico**, confermato dall'utente, anziche il silenzio precedente al tono.
Modo/indice e Stop corretti, codice 0. La differenza prima/dopo PCM e un
indizio di inizializzazione/stato codec, non una causa dimostrata; non
certifica ricezione utile. Prossimo discriminante: confrontare configurazione
codec e stato DAPM prima/dopo apertura PCM, mantenendo amp spento, poi
verificare separatamente ricezione e RDS. Nessuna modifica alla golden.
Riesame delle catture storiche: il primo ascolto ram6b era preceduto da
PCM capture; nel boot della ripresa FM del 29 settembre era gia stato
riprodotto CD. Una dipendenza dall'inizializzazione PCM resta quindi da
isolare, non va presentata come requisito gia dimostrato. Ripetuto ora
`Play 87600 -> fine Searching -> Search Forward` con la medesima sonda
`a765472f...`: indice 93250 dopo 6,7 s, anziche 87900 della sessione
riuscita. Modo FM riletto, Stop ACK e cleanup codice 0. La differenza di
ricerca e osservata; non ne e dimostrata la causa RF o software.
Ascolto diretto del nuovo indice 93,25 MHz, 10 s a raw 5/16: solo statico
confermato dall'utente. Il risultato di Search non certifica una stazione.

## Aggiornamento applicativo DAB dopo il collaudo RAM r9

Il collaudo RAM r9 e dettagliato in [DAB](dab-status.md). Per mantenere il
catalogo attraverso i POR, `linux_main.c` carica in modo persistente
`/persist/app/dab-catalog.tsv`, conservando `/run/dab-catalog.tsv` per le prove
RAM e `RADIO_DAB_CATALOG` come override. Il catalogo installato deriva dai
57 nomi e multiplex enumerati dopo l'AutoSearch fresca nel nuovo luogo;
frequenza `0` significa *da verificare*. Non rappresenta 57 servizi
riascoltati ne una nuova scansione al boot.

Build ARM statica da sorgente del working tree in filesystem WSL nativo,
parser catalogo host passato, `--version` ARM eseguito sul target. Evidenza
locale `firmware/ui-prototype/evidence-dab-r9-persistent/`: binario 4.082.052
byte, SHA-256 `2a00a4b497af04ae8384269af538f8175251077832dfe6386a54f20ccae7f6a7`.
Il testo `--version` conserva l'etichetta U12 della base sorgente: usare
l'hash per identificare questa release DAB. Catalogo TSV di 57 righe,
SHA-256 `c97dd039e8504c7adb2e40c71c6ad71edd4feffbf654085b1eaa630c45138ce9`.

Da POR, prima della scrittura, p10 `/dev/mmcblk2p10` era `ro`, current U12
`30e5f7bfd85684255856043632619fcb7f5838d08a76e7aad28c201fac9adb88`,
`tainted=0`; `radio4g-app stop` ha completato cleanup, con boardctl unico,
nessun player/audio, amplificatore e tuner sicuri. App e TSV sono stati
trasferiti su `/tmp` via COM8 con SHA-256 riletto sul target. Il TSV e stato
copiato e rinominato su `/persist/app/` con remount mirato `rw`, hash della
copia verificato, `sync` e ritorno a `ro`. `radio4g-app update` ha verificato
il binario, installato current `2a00a4b4...ae7f6a7`, mantenuto U12 in
`previous`, restituito 0 e rimontato p10 `ro`. Nessuna scrittura a kernel,
initramfs, DTB, bootloader o altre partizioni; nessun `saveenv` o ClearDB.

`radio4g-app start` ha restituito 0: log `DAB_CATALOG loaded=1 count=57`,
`UI_READY`, `autoplay=off`, `tainted=0`. Sulla release installata la seriale
ha registrato Radio1 DAB, indice 3, e FM 94,2 MHz; l'utente conferma audio
corretto per entrambe. `radio4g-app stop` durante FM ha restituito 0 e
`UI_AUDIO_CLEANUP release_confirmed=1`: nessun player residuo, tuner e
amplificatore in stato sicuro, p10 `ro`, `tainted=0`. Il successivo `start`
ha ricaricato 57 voci e lasciato la Home senza autoplay. Il catalogo e la
release corrente e precedente hanno superato SHA-256 sul target. Manca un
POR dopo questo aggiornamento: stop/start e file persistenti verificati non
equivalgono a un cold boot. La radio resta accesa nella UI con alimentatore.
