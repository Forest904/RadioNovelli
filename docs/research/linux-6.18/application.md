# Sistema e applicazione Radio4G

## Audit DAB offline del 4 novembre 2026

Follow-up: [alimentazione reale e coda UART prima del Reset](dab.md#approfondimento-alimentazione-e-coda-uart-4-novembre).
Lo schema distingue POWER_ON dalle rail; il riproduttore PTY mostra ACK
non fresco con input sintetico, su host/ARM/sanitizer. Causalita DAB live
non dimostrata; app/sistema invariati, gate completo non rieseguito per
queste sole aggiunte diagnostiche/documentali.

**R07 offline PASS; causa DB zero e ricezione/audio DAB NON CONCLUSIVI.**
[Confronto per livello e prossimo test](dab.md#indagine-offline-del-4-novembre-confronto-riproducibile-r5r8r9)
con r5/r8/r9 e live con antenna estesa. Nessun accesso alla radio, POR,
installazione o scrittura eMMC; L01-L04 non iniziate.

Gate `r07-dab-audit-20261104-01`, WSL Ubuntu 24.04 sotto
`/home/lucap/radionovelli-6.18/firmware/ui-prototype/`: 89/89 host,
61 risultati R06 senza failure, otto contratti ARM/QEMU, ASan/UBSan,
confini, 15 transazioni release e 16 bundle, manager app, sorgenti stabili,
due build ARM e due payload identici. Processo terminato con exit 0;
[report R07](../../../firmware/ui-prototype/r07-dab-audit-20261104-01-delivery/gate/report.json),
[report R06](../../../firmware/ui-prototype/r07-dab-audit-20261104-01-delivery/gate/r06/report.json)
e log conservati. TSan conserva il limite WSL, non e contato come PASS.

ELF ARM `91a32e5027dd8ef10a757d0cdf54590c5cb368a8fb227f5cbec51bf15cbf73e5`,
identico al candidato `p4-6588a40f203526c6` gia provato. Nessuna patch app o
sistema giustificata dall'indagine; nessun nuovo aggiornamento installabile.
I payload triage8 del gate servono alla verifica, non sono una procedura di
installazione sul boot salvato. Dati/formati/API/rollback invariati.

Nuovo `tools/ram-test-6.18/dab/replay-evidence.py`: manifesti, 4.291 coppie
TX/RX storiche ricodificate, controlli negativi seriale, host/ARM/sanitizer e
test PTY/harness/FIFO PASS. Diagnostica ARM ricompilata due volte identica a
r9; pin risolti e tabelle tuner nei boardctl concordi. Il replay non riproduce
un bug del DB zero e non include RX mancanti dell'app del 4 novembre.
Nessuna regressione FAIL-prima/PASS-dopo di una correzione viene dichiarata.

[Dossier non installabile](../../../firmware/ui-prototype/r07-dab-audit-20261104-01-delivery/README.txt)
con SHA256SUMS, report, log, sorgenti prodotto e sorgente esatto del replay.
Il gate fotografa l'app prima di questo aggiornamento documentale; lo
strumento esterno a `prototype-ui` ha il proprio hash nel report replay.
Git iniziale pulito a `13c483b`; nessun commit creato. Boot persistente e
stato finale hardware restano quelli del live riportato sotto.

## Collaudo live del 4 novembre 2026: candidato p4-6588a40f203526c6

COM8 aperta prima del primo POR; `printenv` completo conservato. CID
`150100384753443452137d1358903400`, geometria/UUID p4-p10, marker,
trio R07, app, mount RO e `tainted=0` concordi. Payload 38.318.663 byte,
SHA-256 `9f1d694147c698a66d9a198cea980fb46bc64fb965f5c128f5ab7a982e90f148`
verificato su PC e target prima dell'estrazione; 28/28 hash interni PASS.
Backup esterno aggiornato di 77 file (14 record Camera, WAV, preferenze,
cache, Wi-Fi e bond), 10.155.549 byte, SHA-256
`eb99d34d10cb245ee223e11ad0a72ca95eff21b05e0e814758ab81ab9367a778`.
Rescue RAM indipendente da p10 verificato per dimensione e hash. Lo script
`stage-p10.sh` ha pubblicato il nuovo slot con RC0 e p10 di nuovo RO;
boot R07 salvato mai modificato. Catture e backup locali in
`firmware/evidence/serial/r07-pending-live-20261104-01-*`.

- **Bluetooth PASS mirato:** con `--bt-run` e `reconnect.active` presenti,
  Arresta UI ha prodotto `BT_HELPER_RESULT result=124 release_confirmed=1`,
  poi `BT_RECONNECT_RELEASE confirmed=1` prima degli umount. Bond invariati;
  al boot successivo il reconnect automatico e riapparso. GPIO sicuri,
  `tainted=0`, p4/p10 smontate e halt. Un primo Arresta, dopo la fine
  spontanea del retry, era NON CONCLUSIVO per il cancel.
- **Microfono PASS mirato:** acquisizione annullata in phase 3 senza WAV
  promosso; registrazione normale generation 2 con commit/directory-sync,
  playback udibile confermato dall'utente. Con
  `RADIO_MIC_WRITER_OBSERVE_MS=3000`, generation 3 ha registrato
  `writer-observation-window phase=4`, `shutdown-accepted phase=4`, commit,
  sync, rilascio e reaping prima di umount/halt. Dopo POR R07 quattro WAV
  presenti, sidecar SHA concordi, record 4 riaperto e udibile; Camera 14
  record, zero corrotti. Nessun test di perdita alimentazione durante commit.
- **DAB controllo/cleanup PASS, ricezione NON CONCLUSIVA:** l'utente ha
  segnalato che le prime scansioni erano con antenna ritratta; non valgono
  come diagnosi RF. Con antenna estesa confermata, DB senza RF zero in due
  passate; AutoSearch esplicita 0..40 ha osservato Searching e terminale in
  36,4 s, poi DB zero stabile. Cancel durante Searching ha Stop T4B e
  cleanup `safe=1`; Power lungo durante un'altra Searching ha arrestato
  in sicurezza prima degli umount. Nessun ClearDB. Senza ricevitore DAB
  indipendente nello stesso punto, la causa dello zero resta indeterminata;
  nessun servizio fresco, Playing o audio DAB+ verificato. FIC/FIB, ECC,
  codec e frame audio restano n/d. Il catalogo cache non e uno storico
  nazionale e un valido zero puo salvarlo vuoto.

POR finale: autoboot salvato R07, hash app
`d7e47784b0c2234c7763e105a22523deebb06dd6e74f01697184c36030a6f338`,
initramfs `554b19325e841dfdcb031e45d147ed644ab1cfcb04d6e8ad1d8b918cf2a04bd4`,
p4/p10 RO, `tainted=0`. Inventario finale 83 file: rispetto al backup
iniziale sei nuovi file WAV/sidecar; i soli file preesistenti modificati
sono cache DAB e preferenze con `.previous`. Incremento esportato e
verificato (10 file, SHA-256
`f3d555f332261e4de0d7af2918972c038636de95b7bb5f3994da0830b7d32342`).
Shutdown R07 finale: primo rifiuto p10 busy per vecchio helper reconnect,
poi raccolta naturale, umount e `System halted` con `tainted=0`. R07 live e
qualifica DAB nazionale restano aperti. Prossimo discriminante DAB: ricevitore
indipendente nello stesso punto/momento e cattura protocollo se DB resta zero.

**Fase corrente: R07 chiusa offline, collaudo live in corso.** Le milestone
architetturali e funzionali e i gate sono nella [roadmap](../prototype-roadmap.md).
Le prove live del 24 e 28 ottobre 2026 hanno un perimetro distinto dal gate offline.

Linux 6.18 e LVGL avviano una Home silenziosa dalla eMMC. L'app si aggiorna
separatamente via seriale; preferenze, reti Wi-Fi e bond Bluetooth sopravvivono
al POR sulla radio precedente. Sulla nuova unita scroll7, autoboot/Home e
foto/WAV riletti dopo POR hanno prove dedicate; questo supera il blocco p4 iniziale.
R07 e ora il boot persistente; l'app corrente e
`d7e47784b0c2234c7763e105a22523deebb06dd6e74f01697184c36030a6f338`.
Scan/cache FM, selezione audio e gli shutdown app esercitati sono riusciti;
il PS RDS ha dato NAK sulle due frequenze provate. Rollback della release
rifattorizzata, POR dell'ultima app e retention degli altri dati richiedono
proprie prove.
La [matrice periferiche](../peripheral-status.md) distingue risultati
live, conferme dell'utente e verifiche solo offline.

## Funzioni e limiti

| Funzione | Risultato | Limite ancora aperto |
| --- | --- | --- |
| UI U01-U09 | Base LVGL, display/touch, encoder, pulsanti, tastiera/password e carosello | Contratti asincroni provati sul PC; rifiniture visive non tutte ricollaudate live |
| FM U10-U12 | Ascolto, slider/card, ricerca avanti/indietro, scansione ordinata, volume/mute/Stop e POR | Filtro qualita e nome RDS UI positivo non qualificati |
| Wi-Fi U13 | Ricerca, lista touch, WPA2, DHCP/DNS e POR | Errori password/DNS non indotti live nella qualifica U13 |
| Web U14/U15 | Catalogo Italia/Roma e MP3 HTTP/HTTPS, AAC-LC, HE-AAC v1/v2, HLS | Catalogo non garantisce stream attivo; singolo HLS con timeout intermittenti |
| CD U16/U17 | TOC, tracce, pausa/ripresa, seek, repeat/shuffle, eject e disco assente | Parte della chiusura deriva da conferma utente di prove in altra chat |
| microSD U18-U20 | Nuova radio scroll7: exFAT RO, 54 file, WAV e un MP3 di 30 s udibili, Stop sicuro | Altro item fallito con zero frame; preferenze ricaricate dopo POR, valori specifici da confrontare |
| Bluetooth U21/U22 | Pairing e Web/CD nelle Beats Fit Pro nelle prove precedenti | Intermittenze audio chiuse sulla conferma utente del 15 ottobre; stato Impostazioni non aggiornato, casi di errore e switch CD ancora aperti |
| Display U23 | Quattro livelli, timeout che conserva FM, standby e wake in Home | Zero PWM resta acceso al minimo |
| Arresto U24 | FM fermata, cleanup, sync, smontaggio e halt | Spegnimento elettrico non dimostrato; Web/CD/BT da riprovare |
| Ora U25 | Regolazione manuale, sync NTP, RTC/Linux concordi, HTTPS e FM | Italia fissa v1; retention a radio realmente spenta aperta |
| Persistenza U26-U28a/U27 | Autoboot, app update/rollback, preferenze, reti, bond e reconnect dopo POR | Non equivale a integrazione completa U28b/U29/U30 |
| Camera C1/C2 | Nuova unita: anteprima VGA, scatto p4 e foto visibile anche dopo POR | Nuova anteprima dopo POR fallita con errore Runtime PM/CSI; ripetibilita da isolare |
| Microfoni | Nuova unita: duale J18/J19, WAV p4 con SHA, playback udibile anche dopo POR | Bias dopo FM/DAB e lati fisici non qualificati |

L'Italia e il perimetro del catalogo Web preparato sul PC: 1617 voci Italia,
2 nella selezione Roma iniziale, non esaustiva. Nessun editor di URL nel catalogo Web radio (il Browser ha la propria barra
indirizzo). Multilingua, temi, catalogo aggiornabile e preferiti/preset/coda sono ora
obiettivi della roadmap di prodotto; Bluetooth ricevente e opzionale a fine
fase Linux. Queste decisioni non aggiungono implementazioni o qualifiche live.
I riferimenti v1/v2 nelle sezioni storiche descrivono il perimetro di allora.

## Matrice audio

| Sorgente | Speaker interni | Speaker esterni / cuffie cablate | Bluetooth |
| --- | --- | --- | --- |
| FM | UI verificata | Endpoint esterni provati; T4B in cuffia udibile, integrazione UI non qualificata | Bloccata fino a PCM T4B riconoscibile |
| DAB | Radio1 verificata in RAM e app persistente | Non qualificata dalla UI | Non qualificata |
| Web | Verificato | Coppie non abilitate | Beats Fit Pro, anche collegamento durante Play |
| CD | Verificato | Coppie non abilitate | Beats Fit Pro, link prima di Play; switch durante Play aperto |
| microSD WAV/MP3 | WAV e un MP3 di 30 s udibili sulla nuova radio scroll7 | Non abilitate | Non abilitata |
| Browser | Implementato offline, non ascoltato sulla nuova radio | Non abilitate | Selezione e cleanup offline; ascolto/reconnect live aperti |

Web/CD danno priorita al Bluetooth connesso; perdita link senza fallback
automatico agli speaker. CD 44,1 kHz S16 stereo viene convertito a 48 kHz
A2DP. Presenza del PCM BlueALSA e ascolto sono prove distinte.

## Sistema persistente e recupero

### Successore Bluetooth, writer e DAB: consegna offline del 4 novembre 2026

Consegna **`p4-6588a40f203526c6`**, [bundle e piano live](../../../firmware/ui-prototype/r07-pending-20261104-01-delivery/bundle/README.txt),
[report sistema](../../../firmware/ui-prototype/r07-pending-20261104-01-delivery/report.json)
e [report applicativo](../../../firmware/ui-prototype/r07-pending-20261104-01-delivery/gate/report.json):
entrambi **PASS offline**, live NON ESEGUITO. Payload 38.318.663 byte,
SHA-256 `9f1d694147c698a66d9a198cea980fb46bc64fb965f5c128f5ab7a982e90f148`;
app `91a32e5027dd8ef10a757d0cdf54590c5cb368a8fb227f5cbec51bf15cbf73e5`;
initramfs `66e39386b094fe5c65cf73c64319b921c9fef47e63ed932aa8e3e4aa7083ba51`.
`DELIVERY-SHA256SUMS` copre 73 file; manifesti interni e di trasferimento,
sorgenti, preflight, rollback e riferimento rescue sono inclusi.

WSL Ubuntu 24.04, builder canonici e `RADIONOVELLI_BUILD_ROOT`: 89/89 test
host, due build ARM identiche, otto contratti QEMU, ASan/UBSan, confini,
15 test transazionali release e 16 bundle, R06 completo PASS. Il gate sistema
ha verificato runtime loop reale in namespace WSL, regressioni mirate
Camera/CD/Browser, audit delle catture, stage con fault su entrambe le
produzioni, identita/API e payload riproducibile byte per byte. Sorgenti
stabili durante entrambi i gate; questo riepilogo documentale e successivo
allo snapshot archiviato, senza ulteriori modifiche al codice collaudato.

Il giro `r07-pending-20261103-01` interrotto e `-02` OPEN non sono PASS:
il secondo ha rilevato il nuovo WAV non ancora contabilizzato nel budget,
troppi log di polling DAB e un superamento CPU UART. Il budget ora enumera
esattamente una transazione fixture aggiuntiva (1.920.044 + 410 + 65 byte),
totale misurato 11.523.186, senza nuove scritture ammesse. I log DAB ripetuti
sono sostituiti da transizioni. Soglie tempo/CPU invariate: il giro finale
UART ARM misura 32,638 s, CPU 2,10 s; DAB ARM 56 blocchi di output.

Base `p4-2437d4cf858088d6`, stessa identita/geometria, tree iniziale pulito.
Nessun accesso alla radio, POR, flash o scrittura eMMC. Kernel, DTB, Camera
e runtime Browser conservati; nuovi app, helper Bluetooth e gestore sistema.
Il packager confronta ogni entry con il candidato Browser/MMC e conserva
il rollback R07 e il rescue indipendente. Report/hash della nuova consegna
devono essere verificati prima di qualunque uso live.

Difetti affrontati: il reconnect di sistema sfuggiva al cleanup UI e teneva
un ELF p10 in esecuzione; ora quiesce cancella/raccoglie prima degli umount,
con marker conservato se incerto. Microfono distingueva male la prova:
cattura RAM, writer p4 e accettazione arresto sono ora osservabili per job;
l'arresto lungo entra nel supervisore senza attendere implicitamente fine
cattura. Una transazione gia iniziata conclude commit/sync/RO e viene raccolta.
DAB aggiunge attese Ready/Sorting limitate e diagnostica di protocollo,
senza attribuire il DB zero a una causa non dimostrata.

CD TOC/comandi/traccia 03 >=180 s e Camera dieci cicli su due boot sono gate
acquisiti; 14 record e zero corrotti al ritorno R07. Browser funzionante nel
perimetro corrente; difetti iniziali, falso busy, fluidita/YouTube restano F06.
Non sono nuovi blocchi di questa preparazione. I gate ancora aperti sono
Bluetooth pendente, writer dimostrato all'accettazione con controllo dati
dopo POR, DAB fresco/Playing/audio e Stop durante scan pendente.

[Piano live e recupero separato](../../../tools/ram-test-6.18/corrective-r07/pending-live.txt):
cattura COM8 prima dell'accensione, identita/layout/hash/spazio/backup dei
14 record e dei WAV, nuovo slot e boot temporaneo senza saveenv, ritorno R07
dopo halt. Il backup storico non copre gli ultimi scatti. P6/v15 originale
non sono rollback presunti; nessun resize o cancellazione slot.
Le prove host/ARM/QEMU non qualificano RF, audio udibile o durabilita eMMC.


### Correttivo Browser/MMC del 3 novembre 2026, offline

**Follow-up live, stesso candidato, 3 novembre 2026.** Il percorso R07
salvato e stato verificato a U-Boot prima di ogni selezione temporanea del
bundle; nessun `saveenv`. Un primo POR si e fermato alla riga U-Boot `Net:`;
un nuovo POR ha completato il boot. Sul secondo boot candidato l'utente ha
completato altri cinque cicli Camera con anteprima, scatto, Galleria,
uscita/rientro, senza difetti visibili. Creati `00000010`-`00000014` (quattro
file per record); p4 RO, `tainted=0`, nessun `3503`/CSI/PM underflow visto.
Al boot R07 successivo il servizio ha riletto 14 record, zero corrotti.

Con le Beats Fit Pro associate ma non disponibili, il reconnect automatico
era attivo (`radio4g-ui --bt-run 15 bluetoothctl --timeout 12 connect ...`).
Lo shutdown candidato ha restituito RC1 per `/persist` busy, con p4 smontata
e p10 RO. Dopo quattro retry `U27_RECONNECT result=unavailable`, lo shutdown
ha restituito RC0, smontato p10 e raggiunto `System halted`: difetto di
coordinamento riprodotto anche sul candidato, pur con rifiuto sicuro.

Su un ulteriore boot candidato l'utente ha avviato dalla UI una registrazione
Microfono impostata a 10 s e premuto subito Arresta. La seriale mostra cleanup
UI confermato, `tainted=0`, sync, p4/p10 smontate e halt a uptime 86 s.
Sul POR R07 seguente `/data/radio4g/v1/microphone` contiene ancora solo i
due WAV preesistenti, senza file parziali; gli hash WAV coincidono con i
rispettivi sidecar. Il log seriale non espone in modo diretto start, stato
writer all'ACK e decisione di cancel/commit: questo gate resta **non
conclusivo** per un writer dimostrabilmente pendente, pur confermando lo
shutdown sicuro in questa sequenza. Nel controllo R07, un primo shutdown
ha rifiutato p4 busy per la shell di diagnostica rimasta in `/data`;
spostata la shell in `/tmp`, RC0, p4/p10 smontate e `System halted`.
Radio pronta a togliere alimentazione. Catture COM8:
`firmware/evidence/serial/r07-browser-mmc-followup-20261103-01/`,
`r07-browser-mmc-followup-20261103-02-bt/` e
`r07-browser-mmc-followup-20261103-03-writer/`.

Per il perimetro funzionale corrente l'utente considera il Browser
**funzionante**: Home, Back e pagine leggere Google/Wikipedia sono riuscite.
Restano documentate due chiusure iniziali, il falso avviso «Pagina occupata»
e YouTube lento; fluidita UX, crash e video sono lavoro successivo F06. DAB
con riferimento RF e rinviato alla prossima sessione prima della chiusura
R07 offline/live sulla stessa variante.

**Live successivo, 3 novembre 2026 (stesso bundle):** il bundle
`p4-2437d4cf858088d6` e stato trasferito con XMODEM e SHA coincidente,
staged nel nuovo slot p10 (`STAGE_RC=0`) e avviato con `setenv` temporaneo,
senza `saveenv`. Il boot salvato resta R07. Preflight live: CID
`150100384753443452137d1358903400`, 15269888 settori, geometria e UUID
p4/p10 attesi, marker `radio4g-u28a-v2-2gib`, entrambi RO e `tainted=0`.
Hash di R07, scroll7, ponte, app corrente/precedente e runtime coincidenti.
Rescue RAM indipendente verificato sul PC per tre SHA; non avviato. Backup
esterno aggiornato dei dati applicativi, incluso scatto `00000004`:
`firmware/evidence/serial/r07-browser-mmc-live-20261103-02/data-backup.tar.gz`,
9.018.880 byte, SHA-256
`61e3c75aeb0c8b218e80948191fcb9523e04dbbafaf9878c52f8fef62f1b122a`;
50 voci, non immagine integrale p4/p10. Payload SHA
`b3732d39a83caf49825d61c3e318e986cb866cdbcaff4e9f347b60cbc37d9e98`,
manifesto estratto 26/26. Spazio p10 1.459.896 KiB prima dello staging,
1.419.695 KiB dopo, contro 56.692 KiB richiesti con margine. Hash dello slot
ricontrollati, p10 RO, lock e staging parziale assenti.

| Gate live del candidato | Risultato e limite |
| --- | --- |
| Browser | Runtime squashfs RO e loop backing del nuovo slot **PASS**: il difetto di mount del gestore precedente non si ripete. **Funzionante nel perimetro corrente**, con due uscite iniziali secondo l'utente; la prima catturata come `BROWSER_EXIT exit=1 signal=0 expected=0 protocol_failed=1`. Aperture successive, Home, Back, Google e Wikipedia riuscite secondo l'utente, con Wi-Fi connesso per la rete; Google ha mostrato anche un falso avviso «Pagina occupata». Uscite normali `expected=1 protocol_failed=0`, cleanup safe. Dieci cicli senza errore non completati; YouTube lento e senza contenuti, video non qualificato. Investigare launcher/bridge/protocollo e falso timeout prima di dichiarare stabile il Browser. |
| MMC/CD | A lettore vuoto con app ferma, unico boardctl e `DVD_EN` alto stabile: Pioneer `sr0`/INQUIRY valido, TUR sense `02/3A/00`, `drive_status=2`; monitor 20/20 campioni uguali, **senza disco inserito durante il monitor**, quindi non prova espulsione. Dalla UI il disco e passato da status 2 a 3, poi TOC 14; `CD_MEDIA_WAIT power_retained=1`. Traccia 03 suonata >=180 s senza Seek, audio continuo confermato dall'utente; 01/08, Pausa/Riprendi, Next/Seek, Stop ed Eject riusciti. Solo Eject comandato secondo l'utente. Letture lente iniziali assorbite, nessun errore successivo nel log. **PASS mirato** su questo disco/boot; causa del precedente not-ready ancora aperta, monitor con inserimento non eseguito. |
| Camera | **PASS parziale**: cinque cicli sul primo POR, con anteprima, scatto, Galleria, uscita/rientro confermati dall'utente. Nuovi record `00000005`â€“`00000009`, quattro file ciascuno e SHA letti; precedenti `00000001`â€“`00000004` ancora presenti, p4 RO e `tainted=0`. Nessun `3503`, CSI failure o Runtime PM underflow osservato. Secondo POR e altri cinque cicli NON ESEGUITO per scelta dell'utente; nessuna chiusura della causa storica post-POR. |
| DAB | **BLOCCATO RF**: nessun ricevitore indipendente nello stesso punto; nessun nuovo claim su servizi/audio e nessun ClearDB. |
| Shutdown | **PASS ordinario** da UI dopo Browser/CD/Camera: cleanup confermato, GPIO sicuri, `tainted=0`, sync, p4/p10 smontate, `System halted`; poweroff elettrico non disponibile. Writer Microfono e operazioni DAB/Camera pendenti al momento dell'Arresta NON ESEGUITO, rinviati dall'utente. |

Catture COM8: `firmware/evidence/serial/r07-browser-mmc-live-20261103-02/`,
`r07-browser-mmc-live-20261103-02-transfer/` e
`r07-browser-mmc-live-20261103-03-boot/`; la prima sessione POR interrotta
per un blocco del canale di invio e in `r07-browser-mmc-live-20261103-01/`.
Il POR finale e in `r07-browser-mmc-live-20261103-04-r07/`, tutti con
`SHA256SUMS`. U-Boot ha riconfermato il percorso R07 salvato, boot initramfs
`554b1932...`, app `d7e47784...`, p4/p10 RO e `tainted=0`. Il servizio Camera
ha riletto nove record con zero corrotti; i 20 file degli scatti
`00000005`â€“`00000009` hanno SHA identici prima/dopo POR. Non e stato
eseguito un nuovo ciclo anteprima/scatto Camera su R07 o sul candidato dopo
questo POR.

**Chiusura sicura:** il primo `radio4g-app shutdown` su R07 ha rifiutato lo
smontaggio p10 (`Resource busy`), pur avendo fermato app/Camera, smontato p4,
eseguito sync e mantenuto p10 RO. Il proprietario rilevato era un helper
`radio4g-ui --bt-run ... bluetoothctl` lanciato dal reconnect Bluetooth
automatico; un secondo tentativo durante i retry ha rifiutato ancora p10.
Alla fine dei quattro retry (`U27_RECONNECT result=unavailable`), il terzo
shutdown ha dato RC0 e smontato p10. GPIO audio, DAB e DVD sicuri,
`tainted=0`, nessun figlio UI/Browser/writer, poi `halt -f` ha prodotto
`reboot: System halted`. La radio e stata lasciata in halt, pronta a togliere
alimentazione; nessun `saveenv`, scambio boot o intervento p6/bootloader.
Il blocco transitorio p10 da helper BT in shutdown R07 e un difetto di
coordinamento da correggere: il rifiuto del gestore e stato corretto, ma
lo shutdown non deve dipendere dal completamento casuale del reconnect.

Nessuna promozione persistente. Prossimi discriminanti: Browser dopo stop/start
e POR con log launcher/bridge, MMC TUR/sense **durante** inserimento se il
difetto ricompare, Camera sul secondo POR, shutdown con lavoro realmente
pendente e teardown ordinato del reconnect BT. I cinque nuovi scatti sono
dati da preservare; il backup esterno citato precede questi scatti e va
aggiornato prima di qualsiasi intervento che possa compromettere p4.

**Consegna PASS offline (stato al confezionamento):** `firmware/ui-prototype/r07-browser-mmc-20261103-03-delivery/`,
bundle **`p4-2437d4cf858088d6`**, payload 38.283.133 byte. App+sistema,
nessun accesso alla radio in questa fase: era in halt dopo il
collaudo collettivo, selezione persistente R07. Il candidato precedente
`62d79ae7...` rimane nello slot `p4-7d80062f36a80506`. In questa fase
le prove live del successore erano **NON ESEGUITO**; gli esiti successivi
sono riportati sopra. Nessuna promozione Prototype 1.

| Componente consegnato | SHA-256 |
| --- | --- |
| `bundle/payload.tar.gz` | `b3732d39a83caf49825d61c3e318e986cb866cdbcaff4e9f347b60cbc37d9e98` |
| App ARM | `059d57fca1d76fe65f62a23476c569c3e69986a4ff1e75620516fd91bca18960` |
| Initramfs | `91faea589a2b671c63359f54876d29a382144acf3ffeb9c6a41956e7008bd7bf` |

Gate `r07-browser-mmc-20261103-03`: **87/87 host**, R06 **61 risultati senza
failure**, sei ARM/QEMU, ASan/UBSan, confini, manager 15/15, transazioni 16/16,
due build ARM e payload identici, sorgenti stabili. Gate sistema
`r07-browser-mmc-system-20261103-01`: **PASS**, doppio payload di consegna
identico, nove casi staging per copia, API/identita ARM, regressioni prima/dopo
Browser e CD, EIO/eject, monitor MMC host/ARM, Camera PM 100 cicli/fault,
runtime squashfs reale RO con hash errato rifiutato/start idempotente/stop e
loop rilasciato. UI CD_WAITING verificata anche visivamente a 1024x600.
I due tentativi R07 precedenti sono interrotti/superati, non contati come PASS.

`DELIVERY-SHA256SUMS`, report sistema, `gate/report.json`, `gate/r06-report.json`
e immagini sono nella consegna. `bundle/comparison.json` verifica rispetto al
correttivo precedente soltanto tre entry initramfs diverse: gestore app, boot
helper con nuovo slot e UI; Camera PM, kernel/config/DTB, runtime e launcher
Browser invariati. `preservation.json` confronta invece la base R07.
Diagnostica ottica autonoma, sorgenti, manifesti, rollback app R07 e piano
live inclusi; runtime squashfs esterno riusato solo dopo verifica hash.
`recovery-reference.json` e `recovery-ram.txt` fissano rescue indipendente,
hash/CRC/dimensioni e boot senza UUID persistente. Il modulo Camera riusa la
coppia di build identiche del 29 ottobre, ricontrollata contro patch/sorgente.
Lo snapshot immutabile del bundle precede questo riepilogo documentale finale.

**Browser, causa dimostrata nel packaging di sistema.** Confrontati gli
initramfs scroll7, R07 `554b1932...` e correttivo `846729a5...`:
i primi due hanno lo stesso gestore app SHA `9c4dd3d1...`, con avvio runtime,
controllo launcher idle e API Browser v2. Il correttivo sostituisce il gestore
con il template generico `ded49cfe...`, perdendo tutte e tre le aggiunte che
`package-r8.py` inseriva. La cattura del 3 novembre mostra runtime immagine
corretta ma mount squashfs assente; il launcher richiede quel mount RO prima
di avviare Chromium. L'uscita del figlio avvia cleanup e ritorno a Impostazioni:
non e evidenza di un errore rete/CDP o del motore. Il test del gestore estratto
dal vecchio payload fallisce; quello nuovo verifica idle, API, start e guasto
runtime opzionale, mantenendo disponibili le funzioni locali.

Il gestore canonico ora conserva questi contratti senza dipendere da aggiunte
del packager storico. Startup runtime registrato in
`/run/radio4g-browser-runtime.log`; app registra `BROWSER_SPAWN` e
`BROWSER_EXIT` numerici (exit/signal/protocol_failed), senza URL/contenuti.
Engine, bridge, sandbox, limiti memoria e runtime squashfs sono invariati.
Il packager esercita il gestore estratto da ogni nuovo initramfs.

**CD, difetto polling dimostrato e causa fisica ancora aperta.** Dopo dieci
secondi not-ready il worker spegneva ancora DVD; conservava power/fd solo per
absent/tray-open. La nuova attesa distingue `CD_WAITING`, conserva power/fd e
consente refresh della pagina visibile, senza anticipare TOC o audio. Il test
con il vecchio worker fallisce, il nuovo mantiene ritenzione ed Eject; errori
reali conservano cleanup. `status=2` Linux puo essere anche fallback SCSI:
non prova espulsione fisica. Nessun autosense durante il FAIL del 3 novembre,
quindi il motivo iniziale del Pioneer non-ready resta aperto. Il monitor MMC
esplicito serve al prossimo discriminante; CD-DA/PCM/route sono quelli del
PASS mirato del 30 ottobre. [Diagnosi per livello](optical.md#diagnosi-offline-dopo-il-live-del-3-novembre-2026).

Consegna con nuovo slot, initramfs da R07, modulo Camera corretto
dalle due build identiche gia verificate, kernel/DTB/runtime invariati.
Regressioni eseguite: host, R06/R07, ARM/QEMU, sanitizer, confini, transazioni,
due build/payload identici, controllo sorgenti e test del gestore confezionato.
I report storici/interrotti non qualificano lo snapshot finale.

Piano live del bundle in `tools/ram-test-6.18/corrective-r07/delivery.txt`:
identita CID/UUID/geometria/hash/recupero, cattura prima del POR concordato,
backup aggiornato includendo foto 00000004, staging nuovo e boot temporaneo
senza saveenv. Browser mount/launcher/processo prima di protocollo/pagina;
dieci aperture/Back e riapertura post-POR. CD con ownership esclusiva,
TUR/sense/inserimento e power stabile, poi TOC e traccia 03 >=180 s senza
Seek, confronto stesso disco su scroll7 se necessario. Camera dieci cicli su
due POR; DAB con servizi soltanto dopo riferimento RF indipendente; shutdown
con writer Microfono e operazioni Camera/DAB effettivamente pendenti.
Mismatch, perdita dati, taint, GPIO insicuri, uscita Browser, errore CSI o
cleanup incerto impongono stop e cattura, senza force/lazy umount o POR cieco.
Rollback di sistema al R07 salvato dopo halt; rescue RAM indipendente da p10
se boot non praticabile. P6/v15 originale non sono rollback presunti.

Il backup dati applicativi SHA `77416163...` precede foto 00000004 e non e
un'immagine integrale p4/p10. Halt non significa spegnimento elettrico;
nessun gate offline dimostra RF, ascolto, durabilita eMMC o ripetibilita Camera.

### Bundle correttivo successivo al live del 29 ottobre, solo offline

Consegna `firmware/ui-prototype/r07-live-corrective-20261029-01-delivery/`,
bundle `p4-7d80062f36a80506`. **PASS offline**, nessuna connessione alla radio.
Il candidato installato d7e47784... e previous f3bad9e7... restano invariati;
manifesti della consegna precedente e della cattura live verificati integralmente.
Lo snapshot confezionato precede questo aggiornamento documentale.

| Componente | SHA-256 |
| --- | --- |
| `bundle/payload.tar.gz` | `02743281846f8bfb81529581fcfc4ff9ba7d085289e309812dce8a330202cd39` |
| App ARM | `817316e35b8f3e18f4c88d020211d5323f2117619cbd15bb96603a4f23692bbc` |
| Initramfs | `846729a5aa385d7898603c8e9285d74a7adf05297debe07e33ed25511d5d3a70` |

App CD: conserva alimentazione/descrittore durante polling di disco assente,
evitando i cicli DVD 1/0 dimostrati nel log. L'espulsione fisica non e ancora
attribuita: diagnostica MMC TUR/INQUIRY con autosense inclusa, senza comandi
mutanti impliciti. Linux: modulo OV5640 con ownership Runtime PM per stream,
off duplicati e cleanup di start fallito bilanciati; errore iniziale SCCB
`3503` ancora aperto. Sistema: shutdown ferma runtime Browser prima dei
volumi e controlla distacco loop; cwd del gestore portato a `/`.
Motore/UI Browser, DAB, FM e golden audio invariati. Kernel e DTB identici a R07.

Gate WSL `r07-live-corrective-20261029-01`: 86/86 host, R06 completo senza
failure, sei ARM/QEMU, sanitizer, manager 15/15, script 16/16, sorgenti stabili,
due ARM e payload identici. Gate aggiuntivo `r07-system-delivery-20261029-01`:
due payload correttivi identici, identita/API ARM, manifesti e contenuti,
staging reale su fixture con nove fault, eject dopo EIO, MMC host/ARM,
callback Camera originale fallisce e corretto passa 100 cicli host/ARM,
sei fault start e fault stop; due build modulo identiche e zImage invariato.
Loop/squashfs reale provato in namespace WSL; non prova durabilita eMMC.

**Percorsi distinti dopo gli scambi precedenti**, da riconfermare live per hash:
boot R07 nello slot `/bundles/p4-e49c0872ee18733a/boot`, app R07 sotto
`/persist/bundles/p4-3f959fb2970a4564/app`; scroll7 boot nello slot
`/bundles/p4-3f959fb2970a4564/boot`; ponte boot sotto
`/bundles/p4-e26bcf787feff28d/boot`, app ponte `p4-497eb99b5e6c3249`.
Il nome della directory non identifica il trio che contiene.

La consegna deriva dall'initramfs R07 esatto, non dal payload triage8 del gate.
`bundle/README.txt` contiene preflight, trasferimento verificato, staging nuovo
con lock/sync/RO, selezione U-Boot **temporanea senza saveenv**, recupero e
rollback al boot R07 conservato. Nessuno scambio del boot installato; nessuna
promozione persistente inclusa. Il nuovo slot conserva anche d7e47784... come
app previous. Camera/shutdown richiedono initramfs: app-only non li corregge.
Il live del 30 ottobre e riportato sotto. Non esiste un'immagine esterna
integrale p4/p10; p6 e v15 originale non sono rollback presunti.

| Requisito | Esito candidato e prossimo discriminante |
| --- | --- |
| DAB identita/Cancel/cache | PASS regressioni offline; ricezione BLOCCATO da riferimento RF mancante. Nessuna modifica enumerazione; confronto nello stesso punto e cattura TX/RX prima di interventi |
| DAB servizi/audio | NON ESEGUITO: doppia enum, reload, selezione/Playing, ascolto utente separato, volume/mute/Stop, DAB->FM e shutdown pendente |
| CD | PASS polling senza power-cycle ed eject dopo errore offline; ritenzione disco/TOC/audio live NON ESEGUITO, difetto storico FAIL non chiuso |
| Camera | PASS bilanciamento PM offline; causa SCCB BLOCCATO da riproduzione target. Dieci cicli preview/scatto/Cancel/rientro e due POR, SHA/rilettura/p4 RO NON ESEGUITO |
| Shutdown | PASS ordine teardown/fault/loop offline; UI shutdown, app stop, halt, writer attivo e GPIO/taint target NON ESEGUITO |

Prossimo live limitato ai quattro percorsi della tabella, preservando foto/WAV
e baseline delle funzioni riuscite. Niente video/YouTube. Log, stato Playing,
conferma utente dell'audio udibile e halt restano evidenze separate.

### Collaudo collettivo correttivo, 3 novembre 2026

Nuovo POR sulla radio CID `150100384753443452137d1358903400`, catturato
su COM8. U-Boot salvato puntava ancora a R07
`/bundles/p4-e49c0872ee18733a/boot`; selezionato soltanto in RAM il boot
correttivo `/bundles/p4-7d80062f36a80506/boot`, senza `saveenv`.
Geometria p10 `3272704/4194304`, p4 `7475200/7405568`, UUID attesi,
p4/p10 RO e `tainted=0`. L'app corrente nello slot correttivo e
`62d79ae771b9eac46926860d1fbc49773f4ede4fdb30da535d3cccd3f32305f0`.

| Percorso | Esito live |
| --- | --- |
| CD | **FAIL prima del TOC** con lo stesso disco secondo l'utente: disco inserito, UI `Errore lettura CD`; ripetuti `CD_TOC_FAILED phase=drive_status status=2` (tray open), una volta `status=3` (not ready). Eject UI `ok=1`, reinserimento e attesa non hanno risolto. Traccia 03/180 s e buffer PCM non esercitati; non attribuire il difetto al buffer. |
| Browser | **FAIL** secondo l'utente: torna da solo a Impostazioni. Wi-Fi associato; l'immagine runtime candidata coincide con l'hash atteso `7687a1f2...`. Causa di launcher/processo ancora da isolare; nessuna prova di video. |
| Camera | **PASS mirato**: anteprima, scatto e rientro confermati dall'utente; servizio `CAM_CHILD job=2 status=0` e `Foto salvata e verificata`, nuovo record `00000004` su p4, ritorno RO. Nessun underflow Runtime PM osservato, `tainted=0`; ripetibilita su due POR e dieci cicli ancora aperta. |
| DAB | Scansione RF esplicita completata, `DAB_ENUM_COMPLETE count=0 rf_scan=1`, lista vuota e Play bloccato. Nessun ClearDB. Ricezione/audio non qualificati: serve riferimento RF indipendente o cattura protocollo. |
| Shutdown | **PASS per arresto UI dopo i percorsi sopra**: cleanup UI/audio, GPIO sicuri, `tainted=0`, sync, p4/p10 smontate, `System halted`. Kernel: `Power off not available`; nessuna prova di poweroff elettrico. Writer attivo e operazione pendente al momento dello shutdown non esercitati. |

Catture locali `firmware/evidence/serial/r07-collective-live-20261103-01/`
(POR) e `r07-collective-live-20261103-01b/` (boot e test), con `SHA256SUMS`.
Il primo controller seriale aveva stdin chiuso: e stato riaperto mentre U-Boot
era fermo, senza reset o modifica dell'ambiente. Nessuna promozione
persistente: al prossimo POR torna il boot R07 salvato. Prossimi discriminanti:
stato MMC/SCSI del Pioneer durante inserimento e refresh, Browser con
diagnostica launcher/processi, Camera su cicli/POR, DAB con riferimento RF;
poi shutdown con writer realmente pendente.

### App CD buffer live, 30 ottobre 2026

La candidata app-only `r07-cd-buffer-20261030-02-delivery` (ELF SHA-256
`62d79ae771b9eac46926860d1fbc49773f4ede4fdb30da535d3cccd3f32305f0`)
aggiunge letture CD-DA fino a otto settori, fallback stabile a un settore se
il bridge rifiuta il batch, buffer PCM di 16 periodi e log dei tempi di
lettura/scrittura. Route, formato, attenuazione e cleanup audio restano quelli
qualificati. Gate R07 offline **PASS**: 86/86 host, R06 senza failure,
ARM/QEMU, sanitizer, fault transazionali, due build e payload identici.
`SHA256SUMS` della consegna verificato prima del trasferimento.

POR concordato con cattura COM8: U-Boot salvato R07
`/bundles/p4-e49c0872ee18733a/boot`; candidato
`/bundles/p4-7d80062f36a80506/boot` selezionato solo in RAM, senza
`saveenv`. CID `150100384753443452137d1358903400`, geometria p10
`3272704/4194304`, p4 `7475200/7405568`, UUID, marker
`radio4g-u28a-v2-2gib`, app candidata precedente `817316e3...`, initramfs
`846729a5...`, mount RO e `tainted=0` confermati. Backup esterno dei dati
applicativi precedente SHA `77416163...` ancora verificato; non e una copia
integrale p4/p10. L'ELF e stato trasferito in `/tmp` con XMODEM e SHA target
coincidente. Primo `update` RC1 **prima della scrittura** per bit eseguibile
mancante sul file RAM; dopo `chmod 755` e nuova verifica SHA, `update` RC0.
`current` del solo slot candidato e `62d79ae7...`, `previous` `817316e3...`,
p10 torna RO. `radio4g-app start` RC0 e Home silenziosa confermata.

| Gate | Esito live |
| --- | --- |
| CD | **PASS mirato**: Pioneer DVR-K06 Q609, disco trattenuto, TOC 14 tracce. L'utente conferma musica continua e corretta su traccia 01, Seek avanti, Next, traccia 08, Pausa/Riprendi e Stop. Log `CD_PLAY`, stati coerenti, nessun `CD_READ_FAILED`, `CD_WRITE_SLOW` o fallback; picchi `CD_READ_SLOW` dopo spin-up fino a 247 ms. `CD_CLEANUP safe=1`, amplificatore sicuro, p4/p10 RO. FM avviata esplicitamente e udibile; ritorno a CD ed Eject esplicito `ok=1`. |
| Shutdown | **PASS per app stop da Home e UI shutdown durante FM udibile**: app stop RC0, `UI_SHUTDOWN_TOTAL confirmed=1`, nessun figlio UI. UI shutdown conferma cleanup/GPIO, `tainted=0`, sync, p4/p10 smontate e kernel `System halted`. Browser runtime non era montato nel boot candidato; writer e operazioni pendenti non esercitati. Nessuna prova di spegnimento elettrico. |
| DAB, Camera | **NON ESEGUITO** in questa sessione app-only; discriminazione RF DAB resta **BLOCCATO** senza ricevitore indipendente, SCCB/CSI Camera ancora aperto. |
| Browser | **NON ESEGUITO** qui; il crash osservato nel precedente boot correttivo resta aperto. |

Rollback di sistema dopo halt e POR concordato: U-Boot ha riletto il percorso
R07 salvato e lo ha avviato senza `saveenv`. In esecuzione ora app R07
`d7e47784b0c2234c7763e105a22523deebb06dd6e74f01697184c36030a6f338`
da `/persist/bundles/p4-3f959fb2970a4564/app`, Home silenziosa confermata,
p4/p10 RO, runtime Browser R07 montato RO su loop0, `tainted=0`. Il boot
correttivo non e selezionato; nel suo slot p10 resta la nuova app
`62d79ae7...` con `previous 817316e3...`. Due segmenti di cattura
`firmware/evidence/serial/r07-cd-buffer-live-20261030-01{,b}/` hanno
`SHA256SUMS` verificati: la prima connessione ha registrato il POR, la
seconda tutti i comandi e il rollback. Prossimo discriminante CD: ripetere
traccia 03 dello stesso disco per almeno 180 s senza Seek, con ascolto utente
e tempi di lettura/PCM; il PASS attuale non qualifica quella traccia o la
durabilita eMMC.

### Follow-up DAB e Browser sul correttivo, 30 ottobre 2026

Nel boot temporaneo precedente, dopo il rollback per FAIL CD, il candidato
`817316e3...` e stato riavviato per i gate non RF. L'utente ha confermato
Home silenziosa, due comandi UI **Rileggi servizi DAB** con lista vuota e UI
reattiva, poi lista ancora vuota e Play bloccato dopo stop/start app. Il log
registra due `DAB_ENUM_COMPLETE count=0 rf_scan=0` e catalogo caricato a zero;
nessuno scan o ClearDB. Controllo DB/ownership **PASS**; RF, servizi e audio
**BLOCCATI** senza ricevitore indipendente. Il Browser e tornato alla pagina
Impostazioni dopo pochi secondi, ripetutamente anche dopo connessione Wi-Fi,
secondo l'utente: **FAIL Browser**, causa non isolata. Lo shutdown successivo
ha confermato rilascio runtime Browser, sync, p4/p10 smontate, GPIO sicuri,
`tainted=0` e kernel halt. La cattura
`firmware/evidence/serial/r07-corrective-live-20261030-02/` ha
`SHA256SUMS` verificati. Nessuna qualifica Camera o audio DAB da questo boot.

### Correttivo R07 live, 30 ottobre 2026: rollback dopo FAIL CD

`p4-7d80062f36a80506` ha superato i tre manifesti host e il controllo
23/23 dei file estratti in RAM sulla radio. Preflight: CID, 15269888 settori,
p10 `3272704/4194304`, p4 `7475200/7405568`, UUID e marker attesi;
boot R07/scroll7/ponte, app corrente/precedente e runtime verificati per SHA.
Foto `00000002`/`00000003`, WAV `m000002-s2-g0-f0.wav` e sidecar inventariati.
Backup esterno **dei dati applicativi**, non delle partizioni integrali:
`firmware/evidence/serial/r07-corrective-live-20261029-01/data-backup.tar.gz`,
7744512 byte, SHA-256 `7741616345434fae2993a5ad794951dd9ee80eae5fae8cf19ef6f4d2b86319af`.
Rescue RAM indipendente da p10 verificato sul PC per SHA/CRC e gia provato
live dopo migrazione; non avviato in questa sessione.

Payload trasferito XMODEM in RAM e verificato SHA. `stage-p10.sh` RC0 ha
pubblicato il nuovo slot senza scambio boot, con hash finali, p10 RO e
`tainted=0`. App stop aveva ricevuta pulita, GPIO sicuri; runtime Browser
smontato e backing loop assente. Dopo shutdown con p4/p10 smontate e messaggio
kernel `System halted`, POR concordato. `printenv` completo ha registrato
`bootcmd=run bootcmd_radio4g` e percorso salvato
`/bundles/p4-e49c0872ee18733a/boot`. Boot candidato selezionato **solo in RAM**,
nessun `saveenv`; app `817316e35...`, initramfs `846729a5...`, modulo
`/modules/ov5640.ko` `f87414b8...` e helper app/boot/runtime verificati
contro l'initramfs. Home silenziosa confermata dall'utente, p4/p10 RO.
Il modulo OV5640 era presente ma non caricato: nessuna prova Camera eseguita.

| Gate | Risultato live |
| --- | --- |
| DAB RF/servizi | **BLOCCATO**: nessun ricevitore indipendente disponibile. Nessuno scan, ClearDB o test audio; protocollo T4B non acquisito. |
| CD identita/media/TOC | **PASS parziale**: Pioneer DVR-K06 Q609 su sr0, TUR/INQUIRY a disco assente con sense 3A, poi `becoming ready` e `disc-ok/audio` senza load/eject impliciti. Disco trattenuto, TOC 14 tracce. |
| CD play/audio | **FAIL**: traccia 03 selezionata dall'utente, `CD_PLAY` nel log, ma musica udibile solo a tratti secondo l'utente. Stop e cleanup `safe=1`, disco trattenuto. Traccia 01 selezionata in seguito; stop app RC0, ricevuta e audio cleanup confermati. Nessuna causa decoder attribuita; MMC post Stop ancora `disc-ok/audio`. |
| Camera | **NON ESEGUITO**: dieci cicli e secondo POR non provati dopo FAIL CD; SCCB/CSI aperti. |
| Shutdown | **PASS limitato** per app stop e halt senza writer: ricevuta pulita, runtime Browser rilasciato, loop assente, sync, p4/p10 smontate, GPIO sicuri, `tainted=0`, `System halted`. UI shutdown e writer/operazioni pendenti **NON ESEGUITO**. |

Evidenza volatile candidata esportata e verificata:
`firmware/evidence/serial/r07-corrective-live-20261030-boot/candidate-evidence-final.tar.gz`,
SHA-256 `f48f42fae7df33ff666a8f2eefbaf06380c4765b5b00119f86538875449ae922`.
Rollback dopo FAIL: shutdown e kernel halt confermati, POR concordato;
U-Boot ha mostrato percorso salvato R07. Un invio seriale multiplo ha
temporaneamente troncato il valore RAM; e stato corretto e riletto **prima**
del boot, senza `saveenv`. Boot R07 `554b1932...`, app current
`d7e47784...`, previous `f3bad9e7...` verificati. Il nuovo slot resta
staged con initramfs `846729a5...` e app `817316e3...`, non selezionato.
Stato finale: Home silenziosa confermata, app R07 in esecuzione, p4/p10 RO,
runtime Browser RO montato, `tainted=0`; CD espulso fisicamente durante il
POR secondo l'utente. Nessuna promozione persistente. Prossimo test
discriminante: catturare tempi/letture CDDA e stato MMC/SCSI durante il play
intermittente con disco noto, distinguendo lettura USB, pipeline PCM e drive;
confrontare la stessa traccia/durata sul boot scroll7 conservato. Il FAIL
non prova ancora una regressione: la qualifica RAM lunga era su MATSHITA,
mentre scroll7 sulla nuova unita ha confermato tracce 1/4; il ciclo CDDA/PCM
e invariato nel sorgente scroll7/correttivo e manca telemetria dei tempi.
Il rollback immediato dopo il FAIL ha seguito il gate di arresto richiesto
per discrepanze; per questo DAB non RF e gli shutdown sotto carico non sono
stati continuati nello stesso boot candidato.

### Prototype 1 R07 live, 29 ottobre 2026

Sulla nuova unita (CID `150100384753443452137d1358903400`) la consegna
`r07-prototype1-dab-20261029-01-delivery` ha superato checksum esterni e
interni. Preflight live: p10 2 GiB, p4 3616 MiB, UUID attesi, 1,5 GiB liberi
su p10, volumi RO, `tainted=0`, app precedente `f3bad9e7...`, scroll7 e ponte
presenti. ELF e gestore verificati in `/tmp` (SHA-256 rispettivamente
`d7e47784b0c2234c7763e105a22523deebb06dd6e74f01697184c36030a6f338`
e `f9eb1392d9223c1960d4df14755597b608a25b309a9b488da020691072fc810c`).
Stop precedente RC0/2 s con ricevuta pulita; update app-only RC0, hash
installato coincidente, p10 tornata RO. Nessun cambio di kernel, initramfs,
DTB, bootloader, p6 o geometria. Cattura continua:
`firmware/evidence/serial/r07-prototype1-live-20261029/`.

| Punto | Esito live e limite |
| --- | --- |
| 1 Home/controlli | PASS: utente conferma silenzio, touch/encoder/tasti, volume/mute, standby/wake senza autoplay. Stop app da Home RC0/1 s, cleanup confermato, restart RC0. |
| 2 FM | PASS per cache 2/64 iniziale, audio/Stop, scan completa 50 frequenze con commit generazione 3, Cancel dopo 8 candidate senza commit parziale, reload 3/50 e stop app RC0/1 s. Utente conferma audio e due Stop; RDS PS NAK su frequenze provate, nessun nome attribuito. |
| 3 DAB | PASS per rilettura DB 0, Play bloccato, scan RF esplicita 0, cache 2/0, Cancel sicuro e reload. Ricezione, doppia enumerazione con servizi, Play/audio e DAB->FM BLOCCATI da DB vuoto e assenza di riferimento RF indipendente. Lo stop app tentato durante scan e avvenuto dopo completamento, quindi shutdown con scan pendente NON ESEGUITO. |
| 4 Wi-Fi/ora/Web | PASS per reconnect manuale, IP/DNS, NTP `https_trusted=1`, perdita rete, Stop e reconnect. Web con audio udibile su alcune stazioni e cleanup sicuro; altre danno `errno=11` o ascolto a scatti. HTTP/HTTPS/HLS individuali non attribuiti: copertura per formato NON ESEGUITA. |
| 5 Bluetooth | PASS: utente conferma snapshot, reconnect, Web in cuffia, perdita link/recupero. Due `BT_AUDIO_OPEN/CLOSE safe=1`, stop app RC0/2 s, bond preservati. CD->BT NON ESEGUITO per difetto CD. |
| 6 CD/microSD | CD FAIL: disco inserito espulso subito, `CD_TOC_FAILED phase=drive_status status=2`; niente tracce/audio/seek qualificati. microSD PASS nei percorsi riferiti dall'utente: WAV/MP3, seek, Stop, rimozione/reinserimento; exFAT montata RO, indice 54, log WAV/seek e cleanup sicuro. MP3 non identificato nel log selezionato; vecchio zero-frame NON ESEGUITO. |
| 7 Camera/Microfono | PASS per due nuovi scatti `00000002` e `00000003`, preview/rientro e galleria confermati; raw UYVY 614400 byte ciascuno, SHA registrati nella cattura. Nuovo WAV `m000002-s2-g0-f0.wav`, SHA `96da16b303f03edcf38d67abdb668670e6559ba2832e5f5749be8f99d2980c4c`, sidecar coincidente, directory-sync riuscito, voce/playback/rilettura/Cancel confermati. Dopo POR Camera ha dato `ov5640_write_reg reg=3503`, Runtime PM underflow, pipeline `-6`: difetto Linux/CSI aperto; servizio Camera disattivato per nuovi scatti fino a POR. |
| 8 Browser | PASS per pagina leggera, Back, riapertura, cambio Web/Browser e Stop secondo utente; cleanup Browser confermato e nessun figlio residuo dopo stop app RC0/2 s. Clip locale e YouTube NON ESEGUITI; nessuna attribuzione OOM o accelerazione da questa prova. |
| 9 Persistenza/recupero | PASS per preferenze, FM 3/50, DAB 0, reti/bond, foto e WAV dopo stop/start e POR; utente conferma riapertura. POR con `Reset cause: POR`, boot R07, hash app invariato, p4/p10 RO, `tainted=0`. Rollback app-only RC0 a `f3bad9e7...`, start e reload riusciti; ripristino RC0 a `d7e47784...`, previous `f3bad9e7...`, start/Home silenziosa confermata. Rollback di sistema scroll7 NON ESEGUITO. |

UI shutdown ha confermato cleanup ma il primo `umount /data` e fallito
perche la console diagnostica era dentro p4. Spostata in `/tmp`, p4 e stata
smontata; p10 era ancora occupata dal loop squashfs Browser, senza figli
Browser. Smontato il runtime RO, il gestore RAM ha dato `SHUTDOWN_RC=0`,
entrambi i volumi smontati, poi Linux `System halted`. Il launcher installato
non include questa correzione di shutdown: ripetere il test senza console
in p4 e correggere il distacco del runtime Browser nel livello di sistema.
Gli stop app sani osservati sono stati entro 2 s, con ricevuta pulita,
worker confermati, GPIO tuner/amplificatore sicuri e `tainted=0`. Nessun
cleanup incerto e stato promosso. Stato finale: radio accesa, Home silenziosa,
boot R07, `current d7e47784...`, `previous f3bad9e7...`, p4/p10 RO.

### R07 live e fix FM del 24 ottobre 2026

Sulla nuova unita, CID `150100384753443452137d1358903400`, il payload R07
`p4-3f959fb2970a4564` e stato installato in p10 con preflight di identita,
layout, hash, spazio, baseline scroll7 e ponte. Primo POR: Home visibile e
silenziosa, timeout/standby/manopola reattivi, Wi-Fi connesso. p4/p10 RO e
`tainted=0`. Lo slot di boot persistente e R07; scroll7 resta nello slot
scambiato e come app precedente. Il boot temporaneo scroll7 ha riprodotto
`FM_SCAN_STOP_UNCONFIRMED`, quindi la sola lista FM vuota e il fallimento della
scansione non distinguono una regressione R07. Nessun `saveenv` o modifica p6.

La scansione FM automatica con cache assente ha trattenuto il tuner e impedito
la sintonia selezionata. `radio4g-app stop` ha restituito 1 e la UI R07 ha
registrato `UI_AUDIO_WORKER_CLEANUP confirmed=0`, quindi il cleanup rimane
formalmente incerto. La UI e stata fermata; una diagnostica RAM autonoma del
T4B ha poi confermato Stop ACK e GPIO sicuri con storage smontato. Il lock
incerto e stato conservato in `/run/radio4g-ui.lock.uncertain-r07`, senza
creare una falsa ricevuta `radio4g-app.clean`. Il gestore `radio4g-app stop`
ha quindi passato i controlli di sicurezza per l'aggiornamento.

La nuova app disabilita la scansione automatica se la cache FM manca; la
scansione da Info resta esplicita. Sorgente alla revisione
`4ab86be67a265e3e8421c6dcd482a05bb640b306` con patch SHA-256
`84e81c05c978dddfbb5baac905f8300a5978220888484b097d2f2d04afb21a63`;
build in `$RADIONOVELLI_BUILD_ROOT/firmware/ui-prototype/r07-livefix-20261024-01/`.
Suite host 84/84 e regressione mirata 1/1 passate, build ARM con identita/API
Camera compatibili. ELF SHA-256
`0d02ce40877ea819cf9856739308e11f5d1cc101d8e0c5fb563ac24997b47f92`.
Trasferito via COM8 a 460800 con SHA host/target coincidenti, poi
`radio4g-app update` RC0: `current` punta al nuovo hash, `previous` conserva
`5135fbbaaccc9e7df1a0e705a0860fcb3d4a26caf9ea472e270e7c76befa297a`.
p10 e tornata RO, UI riavviata con cache FM mancante ma senza scansione
automatica. L'utente conferma FM udibile, Stop riuscito e UI reattiva; il log
registra ricerca forward con frequenza effettiva 87,6 MHz, Playing e shutdown
senza errore. Il rilascio dello slider usa la ricerca locale e puo sintonizzare
una frequenza vicina a quella scelta. L'utente ha avviato una seconda sintonia
a 100,3 MHz e confermato anche il secondo Stop con UI reattiva; il log ha
registrato startup/shutdown del tuner senza errore. Non e stata chiesta una
seconda conferma di audio udibile. POR della nuova app resta aperto.

**Arresto ancora difettoso:** `radio4g-app stop` dopo il secondo Stop FM ha
atteso circa sei minuti, restituito RC1 e registrato
`UI_AUDIO_WORKER_CLEANUP confirmed=0` e `UI_SHUTDOWN_REQUEST cleanup=uncertain`.
Browser, Camera, Bluetooth, Microfono e storage hanno confermato il proprio
cleanup, ma cio non conferma quello audio. Nessuna ricevuta finale di cleanup
e stata creata. La UI era uscita, p4/p10 erano RO, GPIO tuner/amplificatore
in stato sicuro e `tainted=0`: osservazioni di sicurezza distinte dal rilascio
del worker. Nel primo fix il runner FM inizializzava `scan.released=false`
pur avendo disabilitato la scansione automatica; il close attribuiva quindi
ownership a uno scanner mai partito. La correzione sorgente inizializza
`released=true` e il test mirato verifica la chiusura senza avvio scan.
Patch sorgente SHA-256
`3a3366d20bdd29059540d9f2cee901c53ebe4fdd4526a4c263ed307e6591fc47`;
ELF ARM SHA-256
`d563851f7750d9ac01837f08baddc3cefc28dbae2453799d90e073990e882429`.
Test mirato 1/1 e build ARM passati; la suite 84/84 precede questa seconda
correzione. L'ELF e stato trasferito e verificato per hash in `/tmp` ma **non
installato**: p10 conserva il primo fix FM. Questa correzione non dimostra
ancora il cleanup live; l'incertezza dell'originale R07 e di scroll7 durante
una scansione reale resta un caso separato.

DAB: diagnostica r9 in `/tmp`, con p4/p10 smontate, ha letto
`stored_total=0`. La scansione esplicita 0..40 con antenna collegata in zona
Roma e finita con `fresh_dab_total=0`, exit 10, Stop ACK e GPIO sicuri.
Il vecchio catalogo TSV da 57 voci non rappresenta il DB corrente; R07 blocca
correttamente il Play legacy. [Percorsi FM](fm.md) e [DAB](dab.md) riportano i
limiti e il prossimo test discriminante. Catture seriali e hash in
`$RADIONOVELLI_BUILD_ROOT/firmware/ui-prototype/r07-live-20261024-01/` e
`r07-livefix-20261024-01/`.

**Stato alla chiusura della sessione:** runtime Browser fermato, servizio Camera
quiescente, p4/p10 smontate, nessun processo UI/media residuo osservato,
`tainted=0`, `sync; halt -f` con `System halted` sulla console a 115200.
La radio non ha subito un nuovo POR dopo il primo fix; il boot persistente
resta R07 e lo slot scroll7 rimane disponibile per rollback. L'arresto Linux
non dimostra spegnimento elettrico.

**Copertura live R07 al 24 ottobre.** Le conferme dell'utente sono distinte dai
log e dalle prove di precedenti release:

| Superficie | Evidenza R07 | Da collaudare nella candidata app completa |
| --- | --- | --- |
| Boot, Home e controlli | Primo POR riuscito; Home 1024x600 visibile e silenziosa; timeout, standby e manopola volume reattivi | Wake senza autoplay in ogni sorgente, touch/encoder/tasti/mute, riavvio dopo nuovo update e POR |
| Wi-Fi e ora | Connessione Wi-Fi automatica riferita dall'utente | IP/DNS/HTTP, reconnect, cambio rete, credenziali e NTP/RTC dopo POR; LTE separato |
| FM | Lista iniziale vuota, scan automatica bloccante nell'originale; col primo fix audio udibile e due Stop riusciti | Scan esplicita/Stop ripetuto, cache p10/commit/reload dopo POR, RDS, volume/mute, scanner contro altre sorgenti e shutdown confermato |
| DAB | R07 blocca Play del catalogo legacy; sonda RAM: DB 0 e nuova scansione 0 con antenna collegata a Roma | Diagnosi RF/antenna e identita DB prima di Play; eventuale audio solo con servizio fresco verificato; Stop e ritorno a FM |
| Web radio, CD, microSD | Nessuna riproduzione R07 confermata | Apertura, audio, cambio, Stop, errori; CD TOC/eject, microSD rimozione e file problematico; speaker/BT secondo route valide |
| Bluetooth e LTE | Cleanup Bluetooth confermato nello stop; nessuna connessione/ascolto R07; LTE non esercitato | Pairing/reconnect A2DP, route Web/CD, perdita link e cleanup; LTE solo con preflight proprio |
| Camera, galleria e Microfono | Servizi Camera/Microfono hanno confermato cleanup; nessuna nuova acquisizione R07 | Preview/cancel/scatto e rilettura dopo POR, regressione Runtime PM; WAV, sidecar, playback e bias dopo FM/DAB |
| Browser/YouTube | Cleanup del runtime confermato; nessuna sessione Browser R07 completata | Apertura/Back/chiusura, crash/ProtocolError, audio/video, cambio con Web e reaping sul target |
| Persistenza e arresto | Update del primo ELF app RC0, p10 tornata RO; ultimo stop RC1 dopo circa sei minuti | Fix dello stato scanner mai avviato, Stop durante scan reale, worker trattenuti, ricevuta cleanup veritiera, commit/fault/rollback e retention dopo POR |

**Prossimo incremento app:** riesaminare i percorsi validati nei documenti di
`docs/research/linux-6.18/` e portarli nella composizione R07 per tutte le
superfici pertinenti, senza cambiare golden audio, protocolli, ABI Browser,
kernel o dati. Per ogni modulo distinguere configurazione gia corretta,
divergenza dell'app e difetto ancora indeterminato sul target. Includere la
correzione `scan.released` e regressioni di avvio senza scanner, scan/cancel e
shutdown; eseguire gate host/R06/R07, ARM/QEMU, test transazionali e doppio
payload con nuovo snapshot. Solo dopo preflight di identita/recupero e
aggiornamento app esplicito, svolgere il collaudo live della matrice sopra.
Il DAB con DB zero e il `ProtocolError` Browser storico possono richiedere
diagnosi specifica: un bundle completo non equivale a esito positivo anticipato.

**Candidata correttiva offline del 27 ottobre:** gate
`r07-corrective-gate-20261027-01` **PASS**, 84/84 host, doppia build ARM e
payload byte-identici, regressioni R06, QEMU, sanitizer e transazioni. Il
payload completo ha SHA-256
`f2c5ddfbe713934c720c66677835efb008097e0d8889f39c47f8f57ac6306c51`
e ID `p4-9b43d9f24da5867e`, ma il suo script di staging assume come
predecessore scroll7, non R07 installato: non usarlo per lo switch diretto.
Per il prossimo collaudo e preparato l'aggiornamento **solo app** in
`r07-corrective-gate-20261027-01/app-update/`, con ELF SHA-256
`3a986c40d1c45a491be85c349491eab2ee645a1d9e11a70af8be0facebdb847b`
e manifesto che richiede l'app installata
`0d02ce40877ea819cf9856739308e11f5d1cc101d8e0c5fb563ac24997b47f92`.
Preflight live deve rileggere hash, unita, geometria e recupero prima di
trasferimento/update. Radio ancora spenta; nessuna scrittura live eseguita.
I fix offline coprono scanner FM mai avviato o fallito ma rilasciato, nomi
RDS same-tune, refresh cache FM durante uso e durate delle fasi di shutdown.
Lista DAB v1 valida consultabile al cold start, ma non viene ancora generata
o verificata col DB T4B corrente: Play persistente resta bloccato. Tempi di
arresto, commit FM, RF DAB e le altre regressioni richiedono misura live.
**Riesame successivo:** il gate e l'ELF sopra identificano il primo candidato,
ora superseded dalle modifiche a lease FM, adattatore audio e recupero cache
in sola lettura. Non trasferire quell'ELF; il nuovo snapshot deve ripetere R07
e produrre un nuovo hash prima del preflight sulla radio.
Il nuovo gate `r07-cache-review-gate-20261027-01` e **PASS**: 84/84 host,
16 passi R07 senza failure, R06, ARM/QEMU, sanitizer e doppio payload identico.
App-only corrente: `app-update/radio4g-ui`, SHA-256
`123cd79bf4464db9e62d7e388aeb8bce087bd3c60bfb23a87778e122e827f532`;
manifesto app-only richiede l'hash installato del primo fix FM indicato sopra.
Payload completo ID `p4-a4b464319ece64bf`, SHA-256
`4a3b55852b61fa56b78b4fdeb3cffb6fd42abf21103501165db270a7c39d58f5`,
solo riferimento riproducibile perche presuppone scroll7 come predecessore.
Nessuna nuova prova live; DAB continua a richiedere enumerazione e identita DB,
mentre tempi di arresto e commit su eMMC richiedono misure sulla radio.
Un audit ulteriore ha aggiunto campioni RDS distinti per apprendere il nome
durante l'ascolto e la regressione scan con RDS NAK. Anche l'ELF
`123cd79b...` sopra e quindi storico: non trasferirlo. Il gate successivo
deve essere fatto sul nuovo snapshot prima di ogni collaudo.
Il gate successivo `r07-deep-cache-gate-20261027-02` si e concluso il
28 ottobre con **PASS**: 84/84 host, R06, ARM/QEMU, sanitizer, transazioni,
sorgenti stabili e doppio payload identico. Il solo ELF app candidato in quel gate era
`app-update/radio4g-ui`, SHA-256
`e29e210b2a1f09eb82042873b04844724538a3ce951200974d109a9ce0cc623e`.
Il manifesto app-only richiedeva il primo fix FM allora installato;
verificare sempre l'hash live prima di qualsiasi trasferimento/update. Il payload
completo `p4-ff01837f9df126cb` resta riferimento offline e non procedura
di aggiornamento su R07 gia installato. DAB e shutdown live restano aperti.

**Collaudo live del 28 ottobre, ancora in corso.** Preflight su COM8: CID,
geometria e UUID p10/p4 confermati; entrambi i volumi RO, `tainted=0`,
ponte di recupero presente. L'app `e29e210b...` e stata installata con
`radio4g-app update` RC0, hash target coincidente e boot bundle invariato.
Home visibile e silenziosa secondo l'utente. Lo stop app da Home e terminato
RC0 in circa 2 s, con `UI_AUDIO_WORKER_CLEANUP confirmed=1` e shutdown
totale UI di 1126 ms; il precedente fix FM aveva richiesto 396 s e dato RC1.
L'utente ha confermato audio FM, UI reattiva e Stop FM immediato; il log
conferma startup/shutdown tuner senza cleanup failure e `tainted=0`.
La cache FM manca ancora, quindi nessun commit, reload o nome RDS e validato.

Durante questa prova e emerso un difetto della vista: con il servizio ora
disponibile, il ramo "Stato del sistema" terminava prima di disegnare
"Aggiorna stazioni FM". Corretto il ramo attivo in `ui/view.c`. Il gate
`r07-live-fm-scan-ui-fix-20261028-01` e **PASS**, con 84/84 test host e due
ELF ARM identici, SHA-256
`793476ed466c3bd8ed0231d25e107f1ab6a6365ce4af0465a5a5b829d71b8c46`.
L'ELF e stato trasferito via COM8 a 460800 con hash target verificato,
identita/API Camera compatibili; `radio4g-app update` RC0 lo ha posto in
`current`, conservando `e29e210b...` in `previous`. p10 e tornata RO;
`radio4g-app start` RC0 e `UI_READY` senza autoplay. Verifica fisica del
pulsante, scansione FM, commit/reload e arresti durante scansione restano
da completare. Il catalogo DAB legacy da 57 voci e visibile ma il Play resta
bloccato finche il DB tuner non ne conferma l'identita.

La scansione FM esplicita dalla Diagnostica e poi terminata
`complete=1 cancelled=0 failed=0`, con 62 frequenze e
`FM_SCAN_CLEANUP safe=1`. `STATION_CACHE_COMMIT` ha registrato generazione 1,
62 voci e `success=1`; il reader separato ha confermato record valido e p10
RO. L'utente ha visto la lista, selezionato 101,9 MHz e confermato audio e
UI reattiva, poi Stop FM riuscito. Lo stop dell'app dopo FM e RC0 in circa
2 s, con `UI_AUDIO_WORKER_CLEANUP confirmed=1` e shutdown UI 1339 ms.
Al successivo start app, `STATION_CACHE_LOAD` ha letto 62 voci/generazione 1
senza auto scan o autoplay. La conferma visiva della lista dopo reload e
il POR fisico restano da acquisire. Nessun nome RDS valido e stato osservato
nel log: il fallback a frequenza funziona, l'apprendimento dei nomi resta
un gate aperto.
Un secondo rescan e stato interrotto con `radio4g-app stop` mentre aveva
32 candidati: `FM_SCAN_CLEANUP safe=1 complete=0 cancelled=1 failed=0`,
stop RC0 in circa 1 s, cleanup audio confermato e p10 RO. Al nuovo start
la generazione 1 con 62 voci e ancora valida, senza autoplay. La Diagnostica
non offre un pulsante Stop per la scansione: la cancellazione live qui e
stata esercitata dallo shutdown dell'app, non dal touch.
Il probe RDS `r07-rds-poll-diag-20261028-01` ha passato R07 e l'ELF
`f5ba82dd8cf7bc9586a9992fc0aea75ae98cdaf7b2cde4ea83fd97900562f46f`
e stato installato app-only, con cache FM invariata. Su 101,9 MHz il
polling RDS iniziava dopo che la query opzionale di ricezione aveva gia
portato UART a timeout/`failed=1`; audio e Stop restavano corretti e
lo stop app RC0 in circa 2 s. Il successivo ELF
`683b148473dd2a0e30cee6bf4fcf03f8fdeef009b6b9e5e934f86e2a6c3cc014`
ha passato R07 e dato precedenza al polling RDS; installato app-only con
`f5ba82dd...` in `previous`, ha riletto 62 voci senza autoplay. Su 101,9
e 87,6 MHz il T4B ha rifiutato ripetutamente il comando PS (stage 3,
`status=3` NAK), pur con audio e Stop FM confermati. Nessun nome e stato
associato alla cache. Dopo la prima finestra RDS, la query opzionale 0x15
e ancora andata in timeout e ha impedito ulteriori retry. La sorgente ora
sospende la query FM 0x15; il suo gate R07 e la prova live restano aperti.
Il primo gate di questa sospensione e rimasto `OPEN` solo per
`source-stable` dopo modifiche documentali durante il run. La ripetizione
`r07-rds-retry-safe-20261028-02` e **PASS**, 84/84 host, R06, ARM/QEMU,
sanitizer e due ELF identici SHA-256
`f3bad9e78e5a90c6aff6e81300a14f9985142f48da2446b5931edfbf0b119c84`.
Trasferimento COM8 460800 verificato e app-only update RC0; `current` punta
al nuovo ELF, `previous` a `683b1484...`, p10 RO. Start RC0, cache FM
valida riletta come generazione 2/64 voci e `UI_READY` senza autoplay,
`tainted=0`. Il passaggio da generazione 1/62 a 2/64 e avvenuto prima
di questo update; attribuzione e prova visiva del rescan non registrate.
La prova prolungata su 101,9 MHz e riuscita: audio, UI e Stop confermati
dall'utente; nove tentativi PS NAK, UART sempre `failed=0`, nessun timeout
della query opzionale e nessun nome valido. Stop app RC0 in circa 2 s,
`UI_AUDIO_WORKER_CLEANUP confirmed=1`, shutdown UI 1230 ms. Nuovo start
RC0 con cache generazione 2/64, Home senza autoplay, p10 RO e `tainted=0`.
Il fix di robustezza UART e validato live; nomi RDS restano un gate aperto
per NAK PS del T4B sulle frequenze provate.

### Candidato app-only Prototype 1 del 28 ottobre, solo offline

Questa revisione non cambia lo stato installato `f3bad9e7...`, il boot R07
o il rollback scroll7. Nessuna connessione alla radio in questa sessione;
Home accesa e mount RO sono l'ultima osservazione precedente, da riconfermare.
Hardware, kernel, initramfs, DTB, bootloader e golden audio restano invariati.

Riesame e correzioni circoscritte:

- FM: Stop annulla anche il refresh accodato e impedisce la ripartenza dopo
  cancel; la Diagnostica offre "Interrompi scansione FM" in entrambi i rami
  (servizio ora presente/assente). Il test runtime falliva prima della
  correzione. Cache completa precedente conservata e nessun commit parziale.
- Avvio scanner: `pthread_create` fallito non ha acquisito tuner/GPIO e deve
  lasciare `released=true`; fault iniettato nel test PTY anche ARM/QEMU.
- RDS: un'osservazione invalida interrompe i due campioni di conferma del
  nome. Test riproduceva il falso accoppiamento attraverso Stop/perdita RDS.
  Nessun nome inventato; PI/PS same-tune e fallback frequenza invariati.
- Shutdown: `UI_SHUTDOWN_PROGRESS` riporta le fasi concluse subito e quelle
  pendenti ogni 5 s su stderr; i marker finali restano subordinati al cleanup.
  Fasi 0 servizi, 1 audio, 2 rete, 3 Camera, 4 storage, 5 display. Restano
  budget massimi di fault 60/65/150/60/30 s, Camera indipendente: non sono
  tempi normali promessi. I test offline non escludono syscall target bloccate
  e non certificano tutti gli shutdown live entro l'obiettivo di 30 s.
- Gestore app: il launcher installato aspetta fino a 360 s il lock anche
  dopo uscita fallita del figlio. Corretto `persistent/app.sh`: se il processo
  non e piu l'ELF atteso, concede circa 2 s alla ricevuta del parent, poi
  restituisce errore mantenendo lock e divieto di update. Il test falliva
  per timeout prima del fix; 13 test del gestore passati, inclusa ricevuta
  positiva ritardata. Il bundle include il gestore come **strumento RAM**:
  usarlo da `/tmp` per stop/update/start nel collaudo autorizzato, senza
  sostituire `/usr/bin/radio4g-app` o initramfs. Il gestore installato resta
  invariato e conserva il limite di sei minuti se usato direttamente su fault.

| Funzione | Riesame e copertura offline richiesta al gate | Prova discriminante sulla nuova radio |
| --- | --- | --- |
| FM/RDS | Runtime Stop/rescan, runner cache, PTY UART/cancel/ACK tardivo, RDS valido/invalido e UI touch nei due rami | Scan completa e Cancel touch, cache 2/64 preservata su cancel, selezione dopo refresh; PI/PS coerenti prima di attribuire nomi |
| DAB | [Enumerazione doppia, identita, cache, scan confermata e Play verificato](dab.md#enumerazione-e-identita-r07-candidato-offline-del-29-ottobre); fixture host/ARM, cancel e UI | DB corrente e formato vendor, RF, audio/Stop e ritorno FM; zero servizi non prova difetto app |
| Web | Decoder/HTTP locale, cambi CD/Web e SD/Web, Stop e errori | Ora valida, HTTP/HTTPS/HLS, perdita rete, Stop; speaker e BT nelle route previste |
| Wi-Fi | Runner/rete e persistenza credenziali, fault transazionali | WPA2, IP/DNS/HTTP, AP assente/reconnect, NTP, coesistenza BT; password mai nei log |
| Bluetooth | Polling e snapshot UI gia presenti, alias/nome e D-Bus privato; nessuna nuova route | Impostazioni aggiornate senza riapertura, pairing/reconnect/perdita, Web/CD su Beats; FM/DAB verso BT non qualificati |
| CD | Eject gia usa `open_drive` dopo TOC fallita; test adapter e CD/Web/CD | TOC, tracce, disco assente, Espelli dopo errore, Stop/cambio/BT |
| microSD | Preferenze gia ammettono `music_tab<=4`; decoder e SD/Web/SD, RO/cancel | WAV/MP3, seek/rimozione; identificare bytes/formato dell'item zero-frame prima di correggere decoder |
| Camera/galleria | Servizio, archivio, identita p4, cancel e fault commit | Preview/scatto/Stop/rientro, SHA e galleria; Runtime PM/CSI resta limite Linux da misurare |
| Microfono | Servizio, WAV/sidecar, archivio, lease e cancel | Voce e playback dopo FM/DAB, bias, SHA e rilettura; separare cattura da commit |
| Browser | ABI v2, pagina lenta con sonde JS sospese gia presenti, Chromium host, crash/reaping e Web | Pagina locale, Back/riapertura, clip locale, poi YouTube; ProtocolError non prova OOM |
| Controlli | Simulatore 1024x600, input/volume/mute/standby/wake, Stop prioritario | Touch/encoder, focus diverso da ascolto, wake senza autoplay, pressione lunga senza azione breve |
| Persistenza | Cache/preferenze, identita, rename/sync/RO, lock incerto, manager e rollback offline | Commit/RO, stop/start, poi POR e rollback solo in sessione esplicitamente autorizzata |
| Shutdown | Runner/fault servizi-audio-rete-Camera-storage-display, matrice sorgenti e reaping | Da ogni riga sopra: Stop sorgente, cambio, standby, app stop, UI shutdown e halt distinti; tempi per fase e totale |

**Chiusura offline del 29 ottobre: PASS.** Gate `r07-prototype1-dab-20261029-01` sotto
`$RADIONOVELLI_BUILD_ROOT/firmware/ui-prototype/`. `report.json` e l'autorita
per PASS/OPEN; il packager `r07/package-app-update.py` accetta soltanto PASS,
due build ARM identiche e sorgenti app ancora uguali. Consegna ELF UI,
gestore RAM, manifesto, README e hash. Il tentativo `-01` e stato interrotto
per correggere l'attesa del launcher e non e un gate PASS. I payload completi generati dal gate restano prove
offline: presumono scroll7 come predecessore e non vanno attivati su R07.
Il gate intermedio `r07-prototype1-corrective-20261028-02` era PASS prima
dell'estensione DAB e non qualifica questo sorgente. Il candidato completa
il percorso app DAB; la qualifica live integrata Prototype 1 resta aperta.

Risultati finali: 85/85 host, 61 risultati R06 senza failure, sei contratti
ARM/QEMU (inclusi scanner e identita DAB), ASan/UBSan, confini architetturali,
Chromium host, audit scritture, 16/16 bundle, 15/15 release manager e 13/13
gestore app. Due build ARM identiche per UI/Camera/Microfono/recover e due
payload identici. `source-stable` PASS; revisione base
`bb6ce5d71ba57ee58ce7a566b6d092bc040c8c51` con modifiche archiviate.

| Artefatto | SHA-256 |
| --- | --- |
| ELF UI candidato, 4331920 byte | `d7e47784b0c2234c7763e105a22523deebb06dd6e74f01697184c36030a6f338` |
| `app-update.tar.gz` | `7552b26be21467a47c40a4810cb311907fe4e6f6a02d1b36699033c7d1a5987d` |
| Gestore app RAM | `f9eb1392d9223c1960d4df14755597b608a25b309a9b488da020691072fc810c` |
| Snapshot sorgenti gate | `ccb5abefce524f315edb3d19fe115dd4c6f10647aacc6ceb20b0703080a21563` |
| Report R07 PASS | `d180494fd8d05906f9ac7ee07d1537e1c9aa41164a29364dcff656acddead665` |
| Payload completo, solo test offline | `5c89a67dff7a14defec667ba825da95de39050611a652b1eea1a3098821f625a` |

Consegna verificata anche in
`firmware/ui-prototype/r07-prototype1-dab-20261029-01-delivery/`: archivio
app-only, manifesto, report R07/R06, snapshot sorgenti e checksum. Verificati
inventario TAR, hash interni, ELF ARM identico alle due build e sintassi del
gestore LF. Nessun file di sistema nel TAR app-only. I risultati aggiunti
qui dopo il gate sono documentazione: i sorgenti app restano quelli verificati.

Sequenza live, da autorizzare separatamente:

1. Rileggere stato reale/processi, CID, UUID e geometria corrente p10 2 GiB /
   p4 3616 MiB (non la tabella storica del 15 ottobre), boot R07, hash current
   `f3bad9e78e5a90c6aff6e81300a14f9985142f48da2446b5931edfbf0b119c84`,
   previous `683b1484...`, spazio, mount RO, `tainted=0` e recupero RAM
   indipendente da p10. Conservare scroll7 e dati; p6 non e il vecchio rescue.
2. Solo dopo preflight concorde, trasferire ELF app in RAM a 460800, confrontare
   hash/API/identita e usare il gestore RAM verificato incluso nel bundle.
   Nessun trio di sistema
   in questo aggiornamento; per eventuali trasferimenti di recupero usare
   115200 per kernel/initramfs/DTB. Nessun flash/saveenv/ClearDB implicito.
3. Home silenziosa, cache FM, Stop da Home; poi scansione, Cancel touch e nuova
   selezione. Provare Stop durante startup e dopo audio e registrare i tempi.
4. Wi-Fi/ora/Web e BT, CD e SD; dopo ciascuno Stop, cambio e app stop con
   cleanup. Poi Camera/Microfono e Browser, includendo errore/cancel e writer
   pendente. Un rilascio incerto interrompe le nuove attivazioni e richiede
   diagnosi; non chiamare successo la sola uscita del processo.
5. DAB: Rileggi servizi, verificare totale/metadati e cache. Se zero, scan RF
   solo dopo conferma e con riferimento RF. Con servizi verificati, selezione,
   audio, mute/Stop, DAB->FM e shutdown durante enum/scan/Play. Nessun ClearDB.
6. UI shutdown/halt, POR e rollback sono prove distinte successive. Per ogni
   stato registrare ACK, worker/figli raccolti, lease, GPIO audio/tuner,
   commit, p4/p10 RO o smontate, taint e ricevuta finale. Non eseguire un POR
   per nascondere un cleanup incerto. Obiettivo sano app stop <=30 s.

### R07: revisione architetturale e candidata, chiusa solo offline

Al gate offline scroll7 era installata; consolidamento9 resta il riferimento
storico offline. R07 non aggiungeva funzioni o prove live a quel gate. La revisione segue i percorsi
effettivi, oltre alla scansione statica degli include:

| Ingresso | Coordinamento e contratti | Adattatore o worker |
| --- | --- | --- |
| Home, FM, DAB, CD, Web, microSD | `ui/view.c` emette intenzioni; `application/runtime.c`, `core/player.c` e `core/resources.c` governano generation e lease | `platform/linux_main.c` compone scanner, audio, cataloghi, rete e storage; `platform/simulator.c` compone mock e gli stessi contratti UI |
| Camera | Vista pubblica richiesta e snapshot; runtime/arbitro autorizzano cattura e archivio | `platform/capture_runner.c`, `camera/client.c`, servizio e archivio p4 |
| Microfono | Vista pubblica richiesta e snapshot; runtime/arbitro autorizzano registrazione e archivio | `platform/capture_runner.c`, `microphone/service.c`, WAV e sidecar p4 |
| Browser | `browser/view.c` gestisce frame LVGL e generazioni; `application/browser_port.c` inoltra richieste e snapshot | `platform/browser_session.c` supervisiona client, pipe/Chromium e buffer fino al reaping |
| Preferenze, cache e release | Esiti distinguono accettazione, commit, rilascio e incertezza | Writer p10, archivi p4, manager host e script reali stage/switch/rollback |

La vista usa ora `core/media_snapshots.h` per CD/SD e stato uscita audio,
e `services/sd_catalog_snapshot.h` per pagine copiate senza esposizione del
mutex del catalogo. Le strutture pthread dei runner app/audio e Bluetooth
sono in `platform/`; il target CMake `radio_application` contiene solo
coordinamento e contratti. `r01/check-boundaries.py` segue le dipendenze
transitive degli header core/application/UI e controlla il target CMake.
Questo controllo impedisce ricadute, ma non dimostra da solo che una callback
non blocchi: il percorso dinamico Browser, le snapshot try CD/SD e la sequenza
di shutdown sono riesaminati con i contratti R04/R06.

Il teardown della vista non effettua piu il join Browser. Il worker servizi
supervisionato ne tenta il reaping dopo la quiescenza della vista; se la
sessione resta posseduta, il cleanup del display e l'arresto risultano
incerti e i buffer non sono liberati prematuramente. Il simulatore distrugge
la sessione dopo il suo ciclo UI. L'ingresso `r07/verify.py` conserva hash,
snapshot e risultati in una directory nuova fuori Git e lascia il gate
`OPEN` per qualsiasi passo fallito o mancante.

**Gate R07 superato solo offline il 23 ottobre 2026.** Report e log in
`$RADIONOVELLI_BUILD_ROOT/firmware/ui-prototype/r07-gate-20261023-03/`.
Revisione Git `cc46b3a6a9588ccf4e0bd6eb8e9053de91757112`, working tree
modificato: lo snapshot esatto e `sources.tar.gz` SHA-256
`2e5b327f29aeec2cc88a962dfa872ecab3a9377728ad6c2606f28a477ed946b2`;
`source-hashes.json` elenca i file e il controllo finale conferma sorgenti
stabili durante il gate. I due report precedenti restano conservati:
`r07-gate-20261023-01` ha individuato l'include Linux mancante dopo la
separazione SD; `r07-gate-20261023-02` ha individuato il percorso `strace`
errato. Nessuno dei due e contato come pass.

| Evidenza offline R07 | Esito |
| --- | --- |
| Confini e suite host | Header transitivi e viste passati; 84/84 CTest, inclusi Stop, eventi obsoleti, worker trattenuti, cleanup incerto, commit fallito e recupero |
| Transazioni | Manager 15/15; script reali stage, activate, rollback e fault 16/16 su fixture isolate |
| R06 completo | 56 risultati senza failure, matrice FM/DAB/CD/Web/SD/Camera/Microfono/Browser, 37 contratti nei budget, tre campioni simulatore 1024x600 con zero scritture dirette, Chromium locale e audit figli Camera/Microfono/Web/Browser senza superamenti |
| ARM/QEMU e sanitizer | Quattro contratti ARM/QEMU superati; ASan/UBSan su coordinatore, matrice sorgenti e UART compatibili passati; TSan non fornisce evidenza in WSL per il mapping gia documentato |
| Packaging | Due build ARM indipendenti: UI, Camera, Microfono e `radio4g-recover` byte-identici; due payload byte-identici; verificati manifesto v2, componenti, ABI Browser v2, runtime esterno e rollback scroll7/ponte |

La revisione di callback e snapshot della vista non trova chiamate dirette a
I/O, storage o join; le copie CD/SD usano tentativi non bloccanti e il Browser
pubblica snapshot fuori dalle proprie chiamate al figlio. Le prove di Stop
ripetuti, generation tardive, avvii parziali e fault transazionali non lasciano
un difetto critico noto di ownership, corruzione dati o falsa conferma di
cleanup irrisolto nel perimetro offline. Restano distinti avvio accettato,
completamento del worker, commit durevole e rilascio delle risorse: un timeout
mantiene l'esito incerto. La scansione statica e i budget host non certificano
ioctl trattenute sul target o durabilita eMMC.
I contratti del simulatore 1024x600 verificano Home silenziosa, focus separato
dall'ascolto, Stop prioritario, standby e wake senza autoplay; l'esito resta
solo UI host, non una conferma su display, touch o audio della radio.

Candidata offline `p4-3f959fb2970a4564`: `payload.tar.gz` SHA-256
`548ef094a4d7e83634e9bc894aaacd3d8dda3d92b667ea720e68b632287aa336`,
UI ARM SHA-256 `5135fbbaaccc9e7df1a0e705a0860fcb3d4a26caf9ea472e270e7c76befa297a`.
Il manifesto v2 fissa CID, UUID p4/p10 e layout 2 GiB, punta al runtime
esterno SHA-256 `7687a1f2906e2cd5d638703323d70b24db733d302b8ebb6a5a511d5bbf5d9f56`
e conserva scroll7 `p4-e26bcf787feff28d` come rollback immediato e ponte
`p4-497eb99b5e6c3249` come recupero compatibile. Stato del payload
`OFFLINE_DIAGNOSTIC`, `live_validated=false`: nessuna nuova prova su radio,
nessuna misura di prestazioni target o durabilita eMMC. La v15 originale non
e considerata rollback compatibile sulla geometria corrente.

**Piano live minimo, non eseguito:** prima di ogni prova, cattura seriale gia
attiva e preflight RO di CID, UUID, geometria p10/p4, spazio, hash di scroll7,
ponte, runtime, boot U-Boot precedente, stato audio e `tainted=0`. Confermare
rescue RAM indipendente da p10 e la procedura di rollback scroll7/ponte; nessun
`saveenv`, ClearDB automatico o modifica p6. La prima discriminante e una
diagnostica RAM di ioctl/worker trattenuto con cleanup e risorse osservate,
senza eMMC montata. Solo in una successiva transazione esplicitamente
autorizzata, staging con identita/lock/spazio/hash verificati, commit e sync,
ritorno RO e rollback manuale; usare una cattura seriale per ogni POR
concordato. I test funzionali minimi separano ripetibilita Camera e p4 dopo
POR, bias Microfono dopo FM/DAB, identita DAB senza ClearDB, lista/cache FM
dopo POR, file microSD fallito e `ProtocolError` Browser/YouTube con clip
controllata. Ogni esito di servizio, ascolto confermato dall'utente e
durabilita dopo POR va registrato separatamente nella matrice.

### R06: transizioni e diagnostica, completata solo offline

Il test UART con pseudo-terminale esercita trasporto e parser reali per
frammentazione, NAK, cancel dopo invio, ACK tardivo, riapertura e perdita del peer.
Un secondo banco usa scanner, player, UART e parser reali: il peer ritarda
l'ACK della ricerca fino a dopo cancel, poi il player attraversa FMâ†’DAB con
identita DAB sintetica esplicita e osserva Stop, power off e rilascio del lease.
Passa su host e sotto ARM/QEMU; preserva le attese reali del tuner.
Il mock FM/DAB integrato applica la stessa invalidazione dopo cancel. La
matrice player/arbitro ripete 360 cambi fra sei sorgenti con seed 606 e
controlla Stop e lease finali. Una sequenza del runtime attraversa le sei
sorgenti insieme a Scanner, Camera e Microfono, inclusi DAB legacy bloccato,
cleanup incerto Camera, sblocco confermato e Stop ripetuti; resta una prova
del coordinatore/arbitro, non dei trasporti reali combinati.

Il coordinatore e l'arbitro accettano un sink diagnostico opzionale, non
attivato nel normale avvio. Registra solo tempo monotono, servizio, fase,
esito, ID/token e generation;
1.024 eventi massimi e contatore dei persi. L'esportazione e esplicita fuori
dal thread UI e non raccoglie URL, credenziali o contenuti. I test distinguono
gli eventi tardivi da quelli applicati. I contratti remoti appartengono a
S01/S03. La matrice corrente distingue i livelli realmente esercitati:

| Funzione | Contratti offline esercitati | Limite delle prove |
| --- | --- | --- |
| FM | UART, scanner, player e audio su PTY nello stesso cambio FMâ†’DAB | Nessuna nuova prova hardware |
| DAB | Catalogo, guard legacy e player con UART/DB sintetici nello stesso cambio FMâ†’DAB | La fixture non abilita DAB legacy |
| CD | Worker audio con TOC/eject/fault, comandi del simulatore, cambio CDâ†’Webâ†’CD con worker e decoder Web reali su HTTP locale nello stesso player | Hardware CD e rete della radio non combinati live |
| Web | Stream locale con stallo/perdita e Stop in diverse fasi, decoder/audio, runner rete; cambi CDâ†’Webâ†’CD e SDâ†’Webâ†’SD su HTTP locale nello stesso player; scritture temporanee del runner tracciate | Server HTTP sintetico, rete target non qualificata |
| microSD | Storage/audio con rimozione/reinserimento e cambio SDâ†’Webâ†’SD con worker e decoder Web reali su HTTP locale; nello stesso ciclo passa a Microfono, Camera e Browser con lease condivisi | Media sintetici, nessuna prova di durabilita p4 |
| Camera | Servizio, client, anteprima e archivio; acquisizione sintetica e chiusura finale dopo SD/Web/Microfono nello stesso ciclo; scritture dei worker tracciate | Fault di commit e perdita del processo provati separatamente dal ciclo integrato |
| Microfono | Servizio, archivio e simulatore; registrazione sintetica fra SD/Web e Camera nello stesso ciclo con lease condiviso; scritture tracciate | Fault/restart e reaping provati separatamente dal ciclo integrato |
| Browser | Sessione, bridge e Chromium host per crash/riapertura/frame lento; Browserâ†’Webâ†’Browser con client Chromium, audio/FIFO e trasporto Web reali nello stesso ciclo SD/Web/Microfono/Camera; profilo temporaneo tracciato | Chromium host, non prestazioni ARM/hardware |

La matrice operativa del gate distingue i contratti di modello dai percorsi
reali: `source-matrix-contract` copre i 360 cambi direzionali al livello
player/arbitro; `sd-audio-contract` unisce SD, HTTP/Web, Microfono, Camera e,
con Chromium host, Browser nello stesso processo host di prova che compone
player, arbitro e adattatori di produzione. La UI e verificata dal simulatore
separatamente; non e una qualifica del binario target. Le altre famiglie
usano i propri adattatori reali nei contratti indicati.

| Funzione | Avvio e cambio | Cancel/Stop | Errore | Shutdown/rilascio |
| --- | --- | --- | --- | --- |
| FM | Scanner/player UART su PTY, FMâ†’DAB | Cancel durante ricerca, ACK tardivo | NAK, timeout e peer perso | Stop tuner/audio e UART riaperta |
| DAB | Identita sintetica verificata dopo FM; legacy bloccato | Stop e generation obsoleta | Guard legacy e NAK/disconnessione | Lease tuner/audio rilasciati |
| CD | TOC/audio, CDâ†’Webâ†’CD su HTTP locale | Stop ed eject | Errore lettura e TOC assente | Worker, PCM e speaker rilasciati |
| Web | HTTP locale e cambi da CD/SD/Browser | Stop in apertura, buffer e ascolto | 404, troncamento, stallo e perdita | Decoder, PCM e figli reaped |
| microSD | Audio/storage, SDâ†’Webâ†’SD e ciclo con acquisizione/Browser | Stop, pausa e rimozione | File corrotto, card rimossa e generation vecchia | Worker, PCM e lease storage rilasciati |
| Camera | Client/servizio reale dopo SD/Web/Microfono | Cancel cattura e stop anteprima | Perdita servizio, commit/rilascio incerto nei contratti R05 | Finish sicuro, thread client e processo figlio reaped |
| Microfono | Registrazione reale tra SD/Web e Camera | Cancel registrazione | Rename/sync, archivio corrotto e cleanup incerto | Worker reaped e lease rilasciato o trattenuto |
| Browser | Chromium host e Browserâ†’Webâ†’Browser nello stesso ciclo | Back/Stop e chiusura | Crash, frame lento e riapertura | FIFO/audio, frame e processi reaped |

Il simulatore SDL 1024x600 misura il lavoro di LVGL/input/runtime/refresh in
una sequenza con Stop, standby/wake e FM/Web/Browser. Dieci ripetizioni WSL
registrano 374-398 passi ciascuna: p99 15,221-20,037 ms, massimo 38,160 ms,
CPU 253-335 ms, RSS di picco 10.676-10.808 KiB e zero `write_bytes` diretti
del processo. La verifica finale controlla anche zero `write_bytes` per
l'intero ciclo del processo, inclusi avvio e cleanup. Le soglie versionate in
`r06/budgets.json` valgono per questo
simulatore host e non includono scritture dei servizi figli, CD/SD reali,
Chromium o la radio. I figli hanno un audit e budget separati; l'orchestratore
li controlla separatamente dai limiti
dell'harness.

I 37 test host selezionati sono passati nell'orchestratore R06, insieme a tre
prove Chromium su pagine locali e al simulatore Browser con Chromium host
(due aperture/Back, crash, rilascio audio e cleanup), piu quattro contratti
ARM/QEMU. La suite host completa ha passato
84/84 in 162 s con due test concorrenti (un giro precedente seriale: 268 s).
Un giro precedente ha rivelato una race nella
fixture Microfono fra snapshot `busy=false` e thread joinable: l'attesa del
riavvio e stata resa esplicita e il contratto e passato 20 volte consecutive.
Le misure host dell'orchestratore includono il processo CTest: somma 239,210 s,
picco 25.856 KiB RSS e 18.904 blocchi di output filesystem per test, entro i
limiti. Due build ARM e due payload sono byte-identici; il verificatore triage8
conferma il bundle. I limiti
`r06/budgets.json` sono budget dell'harness, non dell'app. I contratti ARM/QEMU
di UART, scanner/player FMâ†’DAB, coordinatore e 360 cambi sorgente passano, ma non misurano
il target fisico. L'output filesystem di `/usr/bin/time` include log e fixture,
non e il conteggio delle sole scritture persistenti. Latenza e scritture del
simulatore sono misurate. Due tracce per servizio attribuiscono 3.814.776 byte
alla galleria Camera e 9.602.667 byte al processo di prova Microfono, che
incorpora anche gli attori della fixture; due tracce Chromium attribuiscono
1.972.326 e 2.009.209 byte al profilo temporaneo. Due tracce del runner Web
attribuiscono 2.266.800 byte a dodici bundle CA pubblici estratti in `/tmp`
e rimossi dopo l'uso. Il ciclo integrato traccia inoltre 188.900 byte del
bundle CA, 1.920.500 byte nell'archivio Microfono sintetico, 1.271.592 byte
nella galleria Camera e 2.150.794 byte nel profilo Chromium temporaneo.
Le fixture vengono rimosse. Nessuna delle tracce osserva scritture in `/persist`;
i budget e le eccezioni per lock/stato
temporaneo sono versionati. Questi conteggi non provano durabilita p4.
I limiti nella terza colonna non equivalgono a una qualifica target. Nessuna
nuova release candidata o prova hardware deriva da R06.
ASan/UBSan passano sui contratti UART e coordinatore compatibili. TSan in
questa WSL si arresta prima dei test con `unexpected memory mapping`, anche
senza PIE: e un limite dello strumento, non un esito positivo sui thread.

### R05: persistenza e release, chiusa solo offline

Le transazioni p10 verificano CID, geometria, UUID, layout, mount RO e una
riserva minima prima del remount. Dopo la pubblicazione, `syncfs` e il ritorno
RO sono esiti separati: un errore conserva il lock fra processi sino all'uscita
e non conferma il writer. Anche p4 conserva il lock se il ritorno RO resta
incerto. I temporanei di un'operazione incompleta restano disponibili per
ispezione esplicita; nessun recupero automatico li promuove o elimina.

I record U27 espongono l'esito della lettura e segnalano il fallback delle
preferenze alla copia precedente. Versioni future o file estranei non sono
riscritti; `wifi.v2` corrotto richiede intervento esplicito. Il release manager
resta host-only: i test del manifesto v2 rifiutano predecessore errato o
formati dati incompatibili con aggiornamento e rollback. Il packager triage8
emette il manifesto v2 dai componenti reali e include i binari Camera e
Microfono ricompilati e `radio4g-recover`. Quest'ultimo scarta solo un
temporaneo nominato dall'operatore dopo i controlli p10/p4 di identita e lock;
nessun residuo viene modificato al boot. Gli script di staging e switch
conservano il launcher e le verifiche esistenti; fissano anche il digest del
manifesto v2 e rifiutano un descrittore alterato prima del remount. Stage,
switch e launcher sono renderizzati da template espliciti: il launcher
risultante ha gli stessi byte della versione con sostituzione testuale.
Suite host 81/81, manager 15/15, script reali 16/16, ARM/QEMU e doppia
build/payload identici sono verificati offline. Nessuna nuova evidenza live,
durabilita eMMC qualificata o candidata installabile.

### R03: coordinamento e UI, chiusa solo offline

`application/coordinator.[ch]` conserva ID/generation, code limitate,
Stop/Cancel prioritari, eventi tardivi e snapshot per valore. Il runtime
Linux/simulatore inoltra le intenzioni di player, controlli, CD/microSD,
scanner, Bluetooth, rete, Browser, Ora e catture. I lease R02 restano
l'autorita: scanner e player FM/DAB condividono `RESOURCE_TUNER`; un rilascio
incerto blocca un nuovo avvio e lo scanner non riparte mentre il player
attende il tuner. Stop attende il rilascio osservato; Eject CD segue Stop.
Home resta silenziosa e wake consuma il primo gesto senza autoplay.

`platform/shutdown_runner.[ch]` governa l'ordine servizi -> audio -> rete ->
Camera -> storage -> display fuori dal loop LVGL. Un errore non impedisce il
cleanup delle fasi indipendenti, ma invalida la conferma finale. Il marker
richiede ogni report positivo, player fermo e tutti i lease R02 liberi.
I runner Camera/Microfono gestiscono le intenzioni degli archivi p4: un ACK
Camera pubblica prima lo snapshot copiato; per `CAM_DELETE` l'ACK RPC non
prova il commit. Il lease resta attivo durante `CAM_SAVE`; errore, blocco o
cleanup incerto lo lasciano incerto. I writer preferenze/cache FM marcano
incerto un avvio o join fallito. Lo snapshot microSD nel gate Linux usa
`trylock`; CD/microSD nelle viste espongono solo porte di intenzione e
snapshot. Browser mantiene i byte del frame fino al refresh/invalida cache
LVGL. Rete e Camera pubblicano snapshot copiati; la vista Camera possiede
pixel stabili sul thread LVGL.

Verifiche offline: 74/74 CTest host; build ARM statica con CID e UUID della
nuova radio; contratti runtime, runner FM, preferenze/cache e ordine di
shutdown su ARM/QEMU; confini di include/link transitivi; 50 schermate BMP
1024x600, incluse Home, arresto e rilascio incerto. Test deterministici
coprono ACK anticipato Camera, completamento o chiusura durante delete, refresh
Microfono, Stop ripetuti, worker trattenuti, errori di cleanup e feedback
persistenza. La revisione delle chiamate residue trova nel loop interattivo
richieste a worker, letture di snapshot o operazioni LVGL; join e I/O
hardware/storage avvengono fuori dal loop. La durata di Camera/Browser e
vincolata alla copia/ACK e al refresh del consumatore.

R03 e chiusa **solo come contratto offline**. Nessuna nuova misura sulla
radio, nessuna prova R03 con Chromium reale e nessuna release prodotta.
R04 ha chiuso i contratti offline di deadline e ownership; ioctl kernel e
cleanup fisico restano nei gate hardware separati, come p4/POR e integrazione.

### R04: lifecycle e arresto, chiusa solo offline

`application/lifecycle.[ch]` conserva ID/generation, fase, deadline monotona,
errore, reaping, conferma del rilascio e conferma del commit. Esiti incerti
possono coesistere; un timeout non libera il lease R02 e un evento obsoleto non
modifica l'operazione corrente. `shutdown_runner` ammette fasi pendenti e
continua le pulizie indipendenti; storage non parte dopo un rilascio incerto di
servizi/audio/rete/Camera. Display richiede servizi, audio, rete e Camera risolti.

I join dei runner applicativi, audio, rete, Camera, Microfono, Browser, CD,
microSD, Wi-Fi e writer p10 hanno ora un limite di supervisione. Dopo timeout
non distruggono il contesto del worker; il vecchio detach CD e rimosso. Il
reaper comune dei figli Wi-Fi e BlueALSA conserva il PID finche `waitpid`
conferma l'uscita. Lo shutdown non riapre tutte le acquisizioni: il commit
finale preferenze puo acquisire p10 solo con arbiter sospeso e altri lease
liberi. Il ritorno `false` di una fase legacy e trattato conservativamente
come rilascio incerto; non emette `UI_SHUTDOWN_REQUEST cleanup=confirmed`.

La fase rete Linux separa la chiusura di runner e cellulare in un worker. Anche
le chiusure degli adattatori servizi/audio, la quiescenza Camera e il commit
storage sono osservati da worker. Il preambolo Stop/snapshot Browser e il
polling player sono in worker dedicati, osservati senza join bloccante sul
thread UI. Il teardown LVGL Browser resta sul thread UI dopo il reaping;
retire/reset della sessione avvengono nel worker servizi. Il worker audio chiude
scanner, Microfono, async audio, microSD e CD; il thread principale osserva
scanner, archivi Microfono e lease SD solo dopo il reaping. Il worker Camera
quiesce il client e il thread principale osserva l'archivio dopo il reaping. Camera
puo terminare mentre l'adattatore audio o servizi attende. Dopo la deadline
(60 s servizi/Camera, 65 s audio, 150 s rete, 30 s storage) l'esito resta incerto;
rete dipende da servizi e audio; storage attende servizi, audio, rete e Camera;
display attende anche storage. Il processo
esce con `_Exit` senza svolgere unwind dei contesti ancora usati da worker
interni. L'attesa inizia quando la fase diventa eseguibile, secondo
CLOCK_MONOTONIC. `_Exit` non prova il cleanup fisico.

| Fase Linux | Budget supervisore | Conferma richiesta e limite |
| --- | ---: | --- |
| Servizi | 60 s | Stop e snapshot Browser raccolti, Browser inattivo, retire/reset, worker luminosita/ora/Bluetooth raccolti e chiusura controlli senza errore. |
| Audio | 65 s | Player quiescente, scanner e Microfono osservati dopo reaping, adattatori audio raccolti e lease SD confermato; ioctl dello scanner non interrompibili. |
| Rete | 150 s | Runner e cellulare raccolti prima del lease rete; syscall Wi-Fi/LTE non certificate dal timeout. |
| Camera | 60 s | Client quiescente e archivio osservato dopo reaping; RPC/kernel possono bloccare. |
| Storage | 30 s | Writer raccolti e commit preferenze/cache osservato; timeout o commit dubbio bloccano la conferma. |
| Display | Nessuna attesa promessa | Distruzione solo dopo servizi, audio, rete, Camera e storage risolti; esiti di vista/Browser, Camera, touch, `munmap` e `close` controllati. Il ripristino dei pixel non ha conferma fisica. |

Limiti: le deadline limitano l'attesa del supervisore, non interrompono
syscall o join bloccati nei worker. Una fase incerta conserva lease e contesti;
Camera puo proseguire, mentre storage/display non distruggono i buffer e il
marker di successo non appare. `_Exit` termina il processo con i contesti
ancora posseduti. Sono contratti offline, senza qualifica kernel o fisica e
senza cambiamento dello stato live scroll7.

Verifiche R04: 80/80 CTest host, inclusi passi UI trattenuti,
reaping figlio, dipendenze shutdown, gate p10 e regressioni del simulatore;
il test Browser conserva il contesto dopo worker raccolto ma figlio ancora
attivo, anche con Stop ripetuto; i fault di chiusura display/touch negano la
conferma. La fase display non emette il marker quando una chiusura fallisce.
build ARM statica con CID/UUID della nuova unita e contratti lifecycle/shutdown
su QEMU Cortex-A9; il fault servizi/audio e il passo UI trattenuto passano
anche sotto QEMU. Le 12 regressioni transazionali isolate passano. Chromium
host reale 155.0.8059.84, trovato in
`browser-r8-work/host-browser/chrome-headless-shell-linux64/`, ha superato
`browser/test_bridge.py` (EOF/riapertura), `browser/test_chromium.py` e
`browser/test_chromium_crash.py` (SIGKILL, errore CDP, cleanup del gruppo
processi e riapertura). Il simulatore `--browser-test` con lo stesso eseguibile
ha confermato due aperture, Back, crash del worker e rilascio audio. Il fault host successivo
trattiene l'adattatore della fase rete:
Camera prosegue, lease rete incerto, storage/display e marker bloccati. Il
fault audio e servizi trattiene un adattatore: Camera prosegue, buffer e lease
restano posseduti e storage/display/marker non avanzano. Il test scanner
trattenuto mantiene il lease fino al reaping e alla conferma sul thread UI.
Il simulatore conferma Stop touch/encoder, standby, wake senza autoplay e
feedback di arresto incompleto. Il prossimo test discriminante e un ioctl
trattenuto sul target in diagnostica RAM, con cattura seriale di lease,
contesti e stato sicuro. Nessuna release candidata deriva da queste prove.

### R02: proprieta delle risorse, chiusa offline

`core/resources.[ch]` contiene l'arbitro senza dipendenze UI/hardware:
token, generazione, acquisizione atomica, conflitto esplicito, priorita agli
intenti pendenti, Stop e rilascio incerto. Il player e lo scanner lo usano
sia nei percorsi Linux sia nel simulatore; gli adattatori audio Linux non
attendono piu direttamente lo scanner. Camera e Microfono acquisiscono
prima di avvio/acquisizione e rilasciano dopo quiescenza; la consultazione
archivi usa risorsa di lettura distinta dalla scrittura p4. Wi-Fi/LTE
condividono il controllo rete senza assegnarlo ai consumatori Web/Browser/NTP.
Cache e preferenze serializzano i writer p10, mentre indice e playback microSD
coordinano l'accesso conservando il lease del mount nel backend. Standby e
arresto sospendono nuove acquisizioni; il commit finale delle preferenze
avviene dopo la quiescenza dei servizi. I lock tra processi restano attivi.

Il test `resources-contract` copre acquisizione, conflitti, Stop pendente,
token tardivo, cleanup incerto, Camera/Microfono, rete, p4/p10 e risveglio.
Suite host 62/62, build ARM, QEMU Cortex-A9 per arbitro/player, scanner,
cache e preferenze e 12 transazioni isolate del bundle di riferimento
superati. I test offline non dimostrano tempi kernel, cleanup fisico,
durabilita o ascolto sulla radio. R02 non produce bundle e non promuove
funzioni live. Primo test target dopo R07: Stop scanner seguito da FM/CD
con writer attivo, osservando proprietari e latenza UI.

### R01: contratti, confini e baseline offline

R01 prende come sorgenti la candidata consolidamento9 `p4-ddc9b18f10b98f34`;
scroll7 `p4-e26bcf787feff28d` resta installata sulla nuova radio. Lo
snapshot `sources.tar.gz` del bundle consolidamento9 coincide con i sorgenti
eseguibili al controllo iniziale (zero differenze); i nuovi file R01 sono
strumenti, test e documentazione. Le prove sotto sono soltanto offline.

**Mappa attuale.** `ui/` presenta lo stato ed emette intenzioni; `core/`
contiene player, input e modelli; `services/` contiene protocolli T4B,
cataloghi, decoder e mock; `platform/` integra Linux, periferiche e
persistenza. `linux_main.c` compone questi elementi; runtime e runner
governano precedenze, lease e ordine di arresto. `simulator.c` compone la
variante host; Camera, Microfono,
Browser, FFmpeg e servizi di rete usano anche processi separati. La direzione
prevista dopo R01 e UI -> coordinamento applicativo -> dominio/contratti,
con adattatori e servizi come implementazioni dei contratti. La separazione
dei target mancava allora: `radio_core` compilava `platform/time_status.c`
e `core/form.c` includeva `platform/time_status.h`. R03 ha estratto la policy
temporale in `core/`; il controllo ora vieta include e sorgenti di piattaforma
nel dominio e nell'applicazione.

| Modulo | Responsabilita, confine e ciclo effettivo | Copertura/limite |
| --- | --- | --- |
| UI e composizione Linux | `linux_main.c` collega input, runtime, porte e runner; il loop LVGL inoltra intenzioni e legge snapshot. Il runner shutdown ordina servizi, audio, rete, Camera, storage e display fuori dal loop. | Simulator navigation/fault e contratti R03 offline; join/kernel non limitabili (R04). |
| Player e adattatori audio | `player_request` accetta intento, `AUDIO_STARTED` conferma ascolto; request ID scarta eventi vecchi. `stop` puo differire il rilascio: solo `AUDIO_RELEASED` della nuova request o ritorno true conferma; timeout porta `PLAYER_FAULT` con proprieta non risolta. | `player-contract`, `player-async-contract`; release incerta non promossa a successo. Ownership comune fra servizi in R02. |
| Tuner FM/DAB e scanner | Scanner worker possiede T4B/UART fino a `released`; cancel vieta nuovo lavoro e aspetta la transazione gia trasmessa entro deadline. FM/CD attendono rilascio; cache legge p10 senza tuner. DAB legacy TSV consultabile ma Play bloccato. | `fm-scan-cancel`, `cd-audio`, cache, sequenza e UART; NAK DAB live ancora senza causa. |
| CD/Web/microSD/Browser | Worker/processi e player mediano PCM, decoder e output; Stop richiede conferma di cleanup, Browser ha isolamento e bridge separati. | Test CD, Web, SD, Browser; ioctl, sync e crash target restano limiti R04/F06. |
| Camera e Microfono | Client/daemon o helper accettano comando e pubblicano stato; quiescenza aspetta player, scanner e servizio concorrente. Foto/WAV sono transazioni p4 con identita verificata. | Test client, archivio e Microfono; preview ripetuta e bias dopo FM aperti. |
| Rete e storage | Worker Wi-Fi/LTE, writer preferenze, cache e archivi hanno ownership distinta. Commit fallito/incerto blocca retry nella sessione; RO finale e tentato anche se sync fallisce. | Test parser, worker, transazioni e QEMU; fault eMMC e tempi kernel non simulati. |

**Risorse e conflitti.** Scanner, FM e DAB si escludono su tuner/UART; CD
attende scanner prima di aprire PCM. Il player conserva ownership audio fino
alla conferma di rilascio; Camera e Microfono attendono player e scanner e si
escludono tra loro. Browser usa lo stesso gate audio e chiude bridge/FIFO
prima di cedere la sorgente. Rete puo alimentare Web/Browser ma non e un lock
RF. Cache FM, cataloghi e consultazione galleria non acquisiscono il tuner.
Le transazioni p10 (preferenze/cache/release) e p4 (foto/WAV) hanno identita,
spazio e commit distinti; non si presume che un comando accettato significhi
risorsa libera o dato durevole. R02 centralizza proprieta e conflitti; R04 definira
deadline/cleanup, R05 le primitive persistenti.

**Compatibilita.** I profili audio esistenti restano separati: FM/DAB analogico
T4B 2 e speaker raw 16/16; CD S16 44,1 kHz gain 0,25; Web 48 kHz gain 0,5;
microSD 48 kHz gain 0,25; WAV Microfono 48 kHz gain 1. Conversione BT e
limiti buffer sono nella tabella di consolidamento9 qui sotto. Non si deduce
equivalenza acustica. Le API `audio_port_t`, Camera/Microfono e Browser, i
formati U27/Wi-Fi v2/cache/TSV DAB e gli UUID/CID restano quelli correnti:
versione o dati sconosciuti non autorizzano importazione o sovrascrittura.
Il rollback sulla geometria nuova e scroll7/ponte; v15 originale richiede la
geometria precedente. Nuove API, lease e policy appartengono a R02-R05.

**Gate R01.** `tools/prototype-ui/r01/verify.sh` esegue build/test host,
due build ARM, due packaging, verifica bundle e 12 transazioni in una nuova
directory sotto `firmware/`; `check-boundaries.py` confronta lo snapshot e
controlla gli include. Il suo output registra commit, stato Git, toolchain e
hash. I test player, FM/CD, cache e writer esercitano codice reale con confini
simulati. Restano da misurare su target latenza UI, ioctl/sync bloccati e
stabilita Camera/DAB/Browser; nessun test offline promuove queste funzioni.

**Esito del 20 ottobre 2026:** output isolato in
`firmware/ui-prototype/r01-20261020-a/` nel workspace WSL. Commit di partenza
`095305e11c2a7a6ea560673463229cd3403969e4`; stato Git e versioni degli
strumenti sono in `provenance.txt`. 61/61 CTest host superati (60 preesistenti
piu controllo confini R01), 12/12 transazioni, scanner/cache/preferences
ARM-QEMU, verifica bundle/identita/API/shell superate. Due build ARM identiche
alla UI consolidamento9: SHA-256
`e2810039ed1237c98ae341f0632b38d65437fae980103c81cb2de88896d1f345`.
I due payload finali `payload-c/d` sono identici: SHA-256
`1608409e508ae3cff1183d162c3c547314a649a55fa16e2a650fd23c8249a1f0`.
Il runtime Browser locale riutilizzato ha hash
`7687a1f2906e2cd5d638703323d70b24db733d302b8ebb6a5a511d5bbf5d9f56`,
coincidente con il riferimento; lo script ora lo verifica prima della build.
Il payload consolidamento9 precedente ha SHA-256
`4a2ef5a170ad5f479e82de08a9464c90e164b0dda020b0d61929a7790dc270a5`:
il confronto dei membri mostra differenze solo in `sources.tar.gz` e
`SHA256SUMS`. Nel sorgente archiviato cambiano CMake e README, e si aggiungono
i due strumenti R01; nessun binario o altro componente del payload cambia.
I primi `payload-a/b` sono intermedi, precedenti all'aggiunta del controllo
hash runtime allo script; anche essi erano identici tra loro, ma `c/d` sono
il risultato finale. Verifica bundle e 12 transazioni sono state ripetute su `c`.
`check-boundaries.py` passa; lo snapshot originario segnala solo le modifiche
R01 ai file preesistenti. Confidenza alta sulla riproducibilita software,
non sui tempi e guasti del dispositivo. Primo test discriminante dopo R07:
misurare sul target rilascio e latenza UI durante Stop/scanner e writer attivo.

### Consolidamento9 offline

Successore offline del candidato reviewed `p4-cc6bf0e2f9fe8b75`, senza
connessioni alla radio. Baseline installata sempre scroll7
`p4-e26bcf787feff28d`; ultimo stato **documentato, non riconfermato**:
System halted, p4/p10 smontate, audio sicuro, `tainted=0`.
Prima degli edit: Git pulito, 23 hash del candidato e 38 delle evidenze
triage8 coincidenti, snapshot sorgenti identico al repository. Originali
immutati. Evidenze nuove in `firmware/ui-prototype/consolidation9-work/`.

| Difetto / causa | Evidenza, modifica e regressione |
| --- | --- |
| Scanner bloccato su errore UART | Il trasporto puo avere `failed=1` con transazione WAITING: il loop precedente non terminava (timeout host 2 s). Ora controlla entrambi; fault injection sullo scanner reale, anche ARM/QEMU |
| Cancel dopo invio interrompe la possibilita di Stop | Il cancel di byte trasmessi invalida il trasporto reale; il vecchio mock lo ignorava. Test precedente fallisce con ACK ritardato. Ora si completa la transazione gia iniziata entro deadline 4 s, senza nuovi comandi di lavoro dopo cancel; Stop resta limitato e insensibile ai cancel ripetuti. Errore/timeout portano comunque al power-off |
| FM diretto ignorava `released=0` | DAB aveva il gate, FM no. Entrambi rifiutano acquisizione non rilasciata; regressione FM disponibile con cache hit, senza scanner proprietario |
| CD poteva partire durante scan FM | Adattatore CD non attendeva scanner. Ora deferisce l'avvio e anche il rilascio dopo Stop fino al termine scanner; test worker con nessuna apertura PCM prima del rilascio |
| Cache FIFO blocca prima di fstat | Test con processo figlio scadeva a 2 s. Apertura non bloccante, poi rifiuto dei file non regolari; regressione integrita, versioni future, identita estranea, vuoto completo e commit incerto preservata |
| Preferenze bloccano LVGL e ritentano dopo errore | Prima begin/save/sync/remount avvenivano nel loop UI. Worker con snapshot immutabile, una transazione alla volta; fallimento begin/save/end blocca nuovi tentativi nella sessione, incluso shutdown. Test con commit trattenuto e 10.000 poll/richieste concorrenti, nessun secondo commit; ultimo valore puo essere salvato dopo completamento del primo |
| Shutdown poteva attendere storage prima di completare Stop | Join dei writer e flush finale spostati dopo quiescenza audio/Camera; `released=0` dello scanner impedisce di dichiarare cleanup audio riuscito |
| Trap di staging salta RO se sync fallisce | Nuovo test fallisce sugli script triage8. Finish tenta sync e RO separatamente, conservando errore; trap installato prima di remount RW anche nello switch. Test aggiuntivi per sync pre-promozione, esito incerto dopo exchange/rollback e remount RO fallito |
| Indice DAB ereditato puo riferirsi ad altro servizio | Il totale DB non autentica un indice. TSV persistente conservato e consultabile, ma Play bloccato nel backend e nella UI con messaggio esplicito; test SDL di selezione senza cambio audio. Nessun import, enumerazione o ClearDB automatico |

**DAB non completo:** la cache resta soltanto formato separato. Il gate
del totale e i test di sequenza restano, ma il TSV persistente non abilita
piu Play. Riabilitare richiede metadati correnti e identita stabile del
servizio, confrontati con la mappatura e invalidati al cambio DB. Non basta
il nome, l'indice o un totale invariato. Il percorso RAM con catalogo prodotto
dalla diagnostica esplicita della stessa sessione resta separato. Il primo
errore live era STREAM_Play, NAK status=3/nak=fe dopo startup riuscito:
il nuovo blocco non dimostra la causa ne la soluzione di quel NAK.

**Proprieta:** l'antenna/percorso RF non e un lock software. La cache legge
file senza acquisire T4B/UART; il writer lavora solo su p10. Scanner e
FM/DAB sono proprietari alternativi del tuner/UART esclusiva; lo scanner
pubblica frequenze tramite count atomico e stato finale prima del join.
FM/Web/CD/microSD passano dal player, che conserva ownership durante Stop;
Camera e Microfono attendono player, scanner e servizio concorrente sicuri.
CD attende ora anche lo scanner. Browser conserva i gate comuni e rimane
sperimentale. Una scansione incompleta non sostituisce il catalogo completo;
cache valida vuota non equivale a cache mancante. Commit fallito non viene
ripetuto automaticamente. Nessuna qualifica RF nasce dalla lettura cache.

| Pipeline effettiva, invariata | Formato / limiti osservati nel sorgente |
| --- | --- |
| FM/DAB: T4B analogico -> INB1/INB2 MAX98089 -> amp -> speaker | Nessun decoder/resampling host; T4B 2, speaker massimo raw 16; PCM di inizializzazione codec senza campioni. Sequenza Reset/Ready/versione, search FM Forward, attese power/fault/unmute conservate |
| CD: ioctl CD-DA -> worker -> TinyALSA/DAC -> amp | S16 LE stereo 44,1 kHz, gain 0,25; quattro periodi da 588 frame. Verso BT conversione lineare 588->640 frame a 48 kHz, gia esistente, nessuna pretesa di equivalenza acustica |
| Web: processo FFmpeg -> pipe limitata -> worker -> TinyALSA oppure BlueALSA | 48 kHz S16 stereo dopo float/resampling, gain 0,5; buffer 96.000 frame, memoria decoder 128 MiB, timeout rete/progresso; underrun richiede mute/reset/rebuffer |
| microSD: file RO con lease/generation -> processo FFmpeg -> worker -> TinyALSA | WAV/MP3 -> float -> 48 kHz S16 stereo, gain 0,25; buffer 48.000 frame, decoder 128 MiB, timeout progresso 15 s; volume limitato a 75%. Seek MP3 lineare resta costoso |
| Microfono: ADC -> WAV; playback WAV -> TinyALSA/DAC | 48 kHz S16 stereo, acquisizione 10 s dopo preroll 1 s; playback rimuove DC per canale, gain 1 e saturazione; nessun resampling; watchdog progresso 2 s, quattro periodi da 1024 frame |

I guadagni diversi sono profili preesistenti, non normalizzazione di loudness;
nessuna modifica per uniformita e nessuna misura acustica svolta. Kernel,
DTB, CONFIG_COMPAT_32BIT_TIME, UART PIO, TinyALSA SYNC_PTR, runtime Browser,
helper Camera/Microfono e recupero restano conservati. I test del worker
non provano limiti temporali di ioctl kernel bloccati o di sync eMMC: rimangono
limiti espliciti. Il join storage finale puo attendere il kernel; non si
abbandona una transazione in corso dichiarando falsamente lo stato sicuro.

| Feature inclusa | Verifica offline della sessione | Copertura live preesistente / limite residuo |
| --- | --- | --- |
| Home/touch | SDL/LVGL, navigazione/input, standby e uscita con fault | Home/touch scroll7 confermati; latenza target sotto carico da misurare |
| Wi-Fi | Parser/profili, worker, errori/annullamento e persistenza host | WPA2/IP/DNS/NTP scroll7; SAE/OWE/EAP/legacy e fault driver non qualificati |
| FM/cache | Sequenza/mixer/UART, scanner completo/vuoto/parziale/cancel, cache e fault storage, ARM/QEMU | FM scroll7 udibile; cache, commit, rescan e Camera/Microfono->FM da collaudare |
| DAB | Sequenza e totale DB sintetici; selezione legacy bloccata senza interrompere FM | Radio1 sulla vecchia radio; nuova radio NAK Play. Identita DB/enumerazione ancora mancanti |
| CD | TOC/eject, PCM sintetico, Stop, scanner concorrente, BT/retry | CD/eject scroll7 riusciti; timing ioctl e transizioni nuove da verificare |
| Web | Decode reale MP3/AAC/HLS su server locale, TLS/errori, worker/cleanup | MP3 speaker e Stop scroll7; rete reale instabile e altri stream restano separati |
| microSD | File fixture reali, WAV/MP3, seek, rimozione/generation, repeat/shuffle e rilascio | WAV e un MP3 scroll7; item=3 a zero frame resta non identificato |
| Foto/galleria | Servizio/helper simulato, archivio/hash/quote, preview-client e identita ARM | Foto scroll7 riaperta dopo POR; errore Runtime PM/CSI della nuova preview non risolto offline |
| Microfono/WAV | Servizio/archivio e I/O ALSA sintetico, cancel/cleanup, identita ARM | WAV scroll7 riaperto e ascoltato dopo POR; bias dopo FM e lati fisici aperti |
| Browser sperimentale | CDP/pipe e ownership/cleanup comuni nella suite host | Nessun nuovo gate YouTube; chiusura live e prestazioni ARM restano aperte |

**Variante e risultati finali:** `p4-ddc9b18f10b98f34`, `firmware/ui-prototype/v1-browser-r8-consolidation9-final-2gib-reviewed/`. Payload 35,122,913 byte, SHA-256 `4a2ef5a170ad5f479e82de08a9464c90e164b0dda020b0d61929a7790dc270a5`. UI ARM `e2810039ed1237c98ae341f0632b38d65437fae980103c81cb2de88896d1f345`; initramfs `f46846a739873dd6a1337f90a484a2c6cd66d95e221476d2c8ea79ccf0037b91`. Due build ARM e due payload byte-identici; 60/60 CTest host, 12/12 transazioni isolate, scanner/cache/preferences ARM-QEMU passati; manifesti, archivi, snapshot sorgenti, identita ARM e shell BusyBox verificati. La variante precedente senza `final` e intermedia, conservata ma superata.

Riproduzione: `consolidation9-work/build-arm.sh` fissa identita/geometria e
crea due build separate; `verify-all.sh` contiene test, QEMU, doppio packaging
con `browser/package-triage8.py`, verifica archivi e transazioni isolate.
Non usare release manager host nel boot ARM. Script stage/switch derivano
dal percorso launcher corrente: rollback immediato scroll7, ponte compatibile
e rescue RAM indipendente da p10 conservati; nessuna modifica a bootloader,
p6, U-Boot o hardware, nessun backup esterno p4/p10 creato.

Prossimi test live minimi, **non eseguiti ne richiesti in questa sessione**:
1. Preflight identita/hash/spazio e percorso transazionale/rollback; verifica
   sync/RO e stato sicuro, senza considerare i mock equivalenti a fault eMMC.
2. Da silenzio FM, Stop durante scan, CD durante scan, Camera/Microfono->FM;
   cache hit/miss/vuota, rescan e reload dopo riavvio, mantenimento ultimo completo.
3. Preferences durante playback/touch, arresto con writer attivo: misurare
   latenza UI e verificare RO, assenza worker/processi e cleanup audio/bias.
4. DAB solo inspect/metadati read-only e confronto identita: nessun Play dal
   vecchio TSV e nessuna scansione distruttiva per aggirare il gate.
5. Preview Camera ripetuta, WAV esistenti, item microSD fallito identificato;
   poi rete/audio fra servizi. Browser dopo questi gate, separatamente.

Confidenza alta sui difetti riprodotti e sulle invarianti software corrette;
nessuna nuova funzione qualificata live. Le indicazioni v15 iniziali in
AGENTS e nei paragrafi storici non descrivono lo stato scroll7 corrente;
fanno fede unita, data e percorso della matrice, senza trasferire qualifiche
fra radio o attribuire a questa variante risultati ottenuti con scroll7.

### Triage8: DAB, elenco FM e Browser dopo scroll7

Lavoro offline del 20 ottobre, baseline installata `p4-e26bcf787feff28d`,
p10 `3272704/4194304`, p4 `7475200/7405568`, marker
`radio4g-u28a-v2-2gib`. Le descrizioni v15/geometria iniziale nelle sezioni
storiche sottostanti non sono lo stato corrente. Foto e WAV sulla nuova
radio hanno superato i percorsi scroll7 documentati; Camera dopo POR resta
un difetto separato. Nessuna connessione seriale o scrittura live in questa
fase: ultimo stato osservato rimane `System halted`, p4/p10 smontate,
audio sicuro e `tainted=0`, nella cattura scroll7 del 20 ottobre.

Audit dei manifesti delle tre catture `2026-10-19-scroll7-2gib-live`,
`2026-10-20-scroll7-2gib-transfer` e `2026-10-20-scroll7-2gib-boot`: 15/15
file coincidenti. Evidenze offline, test contro il sorgente precedente e
build sono conservati sotto `firmware/ui-prototype/triage8-work/`.

| Problema / ipotesi falsificabile | Evidenza e modifica circoscritta | Test discriminante live |
| --- | --- | --- |
| DAB: indice del catalogo estraneo al DB tuner | Primo errore `STREAM_Play 1/0`, indice 3, NAK `fe`, dopo ACK Reset/Ready/versione/stereo/volume; passo 10 del vecchio sorgente. Aggiunta lettura `GetTotalProgram 1/0x13` prima del Play; zero, indice fuori intervallo o query fallita impediscono Play/unmute. Non ricostruisce il DB | Da silenzio, leggere totale e metadati dell'indice senza scansione; confrontare con catalogo. Un totale valido non prova che indice/nome coincidano. Se Play ancora NAK, confrontare stato e risposta con FM->DAB. Nessun ClearDB/AutoSearch automatico |
| FM: cancellazione ripetuta interrompe anche Stop | Elenco solo RAM; cattura con `complete=0 cancelled=1 failed=1`. Test riproduce errore sul sorgente precedente: Camera/Browser possono reiterare cancel durante Stop. Ora Stop ignora cancel ma conserva timeout UART/NAK e cleanup. UI distingue elenco vuoto, attesa, errore e scansione completa senza risultati | Boot da silenzio, interrompere una scansione con Camera, poi separatamente Microfono, tornare FM; verificare Stop ACK, rilascio e ripresa. Ripetere dopo POR. Il nesso causale con l'episodio utente non e ancora dimostrato |
| Browser: errore trasporto/coda/JPEG distinto da timeout JS | Dopo `Runtime.evaluate` scaduto a 2086 ms arrivano altri frame/ACK; quindi il timeout non dimostra la causa della chiusura. Log precedente conserva solo il tipo. Aggiunte categorie fisse di fase/trasporto/code/codice CDP, senza contenuti pagina; nessuna modifica di recupero/rendering | Stessa navigazione e resize con cattura completa di diagnostica e campione cgroup finale, prima pipe/local poi rete stabile. Separare `event_queue_full`, `frame_ack_limit`, EOF, errore CDP, JPEG e deadline UI; intervenire sul comportamento solo dopo il discriminante |

Confidenza alta sui difetti software riprodotti e sul primo comando DAB
fallito; causa del NAK e della chiusura Browser sul target ancora aperte.
Il test Chromium host documento crescente/scroll/resize/navigazione passa;
il test sintetico di 140 eventi satura la coda da 128 e riproduce una
chiusura senza crash Chromium. Non dimostra che sia successo sulla radio.
I frame live riportano ACK UI circa 432..676 ms nei campioni citati, mentre
base64/pipe richiedono pochi ms: misurare decode JPEG/LVGL, CPU e memoria
durante lo stesso percorso, senza attribuire il collo di bottiglia al solo
trasporto o aumentare la memoria in assenza di OOM.

**Cache FM implementata offline; formato DAB separato.** Due record
indipendenti `fm-catalog.v1` e `dab-catalog.v1` sotto
`/persist/radio4g-data/v1`, condivisi fra release compatibili, senza toccare
il TSV storico. Header canonico di 192 byte con magic/versione, lunghezza,
SHA-256 dell'intero record e impronta di CID/UUID p10/marker/geometria,
versione MCU `0.0.8.10`; sorgente `scan-complete` per FM e
`tuner-enumeration` per DAB. Entry fisse da 196 byte, massimo 411 FM/64 DAB.
Generazione monotona, boot-id, tempo monotono di acquisizione e UTC solo
se attestato; indicare eta sconosciuta con ora non valida o tornata indietro.
L'eta non equivale a ricezione: anche una cache recente resta "da verificare"
dopo POR. Nessun nome RDS attribuito a frequenze mai osservate same-tune.

FM: frequenze ordinate/uniche entro banda e passo validati; nessun nome RDS
persistito senza PI/frequenza e provenienza. Snapshot parziale non viene
salvato e non sostituisce l'ultima scansione completa: conservate due
generazioni, stato dell'ultimo tentativo per ora solo RAM (`in attesa`,
`in corso`, `errore`, `completa`). Persistenza dello stato dei tentativi e
dei parziali resta un'estensione separata, non inclusa.
Soltanto completa con zero risultati permette "nessuna stazione trovata";
file mancante/corrotto o lista vuota non attestano assenza RF. Cache valida
caricata senza autoplay e senza scansione automatica; "Aggiorna stazioni FM"
avvia una nuova scansione esplicita. Senza cache rimane la scansione iniziale
precedente. Durante aggiornamento si conserva l'elenco completo precedente;
fallimento non lo cancella. Il formato conserva entrambe le generazioni ma
non recupera automaticamente un record corrente corrotto: viene segnalato
e preservato, senza sovrascriverlo o nascondere versioni future.

DAB: formato con indice, nome, ensemble e impronta SHA dei metadati raw del
servizio obbligatoria, piu SHA dell'intero record ordinato e totale. Writer e
reader sono testati su fixture, ma non collegati a un'enumerazione live:
non generano da soli una cache DAB nuova. Identificatori di servizio/componente
andranno decodificati soltanto dopo verifica del protocollo. Un indice da
solo non e identita stabile: prima del Play
confrontare DB tuner e servizio selezionato, invalidare la mappatura se
cambiano; nessun Play di un'altra stazione per indice riutilizzato. Il TSV
ereditato da 57 voci non ha CID/generazione e resta `legacy-unverified`:
non assegnargli retroattivamente l'identita della nuova radio. Enumerazione
del DB non significa scansione RF fresca; AutoSearch e una transazione
distinta esplicita, poiche modifica il DB anche senza ClearDB.

Writer FM fuori dal thread LVGL: snapshot immutabile dopo cleanup,
limite di dimensione/count, lock della persistenza esistente, preflight
CID/UUID p10/geometria p10/marker e spazio, temporaneo esclusivo 0600, fsync file,
rename, fsync directory, sync e ritorno RO. Un commit per generazione,
riserva minima dati 1 MiB, nessun retry RW ogni tick; errore visibile, conservazione del record vecchio
e del corrotto. Versione ignota read-only, rollback non la riscrive.
Verifiche host: checksum/identita/versione, temporaneo residuo, fsync fallito
prima e dopo rename, spazio insufficiente, generazione duplicata, vuoto
completo, ora sconosciuta, frequenze fuori banda/duplicate, symlink/permessi,
separazione DAB e rilettura in un processo nuovo. Non sono tagli di corrente.
`radio4g-ui --station-cache-info fm|dab` legge stato/generazione/count,
UTC/monotono/boot-id senza scritture; `--device-identity` attesta il profilo.
POR, reattivita durante commit e ciclo Camera/Microfono->FM rimangono gate
live aperti. Il piano da approvare deve includere anche i soli record
cache FM su p10; l'esistenza della variante non autorizza scritture.

**UX Browser da misurare:** mantenere frame progressivi e ultimo frame
valido, un frame pendente/ACK, feedback caricamento/pagina lenta e Back
indipendente. Confrontare normale/diagnostico e profilo baseline/adattivo
allo stesso budget 768 MiB. Registrare frame presentati, latenze ACK p50/p95,
CPU, `memory.current/peak/events`, pressione e tempi navigazione/resize;
campione finale prima del cleanup. Stop se UI non risponde o memoria
disponibile sotto 256 MiB persistente. Navigazione, ricerca con risultati,
scroll lista crescente e video sono quattro gate distinti; consenso da
solo non ne chiude nessuno eccetto lo scroll osservato su quella pagina.
Prima clip locale controllata, poi YouTube pubblico 144/240p e audio/AV
sync. Eventuale recupero della pagina deve essere limitato e senza replay
dei click; EOF/crash richiedono cleanup completo, senza processi residui.

**Variante revisionata offline:** `p4-cc6bf0e2f9fe8b75`, directory
`firmware/ui-prototype/v1-browser-r8-triage8-cache-2gib-reviewed/`.
Le directory triage8 senza suffisso `reviewed` sono intermedie conservate;
alcune condividono ID/binari ma hanno snapshot dei test precedente.
Usare soltanto il manifesto della directory revisionata:

| Artefatto | Byte / SHA-256 |
| --- | --- |
| Payload | 35.119.186; `2fd00a59517c5c538d284bd262722ae2c03273f2898558bcf4e7d1cf06f31202` |
| Initramfs | `01cc0d9b69c220d48970ed208554c2f0786d57ece5ad27d6ca69c9f2d3f55115` |
| UI ARM | `80103d3be12e0438a04482ca2eedfa2d245dcd9be1bb3b8aa8811c1cd262e96d` |

Due build UI ARM e due confezioni indipendenti identiche. 59/59 CTest host;
test cache mirato ripetuto dopo estensione dei fault, anche in QEMU ARM
(file sintetici, non eMMC). Otto test CDP; Chromium host scrollbar/resize
riuscito. Nove test degli script effettivi di staging/scambio/rollback su
filesystem isolato, con comandi di sistema simulati e `boot-exchange` reale
compilato host. Manifesti, payload, snapshot sorgenti, API/identita di tre
binari e shell BusyBox ARM verificati in QEMU. Cambiano solo quattro voci
initramfs: boot, UI, bridge e CDP. Kernel/config/DTB, runtime, Camera e
Microfono sono byte-identici a scroll7. Nessuna nuova funzione live qualificata.

**Piano concreto da approvare, non eseguito:**

1. Aprire cattura COM8 prima di ogni POR concordato. Preflight read-only:
   CID/UUID/start/size/marker esatti sopra, p4/p10 RO, `tainted=0`, app/boot
   scroll7 e runtime SHA, ponte preservato. Il percorso U-Boot resta
   `/bundles/p4-e49c0872ee18733a/boot`; nessun `saveenv`.
2. Payload in RAM `/tmp/triage8`, confronto SHA host/target, estrazione e
   `sha256sum -c SHA256SUMS`. Gate spazio: `df -k /persist` maggiore di
   `sum(du -sk system app browser)+16384` KiB; stima host **52212 KiB**,
   da ricalcolare sul target. Runtime esistente riusato per hard link solo
   dopo SHA; nessuna cancellazione per liberare spazio. Cache FM massimo
   80.748 byte per generazione, due generazioni, riserva dati 1 MiB.
3. Solo dopo approvazione: `sh /tmp/triage8/stage-p10.sh /tmp/triage8`.
   Ferma UI, verifica anche il ponte, pubblica nuova directory e torna RO.
   Controllare RC/hash/mount, poi
   `sh /tmp/triage8/switch-boot.sh /tmp/triage8 activate`. Scambio atomico
   del solo boot; verifica hash dei due slot/app, sync e ritorno RO.
   La cache FM e i suoi temporanei/previous su p10 sono le sole nuove
   scritture dati previste; nessun nuovo scatto/WAV o cambio p4.
4. `radio4g-app shutdown`, conferma cleanup audio/servizi, sync e p4/p10
   smontate, `tainted=0`, `halt -f` e `System halted`. POR soltanto dopo
   accordo e con cattura gia aperta. Controllare identita/app/RO; completare
   scan FM, commit cache, Stop/audio, poi POR e reload senza nuova scan.
   Camera preview/cancel e WAV gia presente->FM sono prove separate;
   una nuova registrazione/scatto richiede il relativo gate p4.
5. DAB: totale DB e metadati correnti prima di interpretare il vecchio
   indice 3; nessuna ClearDB/AutoSearch. Browser: diagnostica completa
   conservata prima del cleanup, non soltanto grep delle ultime righe.
   Confermare Wi-Fi/IP/DNS/ora dopo ogni stop/start UI prima dei probe di
   rete: lo stop UI puo arrestare Wi-Fi. Pipe/local, navigazione, risultati
   ricerca, scroll e video restano gate separati; registrare per ciascuno
   incluso, test eseguito, risultato osservato e limite residuo.
6. Rollback immediato: stesso `switch-boot.sh /tmp/triage8 rollback`, con
   hash/sync/RO e arresto prima del POR; riporta **scroll7**, lasciando i
   dati cache ignorati dal vecchio software. Ponte compatibile indipendente
   ancora in `/bundles/p4-e26bcf787feff28d/boot`, app `p4-497eb99b5e6c3249`;
   boot temporaneo di recupero senza saveenv. Se Linux non avvia, usare il
   rescue RAM di manutenzione gia provato senza UUID persistente: non dipende
   da p10 e non usa p6. Nessun backup esterno p4/p10, nessuna modifica a
   boot areas/tabella/hardware e nessun uso del release manager host.

### Nuova radio in uso dal 15 ottobre 2026

Questa e l'unita di lavoro corrente. Non applicare a essa CID, UUID p4,
contenuti di p6, archivio Camera/Microfono o recupero U-Boot della radio
collaudata in precedenza, descritta piu sotto. Identita osservata via COM8:

| Elemento | Nuova radio osservata |
| --- | --- |
| eMMC | `8GSD4R`, CID `150100384753443452137d1358903400` |
| p10 | U-Boot `mmc 1:a`, Linux `/dev/mmcblk2p10`, start `3272704`, size `716800` settori, ext4 `uppylite`, UUID `0d52e73e-cf1f-43d0-a574-ae29aab6fb90` |
| p4 | `/dev/mmcblk2p4`, start `3997696`, size `10883072` settori, ext4 `data`, UUID `436b6660-170a-4ad0-b345-cf950b83b59f` |
| p6 | UUID `0f85c7ae-e514-440c-a0bf-983f48e7dd30`; contiene `backup/` e `recovery/`, non i file `/boot/rescue-*` della vecchia unita |

Su p10 il vecchio root Ubuntu 16.04.2 e stato rimosso per scelta esplicita
dell'utente, senza backup. Ora contiene il bundle v15 adattato in
`/bundles/p4-e49c0872ee18733a/`, marker `/radio4g-layout` =
`radio4g-u28a-v1`, app in `app/releases/297e55fc6f90a0a54d35d0c7e42a8881dfb8a0b6ccb59b4b28a1f20d91393ee0/`
e `app/current` e `app/previous` diretti a tale release. Il pacchetto
trasferito e rimasto come `/.radio4g-v15-payload.tar.gz` su p10. Kernel
`eb11745e6b52d87773d2589e029b608a4ad1c133dd9f6ba0a34200facb8773bb`,
DTB `a14368d05a50c91bac13af73a2b6962812b9aea29dbf5bed59e91b6f6764af78`
e initramfs installato
`0ee67f251c887ac6896389acbf6649847d275dd83b21d82728a3c2043ee911ce`
sono stati verificati su p10. L'app esterna e stata poi corretta nei 16 byte
dell'UUID p4, resa eseguibile e verificata con il nuovo SHA sopra. Il
manifesto nel tar originale descrive la versione precedente dell'app, non
questa correzione in loco.

L'ambiente U-Boot iniziale aveva CRC non valido e `bootcmd=boota mmc1`.
Ora `radio4g_path=/bundles/p4-e49c0872ee18733a/boot` e
`bootcmd=run bootcmd_radio4g` sono salvati con `saveenv`; il comando legge
il trio da p10, passa l'UUID p10 a Linux e, se il caricamento fallisce,
stampa `RADIO4G_BOOT_FAILED`. **Questa unita non ha un fallback p6 Linux
configurato.** Un reset dopo `saveenv` ha mostrato il countdown U-Boot senza
intervento, il caricamento da p10, `radio4g-ui: OK`, mount p10/p4 RO e Home
visibile confermata dall'utente. Restano disponibili arresto dell'autoboot
su COM8 e boot di manutenzione via YMODEM; non assumere `bootcmd_rescue`.

Su p4 sono state create soltanto `/radio4g/v1/camera/` e
`/radio4g/v1/microphone/`, vuote all'ultimo controllo. Il vecchio contenuto
Android di p4 e la partizione sistema p5 sono rimasti intatti, come scelto
dall'utente per completare prima p10. Non serve riformattare p4 per il
difetto osservato: UUID e geometria coincidono, il superblock era `clean`
e il remount RW/RO manuale e riuscito.

**Blocco p4 da risolvere alla prossima connessione.** Anteprima OV5640
funzionante, ma salvataggio Camera fallito con `CAM_CHILD job=2 status=768`
(exit 3/`ENODEV`) e messaggio `Archivio p4 assente, errato o non scrivibile`;
nessuna foto creata. L'utente riferisce lo stesso errore di archivio per
Microfono e nessuna registrazione. La verifica offline dell'initramfs
installato ha trovato ancora una copia dell'UUID p4 *binario* della vecchia
unita (`2050957e-f703-4505-9f4c-41047bf8f2c6`) in ciascuno di
`usr/bin/radio4g-ui`, `usr/bin/radio4g-camera` e
`usr/bin/radio4g-microphone`; il nuovo UUID binario non compare in essi.
La correzione della sola app esterna p10 non poteva modificare i due servizi
nell'initramfs. Questa e la causa piu probabile del rifiuto, da confermare
con un test di scrittura dei servizi dopo la correzione completa.

Il fix offline e ora preparato ricompilando tutti e tre i programmi da
un unico profilo d'identita, con verifica delle sequenze UUID, SHA-256 e API;
vedere la candidata integrata sotto. Non ripetere la patch della sola app.
Prima di scrivere, rileggere su COM8 CID, geometria, UUID, U-Boot e hash
installati. Installare su p10 il nuovo boot trio con staging, hash e sync;
selezionarlo temporaneamente in U-Boot e salvare la nuova selezione solo
dopo il collaudo, lasciando recuperabile il percorso v15 attuale. P4
richiede solo le directory dati gia autorizzate.
Al POR controllare mount p4 RO, scatto con record/hash e riapertura dopo POR,
poi WAV/sidecar, ascolto e riapertura dopo POR. Chiudere con cleanup,
smontaggio p4/p10, `tainted=0` e GPIO sicuri. Nessuna prova della vecchia
unita promuove queste funzioni sulla nuova.

Alla fine della sessione l'app e stata fermata, p4 e p10 sincronizzate e
smontate, `tainted=0`, amplificatore/DAB sicuri, poi `halt -f` e
`System halted`. Evidenza locale in
`firmware/evidence/serial/2026-10-15-new-radio-p10-*` e artefatti adattati
in `firmware/ui-prototype/initial-v15-new-radio/`, fuori Git.

### Candidata integrata v1 per la nuova radio

#### R8 browser confezionato offline

Per il prossimo collaudo vedere la [candidata repair5](#bundle-integrato-repair5-offline). Il bundle integrato precedente resta conservato come evidenza del collaudo fallito.
La sezione seguente conserva configurazione originale e osservazioni live precedenti.

R8 originale e confezionato offline come `p4-a32950a9df488be5` in
`firmware/ui-prototype/v1-browser-r8/`; le prove live sotto hanno richiesto
una candidata corretta. R7 `p4-f18f3d3cd80c5b95` resta conservata come
candidata precedente; la baseline installata e il rollback rimangono v15.
Nessuna modifica eMMC/U-Boot e stata eseguita nel collaudo RAM.

La scelta richiesta e Chromium mantenuto: sorgente **155.0.8059.84**, archivio
ufficiale SHA-256 `e2073b7171d9b8b05f4d024ad84f8ae65c568e7514b3cb7a5e80fb824d761104`.
I pacchetti ARMv7 esaminati erano precedenti alla release corrente; non sono
stati adottati. Il binario target e `headless_shell` del medesimo sorgente
Chromium, non un motore diverso: la UI LVGL fornisce tutti i controlli e
non occorre la finestra desktop di `chrome`. La build completa di `chrome`
ha inoltre superato la memoria WSL disponibile; il target ridotto
`headless_shell` conserva il protocollo DevTools e ha superato sul PC
TLS, UI e sandbox/cleanup con eseguibile ufficiale della stessa versione.
La compilazione ARM hard-float da sorgente e terminata. Il binario risponde
a `--version` sotto QEMU Cortex-A9; questo non dimostra avvio completo,
prestazioni, consumo RAM o sostenibilita sulla radio.
[Release Linux upstream del 15 ottobre 2026](https://chromereleases.googleblog.com/2026/10/stable-channel-update-for-desktop_01886704284.html),
[requisiti di build](https://chromium.googlesource.com/chromium/src/+/HEAD/docs/linux/build_instructions.md).

Integrazione originale r8 (precedente ai fix/audio finali): LVGL conserva framebuffer e touch; Chromium headless
restituisce frame tramite DevTools pipe privata, senza porta TCP. Barra dell'app
sempre accessibile con Back distinto da Pagina precedente, indirizzo/ricerca e
tastiera touch. Le ricerche senza URL usano Bing: nella prova PC headless
ha restituito risultati, mentre Google e DuckDuckGo hanno mostrato verifiche
anti-bot. Un URL esplicito HTTP/HTTPS resta libero; la risposta del motore
sulla rete della radio non e ancora nota. Audio legacy arrestato prima
dell'avvio, browser muto, nessuna
ripresa automatica. Wi-Fi r7 e servizi di rete restano responsabili dell'uplink;
captive portal esclusi. Il rendering e software: nessuna dipendenza da un
compositor, X11, Wayland o accelerazione Vivante non qualificata. I frame PNG
1024x480 sono richiesti al massimo due volte al secondo; con tastiera aperta
il viewport scende a 1024x216 e il campo attivo viene portato in vista.
Questo compromesso privilegia il mantenimento della UI; fluidita, video e
pagine pesanti restano limiti da misurare. Back e sempre nella UI LVGL,
separato dal processo browser e dalla cronologia delle pagine.

Il target osservato e i.MX6DL rev. 1.3, Cortex-A9 ARMv7 con NEON, ABI
hard-float, 792 MHz e 2 GiB di DRAM. Il boot storico riporta 1917644 KiB
disponibili su 2097152 KiB, con CMA 128 MiB: non e una misura del
`MemAvailable` durante l'app attuale. Display RGB565 1024x600 e touch
FT5x06 evdev restano di proprieta LVGL. Il nuovo userspace dinamico Debian
13 armhf (glibc 2.41) e confinato nel runtime browser: non sostituisce
libc o librerie dei servizi legacy. Le 108 dipendenze sono fissate per
versione e SHA-256 in `tools/prototype-ui/browser/runtime-packages.json`.

Il launcher root nell'initramfs avvia il worker con UID/GID 490, root
read-only, namespace mount/PID/IPC/UTS e `no_new_privs`; Chromium deve
creare la propria sandbox userns/seccomp. Non sono previsti `--no-sandbox`,
helper setuid o eccezioni TLS. Sono esposti soltanto null/zero/random/urandom,
senza framebuffer, input, ALSA o archivi dell'app. La rete disponibile e
condivisa; il resolver viene associato all'apertura (riaprire Browser se una
riconnessione cambia il file DNS). Quando `/etc/resolv.conf` non esiste,
il launcher monta un file vuoto nel proprio namespace: la pagina iniziale
rimane disponibile anche offline e i nomi Internet falliscono senza bloccare
la UI. Camera/Microfono occupati impediscono
l'apertura; FM/DAB/Web/CD/SD vengono fermati prima di avviare Chromium.
Wi-Fi, PPP e gestione dell'ora continuano a funzionare; il browser non
avvia o riconfigura tali servizi. Nessuna ripresa automatica dell'audio.
Il servizio di aggiornamento app r8 richiede che `--browser-api` restituisca
`radio4g-browser-v1`:
un eseguibile UI precedente non puo sostituire da solo la UI r8 lasciando
attivo un runtime browser incompatibile.

Limiti per sessione: cgroup 768 MiB, niente swap, 256 task; `/run` tmpfs
256 MiB e `/dev/shm` tmpfs 64 MiB. Profilo/cache/font cache sono volatili
sotto `/run/browser`, temporanei sotto `/run/tmp`; cache disco 16 MiB,
cache media 8 MiB. Download, selezione file, nuove finestre e permessi
camera/microfono/geolocalizzazione sono negati. Il runtime squashfs viene
verificato SHA-256 e montato RO con loop/nosuid/nodev; BusyBox r7 non dispone
di `mount -o loop`, percio un helper ARM statico collega l'immagine a un
dispositivo loop con `LO_FLAGS_AUTOCLEAR`. Non si salva cronologia
o profilo su eMMC. Chiusura/EOF distruggono il profilo; morte del supervisor
distrugge il namespace PID e i discendenti. Riapertura riparte da una
sessione vuota. Il runtime squashfs occupa circa 186 MiB. Il budget geometrico
p10 del bundle passa conservando v15 e il trasferimento precedente, ma lo
spazio libero effettivo della nuova radio non e stato misurato. Nessun
ridimensionamento o uso aggiuntivo di p4/p6 e implicito.

Il kernel baseline manca dei requisiti sandbox: preparato output separato con
namespace, seccomp e cgroup, oltre a loop e squashfs/xz per il runtime RO.
La ricompilazione di controllo del kernel originale riproduce esattamente
lo SHA r7 `eb11745e6b52d87773d2589e029b608a4ad1c133dd9f6ba0a34200facb8773bb`.
Il kernel candidato e stato ricompilato in due output indipendenti:
zImage `fd190c302155314b4bc0bd10fca71d27578adbbce4653c1abd8032b92999104a`,
config `1ca0999f7534d0f4bc05292974e9f9191a9a017e37226cd70372800e643517c0`.
Il confronto configurazione ammette 35 differenze esplicite e conserva
time32, driver, DTB e baseline UART5 PIO/TinyALSA.
Non e una verifica delle periferiche con il nuovo kernel.

Verifiche gia eseguite offline: 55/55 CTest, inclusi staging simulato con
runtime, identita errata, corruzione, spazio insufficiente e copia fallita;
Chrome for Testing PC della stessa
versione con pipe privata, pagina HTTP locale, input UTF-8, campo password,
tastiera touch, ridimensionamento, Back/riapertura e crash del worker;
rete disabilitata simulata, pagina irraggiungibile e recupero; HTTPS pubblico
accettato e certificato locale autofirmato rifiutato. Nel test del launcher
su Linux PC, due SIGKILL/riaperture lasciano il cgroup vuoto; renderer
con UID 490, user namespace distinto, seccomp mode 2 e `no_new_privs`.
Lo stesso test passa anche simulando l'assenza di `/etc/resolv.conf`. Un test
separato sul PC monta e smonta l'immagine squashfs RO tramite il nuovo helper,
verificando il distacco automatico del loop; il mount sul kernel radio rimane
da provare.
Python ARM 3.13.5 in qemu-user esegue importazioni, ctypes e thread e carica
121 CA pubbliche Mozilla del 25 settembre 2026 con OpenSSL 3.5.7. Questi test non qualificano il kernel
target, l'avvio del browser ARM o le prestazioni della radio.

Chromium usa il proprio Chrome Root Store, fissato dalla release sorgente;
il bundle PEM Mozilla del 25 settembre 2026 viene acquisito da
[curl CA Extract](https://curl.se/docs/caextract.html), bloccato per SHA-256
e corredato di licenza MPL 2.0. Viene attivato senza maintainer script,
al posto della raccolta piu vecchia inclusa nel pacchetto Debian.
Sostituire il PEM dell'audio Web non
aggiorna automaticamente le radici del browser. Data/ora errate devono
produrre errore TLS, mai bypass: regolare/sincronizzare l'ora nell'app.
La policy RO include `SSLErrorOverrideAllowed=false`, gestore password
disabilitato, `DownloadRestrictions=3` e
`AllowFileSelectionDialogs=false`
([policy download](https://chromeenterprise.google/policies/download-restrictions/)).
`headless_shell` potrebbe non caricare le policy Chrome desktop: non si
assume che le applichi. Il bridge non offre bypass dei certificati e
rifiuta download, permessi e selezione file; il profilo e soltanto RAM.
Il test PC della variante headless ha rifiutato il certificato autofirmato
e accettato una CA pubblica con impostazioni TLS normali.
L'aggiornamento di Chromium, radici e dipendenze richiede una nuova release
offline verificata; aggiornamenti automatici del browser sono disabilitati.
[Politica upstream delle radici](https://chromium.googlesource.com/chromium/src/+/main/net/data/ssl/chrome_root_store/faq.md).
L'eseguibile ARM, la chiusura delle dipendenze ELF, il budget geometrico p10
e il confezionamento riproducibile sono verificati offline. Due build di
kernel e app, due squashfs e due payload coincidono byte per byte;
`verify-r8.py` e `verify-v1.py` passano. Il bundle contiene 17 file
verificati per hash e conserva la pipeline Wi-Fi r7, Camera, Microfono,
DTB e init. Queste erano verifiche offline: il boot kernel/initramfs senza
`radio4g.uuid` e senza mount eMMC, le primitive di isolamento e il browser
con runtime separato sono descritti nei gate live seguenti. Restano aperti
il boot della candidata integrata, Back/touch, periferiche legacy e rollback.

**Gate live sulla nuova radio.** In autoboot U-Boot ha usato
`radio4g_path=/bundles/p4-e49c0872ee18733a/boot`; CID, geometria p10/p4,
UUID e hash v15 di kernel, initramfs, DTB e app coincidono con `target.json`
di r8. P10 aveva 262.070 KiB liberi, p4 e p10 erano RO, `tainted=0`.
L'arresto iniziale non ha smontato p10 per un tentativo di reconnect Bluetooth
ancora attivo; dopo il suo arresto mirato, `radio4g-app shutdown` ha dato
`U24_STORAGE_UNMOUNTED`, quindi `halt -f` ha dato `System halted`.
Nessuna scrittura eMMC o `saveenv` in questo gate.

Il trio **originale** `p4-a32950a9df488be5` e stato trasferito con YMODEM
e verificato da U-Boot con CRC `50d436c2` (zImage), `545a9480` (initramfs),
`aa56399d` (DTB). Boot RAM con
`console=ttymxc3,115200n8 earlycon rdinit=/init`, senza `radio4g.uuid`:
nessuna eMMC montata, `tainted=0`, console, framebuffer, video0, CD e reader
microSD presenti. Su ARM sono riusciti namespace mount/IPC/UTS/net/PID/user,
`no_new_privs` e filtro seccomp; cgroup v2 ha accettato controller memory/pids
e `pids.max=16`. Il mount squashfs RO con `losetup -r` e riuscito, ma
`radio4g-browser-loop` originale ha fallito RC 125 con
`/dev/loop0: Can't open blockdev`: **r8 originale non va installato**.
Il discriminante ARM ha isolato il descrittore loop lasciato aperto durante
`mount()`. Chiudendolo prima del mount e impostando `AUTOCLEAR` dopo, mount,
lettura, smontaggio e distacco automatico sono riusciti senza loop residui;
il helper corretto compilato per il bundle ha confermato lo stesso risultato
live (`1af0e46b0947afd41b67a38053a990d8345022e45c6123cd3cc520ebd02f1e1a`).

La prima correzione offline e conservata in
`firmware/ui-prototype/v1-browser-r8-loopfix/`, ID `p4-385cdb2d726bc5fa`,
ma non va installata: con il runtime completo trasferito in RAM, Chromium
ha impiegato circa 15 s al primo frame, oltre il timeout iniziale di 10 s.
Il Browser ha quindi terminato senza frame. Il trasferimento XMODEM del
runtime originale (194.609.152 byte, SHA-256
`7687a1f2906e2cd5d638703323d70b24db733d302b8ebb6a5a511d5bbf5d9f56`)
a 460800 8N1 ha richiesto 1 h 17 min 43 s; 5.245.792 byte hanno richiesto
2 min 6 s contro 7 min 56 s con YMODEM a 115200 in U-Boot.

Con timeout iniziale di 30 s applicato solo in RAM, la pagina iniziale e
comparsa dopo 11-15 s, ma la navigazione manuale verso `google.com` ha
terminato il Browser. La sonda ARM ha riprodotto `Page.navigate timed out`
al limite di 5 s. Con timeout di 30 s per i comandi pagina in RAM, HTTPS
pubblico ha raggiunto lo stato `Pronto` dopo circa 28,5 s, ha continuato a
produrre frame per 45 s e si e chiuso senza processi residui. Picco cgroup
121.663.488 byte; `oom=0`, `oom_kill=0`, `tainted=0`. Dopo la disconnessione
Wi-Fi, la stessa sonda ha ottenuto `net::ERR_INTERNET_DISCONNECTED` e lo
stato `Pagina non raggiungibile`, rimanendo attiva per 45 s e chiudendosi
regolarmente. Il browser e stato lanciato come UID 490 senza `--no-sandbox`
o bypass TLS. Queste prove hanno usato bind temporanei dei file bridge in
RAM; **l'immagine squashfs finale non e ancora stata trasferita sulla radio**.

La candidata aggiornata e
`firmware/ui-prototype/v1-browser-r8-livefix2/`, ID
`p4-2873f923b4491ea8`, runtime SHA-256
`7591b59686932b00981212033309a7c7e21a62672fca9fb7c32a6893a3fe4ff7`.
Il nuovo initramfs, che include il fix loop, ha SHA-256
`457be83819c1017b1febff4c62e281c4a6d1eccbdd9ccf2a77159822b902845b`;
kernel, DTB, UI e identita non cambiano. Due build ARM del helper, due
immagini runtime e due payload sono byte-identici; `verify-r8.py` e
`verify-v1.py` passano offline. Il suo boot completo e il suo staging
restano da autorizzare e verificare live. La cattura e in
`firmware/evidence/serial/r8-new-radio-live-20261017*`.

Con la UI RAM sul display, `google.com` e comparso; dopo la navigazione
verso il form di accesso il Browser ha mostrato `Browser terminato: chiudi
e riapri`. Riducendo temporaneamente la frequenza dei frame da 0,5 a 2 s,
la stessa sequenza e rimasta aperta e l'utente ha riferito tocchi piu fluidi.
Google ha poi respinto l'accesso dichiarando il browser non supportato:
l'utente aveva inserito il nome utente, ma la prova si e fermata davanti
al rifiuto e nessun login e qualificato. Su `youtube.com` il rendering e
stato lento, a pezzi, e una sessione ha terminato il Browser. Durante il
rendering a 2 s, il lavoro massimo del ciclo UI e stato circa 1,3 s per
frame. Il bridge a 2 s e soltanto in bind RAM e non e incluso nella
candidata `livefix2`. Dopo la terminazione non sono rimasti processi
Chromium/bridge, ne errori OOM o kernel osservati. La sonda seguente
ha distinto il primo timeout dalla successiva uscita di Chromium.

La sonda ARM diretta ha poi riprodotto la terminazione YouTube senza usare
la UI: primo frame a 11,7 s, navigazione HTTPS con frame parziali a 23-27 s,
`BrowserDiag Page.captureScreenshot timeout` a 59,2 s e uscita a 71,7 s.
Una patch sperimentale RAM salta un frame scaduto e riprova dopo 5 s, con
massimo tre timeout consecutivi. Ha mantenuto il Browser attivo dopo il
primo timeout e prodotto un altro frame a 96,3 s, ma Chromium ha chiuso la
pipe a circa 107-109 s. Una ripetizione diagnostica ha confermato
`BrowserDiag Chromium stopped` a 107,4 s. Il client ha ripulito launcher,
bridge e processi Chromium; `tainted=0`, nessun OOM nel log kernel,
`MemAvailable` oltre 1,7 GiB dopo la prova. Il limite cgroup
`memory.events`/`pids.events` non e stato campionato prima dell'uscita:
non attribuire la morte a memoria, limiti task o crash renderer senza
quel discriminante. La patch di retry e nel sorgente `bridge.py`, ma non
in un bundle e **non qualifica YouTube**. Nessun video e stato riprodotto.

Stato finale della sessione: nessun processo Browser/UI attivo; bind RAM
di bridge/CDP, mount cgroup diagnostico e squashfs `/dev/loop0` smontati,
nessun loop residuo, nessuna eMMC montata, `tainted=0`. Dopo `sync`,
`halt -f` ha prodotto `reboot: System halted`. Catture COM8 a 115200 e
460800 chiuse e manifesti SHA-256 verificati senza errori in
`firmware/evidence/serial/r8-new-radio-live-20261017{,-fastserial}/SHA256SUMS`.
P4/p10, U-Boot e ambiente salvato sono rimasti intatti. Alla prossima
sessione ripartire dalla v15 in POR, ricontrollare identita/spazio/hash e
misurare `memory.events`, `pids.events` e stato del processo Chromium
durante la stessa sonda YouTube; se questi restano normali, acquisire il
codice di uscita del browser senza registrare URL o dati pagina. Non
procedere allo staging p10 finche il piano con hash, spazio reale,
rollback v15 e comandi esatti non sia presentato e autorizzato.

Nella UI avviata direttamente dall'initramfs RAM senza servizio Camera,
il client Camera resta `safe=0` e blocca correttamente l'ingresso al Browser
con `Risorse audio non rilasciate`. Riavviando **solo la UI RAM** con
`RADIO_CAMERA_UNAVAILABLE=1`, il Browser parte; questo non verifica Camera
nel boot completo. Wi-Fi si e connesso con DHCP e ora NTP attestata per
HTTPS; il messaggio `Salvataggio rete non riuscito` e atteso perche p4 non
e montata. La resa touch, la tastiera, Back e le regressioni legacy richiedono
ancora la verifica visiva e il boot integrato.

### Spazio p10 e gestore delle release: preparazione offline

**Audit live del 19 ottobre, parziale e senza scritture:** cattura POR su COM8
115200 8N1 in `firmware/evidence/serial/2026-10-19-resize-audit/` e console
successiva in `2026-10-19-resize-audit-console/`. U-Boot ha riportato POR e
avviato Linux da p10; il processo UI attivo era
`/persist/bundles/p4-e49c0872ee18733a/app/current/radio4g-ui`, quindi il
rollback effettivo a v15 dopo POR e osservato. CID
`150100384753443452137d1358903400`, 15.269.888 settori da 512 byte,
tabella DOS/MBR: p3 estesa 81920..3997695, p10 3272704..3989503 e p4
3997696..14880767. P10 e p4 mantengono gli UUID attesi; sono montate RO
dal boot (`/data` con `norecovery`). `df -k` riporta p10 36.440 KiB
disponibili e p4 4.823.412 KiB. P4 contiene directory Android e
`dalvik-cache` (~96 MiB): non e vuota; `/data/radio4g` non contiene file.
`tainted=0`, GPIO audio iniziali sicuri. Nessun mount aggiuntivo, fsck,
resize o trasferimento eseguito. Lo script di audit non e sul target; letture
manuali hanno confermato tutti gli start/size di p1..p10; in quel momento
EBR raw, feature/minimo ext4 e variabili U-Boot erano ancora da raccogliere.
Nell'initramfs corrente non
sono presenti `sfdisk`, `dumpe2fs`, `e2fsck` o `resize2fs`; serve un ambiente
RAM di manutenzione appropriato. La proposta 2 GiB richiede anche di
estendere p3 e spostare p4.
I sette settori MBR/EBR sono stati letti e trasferiti in un file locale di
3584 byte, SHA-256 `586d293650ec2b921626ec2caad5989f19b0e5b5a672292de7d89e8d64defcab`;
la catena EBR e a 81920, 2181120, 3231744, 3250176, 3264512 e 3270656.
Solo la voce p10 dell'ultimo EBR e il link verso esso dell'EBR precedente
interessano il nuovo limite, oltre alle voci p3/p4 nel MBR. La sessione e
terminata con `radio4g-app shutdown`, p4/p10 smontate, `tainted=0` e
`System halted`; nessuna funzione del bundle YouTube6/scroll7 e stata provata.

L'utente ha poi revocato il requisito di backup esterni: considera
sacrificabili i contenuti p4 e ricostruibili quelli p10. Questo consente
di progettare una ricreazione dei filesystem, ma **non autorizza ancora la
prima scrittura**. Il recupero precedente non potra promettere i dati
attuali; servono comunque una prova su immagine locale, artefatti di boot e
recupero coerenti, comandi e settori revisionati e approvazione esplicita
prima di modificare tabella o filesystem. Bootloader, ambiente, p6 e altre
aree restano da preservare.
Un secondo POR con cattura `2026-10-19-resize-uboot/` ha fermato il countdown
e letto solo le variabili necessarie: `bootcmd=run bootcmd_radio4g`,
`radio4g_path=/bundles/p4-e49c0872ee18733a/boot`; `bootcmd_radio4g`
carica zImage/initramfs/DTB da `mmc 1:a` e passa l'UUID p10 al kernel.
`bootcmd_rescue` non e definito. Nessun `saveenv`. Il percorso salvato e
stato poi eseguito, con `radio4g-ui: OK` seriale; Home non riconfermata
visivamente in questo POR. All'arresto, un reconnect
Bluetooth ancora attivo ha trattenuto p10 RO per circa due minuti;
terminato il processo, p10 e stata smontata, `tainted=0`, `System halted`.
Il boot RAM indipendente da p10 e stato poi eseguito con l'immagine di
manutenzione nuova. I tre CRC U-Boot di kernel, initramfs e DTB coincidono;
Linux non ha montato alcuna partizione eMMC, `tainted=0`. La cattura e in
`firmware/evidence/serial/2026-10-19-resize-ram-recovery/`. L'audit RAM
ha riconfermato CID e 15.269.888 settori, i tre settori MBR/EBR interessati
con SHA-256 identici alla copia host, UUID p4/p10 e filesystem ext4 clean.
`/usr/bin/e2fsck -fn` ha restituito RC0 per entrambe: p10 usa blocchi da
1024 byte, 358400 blocchi, 299944 occupati; p4 usa blocchi da 4096 byte,
1360384 blocchi, 82416 occupati. P10 ha 58456 blocchi liberi, di cui
17920 riservati; p4 ne ha 1277968 liberi. `resize2fs -P` su p10 indica
358400 blocchi come minimo stimato, quindi non sostiene una riduzione in
sede; la migrazione proposta e una crescita. La shell RAM dispone delle
quattro utility ARM statiche e di `radio4g-rx` per trasferimenti XMODEM.

La proposta DOS/MBR e stata applicata **solo a un'immagine locale**: i sette
settori catturati sono in
`firmware/ui-prototype/release-layout-offline/table-2gib-v2/` (prima SHA-256
`586d293650ec2b921626ec2caad5989f19b0e5b5a672292de7d89e8d64defcab`,
dopo `e60fd89c9b45887cde9b0f8077bd6875b1157a6e597b450a7b8b96c72bfe9457`).
Solo tre settori cambiano: MBR LBA 0 (p3 e p4), EBR LBA 3264512
(link p10), EBR LBA 3270656 (dimensione p10). La simulazione `sfdisk`
riconosce tutte le dieci partizioni e la tabella inversa torna identica
al catturato. Una seconda simulazione su loop ext4 sintetico ha preservato
un file p10 dopo la crescita, ricreato p4 e riportato p10/table alla
geometria iniziale; i dati p4 precedenti non sono recuperati. Una prova
piu severa con p10 sintetico da 350 MiB occupato per 250 MiB ha confermato
la crescita a 2 GiB e la lettura dei file vecchi; dopo aggiunta e rimozione
di altri 26 MiB, `resize2fs` ha rifiutato il ritorno a 350 MiB (minimo
415591 blocchi). La procedura inversa non puo dunque promettere una
riduzione in sede di p10: deve prevedere ricreazione e reinstallazione
dei payload host, con perdita dei dati p10 privi di backup. La ricreazione
locale a 350 MiB con payload v15 host, UUID originale, hash ed `e2fsck`
ha passato; su ext4 da 2 GiB anche staging del ponte, symlink, scambio
atomico ARM delle due directory boot, hash dopo lo scambio ed `e2fsck`
hanno passato. Sono simulazioni host/QEMU, non boot ARM live.

| Voce | Prima: start / settori / fine inclusa | Dopo proposto: start / settori / fine inclusa |
| --- | --- | --- |
| p3 estesa | `81920 / 3915776 / 3997695` | `81920 / 7393280 / 7475199` |
| p10 ext4 | `3272704 / 716800 / 3989503` (350 MiB) | `3272704 / 4194304 / 7467007` (2048 MiB) |
| intervallo p10-p4 | `3989504..3997695` (4 MiB) | `7467008..7475199` (4 MiB) |
| p4 ext4 | `3997696 / 10883072 / 14880767` (5314 MiB) | `7475200 / 7405568 / 14880767` (3616 MiB) |

P10 conserva l'inizio e il filesystem va **ampliato** dopo la nuova tabella;
p4 cambia inizio e deve essere **ricreata** nella nuova posizione. Cambiare
solo la voce MBR non sposterebbe il filesystem p4. P1, p2 e p5..p9 mantengono
start/size; la fine p4 e il disco restano invariati. Prima di scritture live
sono stati completati il controllo ext4 a filesystem smontati e il boot RAM
di manutenzione. L'utente ha rinunciato ai backup esterni e accetta la perdita
dei contenuti p4: la simulazione inversa ripristina la geometria e non i dati
p4. P10 verra conservata per crescita in loco, ma senza immagine esterna non
esiste una garanzia di recupero dei dati in caso di guasto o interruzione.

Sono pronti offline quattro strumenti ARM statici e2fsprogs 1.47.4
(`e2fsck`, `mke2fs`, `resize2fs`, `dumpe2fs`), provati in QEMU ARM su un ext4
sintetico. L'immagine RAM di manutenzione conserva kernel/DTB v15 e aggiunge
solo questi strumenti; avviata senza `radio4g.uuid` non monta p10. La build
host del profilo `proposed-2gib` ha superato i due test mirati di identita
p4 e persistenza; non sostituiscono il boot ARM con la nuova tabella. La build
di avvio compatibile `p4-497eb99b5e6c3249`, in
`firmware/ui-prototype/storage-maintenance/bridge-bundle-v3/`, deriva da
una copia del sorgente v15 (commit `d5063b4`), aggiorna CID/UUID e i
controlli esatti p10/p4, marker `radio4g-u28a-v2-2gib`, UI, Camera e
Microfono. Il suo initramfs SHA-256 e
`d895d03ce10fa781f97c87717088f4c76651c86185a3cc63bcd14337492ea91e`;
il tar seriale da 26.164.601 byte ha SHA-256
`31b4a7efb7edb14a02daf2e51ff9c0ed3aa3e2f6be74cfde82ebf00324ea3e7f`.
Non e installato ne qualificato live. L'ultimo bundle YouTube6/scroll7
originale resta invariato e non viene collaudato in questa fase. V15
originale non e un rollback avviabile sulla geometria proposta: resta
necessaria la procedura inversa con tabella, p10 ridotta e p4 ricreata.

**Piano di scrittura approvato ed eseguito.** La sorgente
`table-2gib-v2/after.bin` ha 7 settori nello stesso ordine della copia
`before.bin`: LBA 0, 81920, 2181120, 3231744, 3250176, 3264512,
3270656. Solo gli indici 0, 5, 6 differiscono. L'archivio host dei sette
settori, esterno alla radio, ha SHA-256
`586d293650ec2b921626ec2caad5989f19b0e5b5a672292de7d89e8d64defcab`;
la proposta ha SHA-256
`e60fd89c9b45887cde9b0f8077bd6875b1157a6e597b450a7b8b96c72bfe9457`.
L'utente ha rinunciato al backup esterno della user-area e di p4/p10.
Nessun dato p4 e nessuna preferenza p10 senza copia potra essere promesso
nel recupero; boot areas, p6 e settori non elencati restano intatti.
Letture SHA-256 RAM prima delle scritture, da ripetere a fine lavoro:
boot0/boot1 ciascuna
`f9c8b35f7002924d7b5cf21abbf0031d34404a5670717749403ec4b31bf17d16`,
p6 `860330c93bb15cc00311f049370c76260371b9753467cd6658383a8258046f54`;
p1 `2d212eb975e61f04dd0b432f6980b732c3aef4e2938f493dd8220c142ecda239`,
p2 `1b28cd03070e68fcc759e0da098786c0fff2754b4839ceb2193cda21812ac434`,
p5 `68a3e63aa857fa740c84b8caf271c37b47a30ebe95800b88d3ca77dc266144f8`,
p7 `9f16935399805cd8516218e4c4b1d95205b9193878a967f091b7fb5813bc4eaa`,
p8 `b69dae56a14d1a8314ed40664c4033ea0a550eea2673e04df42a66ac6b9faf2c`,
p9 `5647f05ec18958947d32874eeb788fa396a05d0bab7c1b71f112ceb7e9b31eee`.

1. In RAM, con cattura COM8 continua, nessun mount e alimentazione stabile,
   ripetere CID, dimensione disco, tutti gli start/size, UUID, `e2fsck -fn`
   e hash dei tre settori prima. Controllare che i boot file v15 nel percorso
   U-Boot salvato corrispondano agli hash attesi. Fermarsi a ogni differenza.
2. Ricevere `after.bin` in `/tmp` via XMODEM e verificarne lunghezza e SHA.
   Scrivere con `dd bs=512 count=1 conv=notrunc` soltanto indice 6 a LBA
   3270656, indice 5 a LBA 3264512 e indice 0 a LBA 0, un comando per volta,
   con `sync` e hash del settore dopo ogni comando. Se una verifica fallisce,
   non procedere automaticamente con altre scritture. Fare `partprobe` e
   controllare p3, p4 e p10 contro la tabella sopra.

   ```sh
   dd if=/tmp/table-after.bin of=/dev/mmcblk2 bs=512 skip=6 seek=3270656 count=1 conv=notrunc
   sync
   dd if=/tmp/table-after.bin of=/dev/mmcblk2 bs=512 skip=5 seek=3264512 count=1 conv=notrunc
   sync
   dd if=/tmp/table-after.bin of=/dev/mmcblk2 bs=512 skip=0 seek=0 count=1 conv=notrunc
   sync
   ```

   Ogni riga `dd` e subordinata alla verifica SHA del settore della riga
   precedente; il blocco non va incollato intero nella console.
3. Con p10 e p4 smontate, eseguire `/usr/bin/e2fsck -fn` su p10, poi
   `/usr/bin/e2fsck -f -p /dev/mmcblk2p10` (fermarsi se segnala riparazioni
   inattese o RC maggiore di 1), quindi
   `/usr/bin/resize2fs /dev/mmcblk2p10`; verificare UUID e 2097152 blocchi
   da 1 KiB con `dumpe2fs`/`e2fsck -fn`. Ricreare soltanto la nuova p4 con
   `/usr/bin/mke2fs -F -q -t ext4 -b 4096 -I 256 -m 5 -L data -U
   436b6660-170a-4ad0-b345-cf950b83b59f -O ^64bit,^metadata_csum
   -E lazy_itable_init=0,lazy_journal_init=0 /dev/mmcblk2p4` e controllare
   UUID, 925696 blocchi da 4 KiB ed `e2fsck -fn`. L'inizio p4 cambia:
   nessuna copia sovrapposta e nessuna lettura dei vecchi dati dopo questa
   fase.
4. Ricevere in RAM `bridge-bundle-v3.tar.gz` (26.164.601 byte, SHA-256
   `31b4a7efb7edb14a02daf2e51ff9c0ed3aa3e2f6be74cfde82ebf00324ea3e7f`),
   estrarre e verificare tutti i file con `SHA256SUMS`. Montare p10 RW in
   manutenzione; conservare ogni directory preesistente. Preparare
   `/persist/bundles/p4-497eb99b5e6c3249/{boot,app}` con trio e release UI
   `9e4791b1460f7a551f6bac5d712d801db4a713d11006c06502fc95df296050bd`,
   link `current`/`previous`, verificando copie e spazio prima di pubblicare
   la directory. Pubblicare `radio4g-u28a-v2-2gib` come marker soltanto dopo
   lo staging completo. Su p4 creare `/radio4g/v1/camera` e
   `/radio4g/v1/microphone` vuote, con permessi coerenti.
5. Scambiare atomicamente le directory `boot` fra il percorso U-Boot salvato
   `p4-e49c0872ee18733a` e la candidata con il `boot-exchange` ARM verificato
   per hash; il vecchio trio resta nel bundle candidato. Controllare hash
   post-scambio, `sync`, smontare, `e2fsck -fn`, arrestare e fare POR. Il
   primo boot deve riportare nuova geometria, UUID, mount p10/p4, app ponte,
   Camera/Microfono e persistenza senza eseguire YouTube o acquisizioni non
   concordate. Qualsiasi anomalia ferma la qualifica e fa usare il rescue RAM.

**Inversa distinta:** avviare di nuovo i tre file RAM indipendenti da p10,
controllare CID/tabella e smontare p4/p10. Se p10 e ancora leggibile,
ripristinare il trio v15 al percorso U-Boot salvato e il marker precedente;
non affidarsi comunque a una riduzione in sede. Ricreare sul dispositivo
ancora grande un filesystem p10 di **358400 blocchi da 1 KiB**, con UUID
originale (`/usr/bin/mke2fs -F -q -t ext4 -b 1024 -I 256 -m 5 -L
uppylite -U 0d52e73e-cf1f-43d0-a574-ae29aab6fb90 /dev/mmcblk2p10
358400`), e reinstallare da host il payload v15 verificato nel
percorso `p4-e49c0872ee18733a`, quindi ripristinare i tre settori `before`
in ordine inverso, con `sync`, hash e `partprobe` a ogni passo. Ricreare p4
alla posizione/dimensione precedente con UUID originale e directory dati
vuote, controllare filesystem e boot v15 da POR. La prova locale di
ricreazione p10 a 350 MiB ha passato hash payload e `e2fsck`; non prova il
boot ARM finale e non recupera i dati rinunciati. Se il percorso v15 richiede
altri file p10 non presenti nel payload host, il gate di boot deve restare
aperto fino alla loro identificazione.

**Esecuzione autorizzata del 19 ottobre, prima del POR di qualifica:** l'utente
ha approvato il piano. Nel Linux di manutenzione RAM, CID, dimensione,
filesystem smontati, `e2fsck -fn` RC0 e hash originali dei tre settori
coincidevano. `after.bin` e `before.bin` sono stati trasferiti e verificati
in RAM. I soli LBA 3270656, 3264512 e 0 sono stati scritti uno alla volta,
con `sync` e SHA-256 atteso dopo ciascuno; `partprobe` ha riconosciuto p10
`3272704/4194304`, p4 `7475200/7405568` e le altre partizioni invariate.
Il primo `resize2fs` non ha scritto: l'orologio RAM era al 1970 e l'ultimo
`e2fsck` registrato dal filesystem al 2018. Dopo avere impostato solo l'ora
volatile al 19 ottobre 2026, `e2fsck -f` RC0 ha aggiornato la data e
`resize2fs` RC0 ha portato p10 a 2097152 blocchi da 1 KiB, UUID invariato.
P4 e stata ricreata a 925696 blocchi da 4 KiB con UUID originale e directory
`/radio4g/v1/{camera,microphone}` vuote; entrambi gli ext4 passano
`e2fsck -fn` RC0.

Il trasferimento seriale del ponte e stato riavviato a 460800 dopo aver
scartato in RAM un tentativo incompleto a 115200. Archivio completo SHA-256
`31b4a7efb7edb14a02daf2e51ff9c0ed3aa3e2f6be74cfde82ebf00324ea3e7f`.
BusyBox `tar` non supporta `-z`; l'estrazione RAM e riuscita con
`gzip -dc | tar -xf -`. Per `sha256sum -c` e servita una copia RAM del
manifesto con CRLF normalizzati: tutti e sette i file sono `OK`. Lo staging
mirato ha pubblicato `p4-497eb99b5e6c3249`, marker
`radio4g-u28a-v2-2gib`, link `current/previous` e catalogo DAB conservato;
`STAGE_RC=0`. Lo scambio atomico delle due directory boot ha restituito RC0:
il percorso U-Boot salvato contiene initramfs ponte SHA-256
`d895d03ce10fa781f97c87717088f4c76651c86185a3cc63bcd14337492ea91e`,
la candidata conserva quello v15 originale
`0ee67f251c887ac6896389acbf6649847d275dd83b21d82728a3c2043ee911ce`.
P10 dopo staging: 1605488 KiB disponibili. P4/p10 smontate e pulite,
hash di boot0/boot1 e p1/p2/p5..p9 invariati, tre settori modificati con
hash proposti. `sync; halt -f` ha prodotto `System halted`. Catture e
manifesti SHA-256 sotto `firmware/evidence/serial/2026-10-19-resize-ram-recovery{,-fast,-460800}/`.
Il primo POR di qualifica ha caricato il trio dal percorso U-Boot salvato,
Linux ha riportato `U28A_STORAGE /dev/mmcblk2p10 read-only`,
`RADIO4G_MEDIA_P4 readonly`, `radio4g-ui: OK`, Camera `safe=1` senza scatti;
processo UI dalla release ponte. CID, start/size, UUID, marker e mount RO
coincidono; `tainted=0`. `df -k`: p10 1605488 KiB disponibili, p4
3369404 KiB. Due file dedicati di prova, uno per volume, sono stati scritti
con remount RW mirato, hash verificato, `sync` e ritorno RO. Lo shutdown
ha inizialmente trovato p10 RO occupata da un helper Bluetooth della UI;
terminato il processo, p10 e p4 sono state smontate, `tainted=0`, e
`sync; halt -f` ha prodotto `System halted`. Il secondo POR ha di nuovo
caricato il ponte, montato p10/p4 RO e avviato UI e servizio Camera.
La rilettura ha confermato SHA-256 dei file di prova: p10
`fbe6f2a67aa18a1423d002b1989ead75553247ae0fe9ebb71ca448a24e2c04d2`,
p4 `897cd0b574e0c56df7d59e4b4df8debb47ea6bc5658618e46bd0a51eabed026b`.
Spazio dopo POR: 1605487 KiB p10, 3369400 KiB p4; UUID, marker,
geometria e `tainted=0` invariati. I due file di prova rimangono come
evidenza identificata, senza sostituire o cancellare dati preesistenti.
La vista fisica di Home non e stata riconfermata.
Nessun playback YouTube, scatto o WAV; Camera e Microfono non ricevono una
qualifica funzionale da questa prova. Il gestore release host non e stato
integrato nel boot ARM. Il rescue RAM indipendente da p10 e stato provato
anche **dopo** la migrazione: da U-Boot a 115200 8N1, kernel, initramfs e
DTB sono stati caricati in RAM e verificati con CRC32 rispettivamente
`ffde9e30`, `ca8a42e6`, `aa56399d`. U-Boot ha rifiutato
`setenv baudrate 460800` come non supportato; nessun `saveenv`. Il boot
`rdinit=/init` senza UUID persistente ha mostrato `U28A_RESCUE no persistent
UUID requested`. CID `150100384753443452137d1358903400`, disco
`15269888` settori, p10 `3272704/4194304`, p4 `7475200/7405568` e p6
`2183168/1048576` letti dal sysfs. `blkid` ha confermato gli UUID p10/p4;
`/proc/mounts` conteneva solo rootfs, proc, sysfs, devtmpfs, devpts e
debugfs, nessun volume eMMC. `e2fsck -fn` ha completato senza errori su
entrambi gli ext4; `tainted=0`. `sync; halt -f` ha arrestato il rescue.
La prova non ha modificato p6 o montato i filesystem eMMC.
Il POR fisico successivo ha ripreso l'autoboot dal percorso U-Boot salvato:
kernel, initramfs ponte e DTB caricati da eMMC; `U28A_STORAGE` e
`RADIO4G_MEDIA_P4 readonly`, `radio4g-ui: OK`, Camera `safe=1`. In shell,
CID, start/size e marker `radio4g-u28a-v2-2gib` coincidono. P10 e p4 sono
montate `ro`, rispettivamente `/persist` e `/data`; disponibili 1605487
e 3369400 KiB, `tainted=0`. La radio e rimasta avviata nel ponte; la
vista fisica di Home non e stata riconfermata. Cattura finale e manifesti
SHA-256 in `firmware/evidence/serial/2026-10-19-resize-bridge-boot-retry/`.

Nella prima fase offline del 19 ottobre sono stati preparati ampliamento p10
e gestione di almeno tre release, prima dei POR di audit riportati sopra.
Artefatti revisionabili in
`firmware/ui-prototype/release-layout-offline/final/`; sorgenti in
`tools/prototype-ui/persistent/releases/`. Repair5 e i suoi manifesti restano
immutati. L'audit live ha preceduto la scelta definitiva e il ridimensionamento.

**Dimensionamento corretto: raccomandati 2 GiB; 1 GiB resta alternativa.**
La prima stima da 1 GiB contava tre release complete ma non tutto il picco
transazionale. Tre release da conservare piu una quarta in ingresso, con
runtime tutti differenti, richiedono circa 886,4 MiB usando un budget di
36 MiB per boot/app e 185,6 MiB per runtime. Con 128 MiB di riserva e 32 MiB
per recupero esterno al gestore si arriva a circa 1046,4 MiB, prima degli
ulteriori vincoli ext4. Quindi 1 GiB non garantisce questo caso. Con runtime
condiviso il consumo scende molto, ma non va imposto un aggiornamento che
elimini il rollback per fare spazio. Il gate usa spazio disponibile reale,
non la sola dimensione nominale; la riserva non e occupabile dallo staging.

Geometrie **proposte**, in settori da 512 byte, non una tabella da scrivere:

| Elemento | Attuale osservato | Proposta 1 GiB | Proposta 2 GiB |
| --- | --- | --- | --- |
| p10 start | 3272704 | 3272704 | 3272704 |
| p10 settori | 716800 | 2097152 | 4194304 |
| p4 start | 3997696 | 5378048 | 7475200 |
| p4 settori | 10883072 | 9502720 | 7405568 |
| p4 dimensione | 5314 MiB | 4640 MiB | 3616 MiB |

In entrambe le proposte restano 8192 settori (4 MiB) fra p10 e p4 e fine
p4 esclusiva 14880768. P10 cresce di 674 o 1698 MiB. UUID p10/p4 da
preservare, CID invariato; bootloader, p6 e altre partizioni dati fuori
perimetro. P10 e numerata 10: se la tabella e DOS, occorre verificare e
probabilmente estendere anche il contenitore extended e la catena EBR,
senza cambiare le altre partizioni logiche. La sola aritmetica sopra non
dimostra che la migrazione sia eseguibile. Ridurre ext4 alla fine di p4
non sposta il suo inizio: non basta per liberare spazio adiacente a p10.

**Contratto del gestore preparato.** `manager.py` usa uno store locale con
`objects/<sha256>`, `releases/<id>.json` e un unico `state.json` atomico.
Ogni manifesto vincola identita, profilo geometrico, API v2 e hash/dimensione
di kernel, DTB, initramfs, UI e runtime. L'importatore `prepare.py` verifica
prima i manifesti del bundle e il runtime esterno; non estrae tar arbitrari
e non modifica la release sorgente. Oggetti gia presenti verificati e
riusati; una nuova versione Chromium riceve un nuovo hash, senza sovrascrivere
quella del rollback. Il numero di release e il numero di runtime sono distinti.

Attiva, precedente, candidata e tutte le release pinned sono protette. Anche
senza candidata la pulizia conserva almeno tre release registrate, se presenti;
una quarta puo essere necessaria durante l'aggiornamento. Candidate occupata:
staging rifiutato finche non e promossa o rifiutata esplicitamente. Promozione
con riferimento SHA-256 a una ricevuta di qualifica fornita dall'operatore;
non e una prova automatica di ascolto o boot. Rollback verifica tutti gli
oggetti della precedente. Rifiutare una candidata non cancella i suoi file.

Scritture sotto lock esclusivo, temporanei, fsync file/directory e rename;
il registro cambia solo dopo oggetti e manifesto verificati. Interruzione
prima del commit lascia release protette immutate e oggetti orfani ispezionabili.
`gc-plan` verifica le release e produce elenco/hash da approvare; `gc` rifiuta
un piano obsoleto, mantiene minimo tre release e pins, rimuove prima i
riferimenti dal registro e poi gli oggetti irraggiungibili. Nessuna pulizia
automatica o esterna allo store. V15 originale resta conservata separatamente,
fuori dalla pulizia del gestore; non e falsamente convertita in una release API v2.

**Limite esplicito:** questa e un'implementazione host POSIX/WSL collaudata su
file, non ancora un servizio installabile sulla radio. Rifiuta percorsi
`/persist`, `/data`, `/dev`, `/proc`, `/sys` e l'esecuzione rilevata sul target.
`promote`/`rollback` cambiano solo il registro locale, non U-Boot. `export`
produce un albero di revisione marcato `OFFLINE-NOT-BOOTABLE`. L'adattatore
target (identita/geometria osservata, servizi fermi, mount transazionale RO/RW,
boot temporaneo e qualificazione prima della selezione persistente) resta
subordinato all'audit. Non dipendere dal Python interno al sandbox Chromium
per il recupero del sistema. Lo store importato reale e marcato `legacy-350m`:
non si rende repair5 compatibile con la nuova geometria cambiando un'etichetta.

Verifiche offline: 14 test host con release distinte, riuso runtime, minimo
tre versioni, pin, rollback, identita/geometria/API errate, sorgente corrotta,
spazio insufficiente, lock/symlink, piano GC obsoleto e fault prima del commit,
dopo oggetti/manifesto e durante GC. Sono fault software, non tagli di
alimentazione o guasti eMMC. Importazione del vero repair5 e verifica dei
suoi cinque componenti riuscite; nessuna promozione del candidato reale.
`layout.py` controlla aritmetica e budget; `audit_plan.py` verifica una
trascrizione JSON dell'audit, collisioni, capacita e contenitore DOS, e
restituisce sempre un piano non eseguibile. Non certifica da solo la
completezza della trascrizione o la dimensione minima del filesystem.

Comandi host riproducibili, da WSL nella root repository:

```sh
python3 tools/prototype-ui/persistent/releases/test_releases.py
python3 tools/prototype-ui/persistent/releases/layout.py --mib 2048
python3 tools/prototype-ui/persistent/releases/manager.py \
  --root firmware/ui-prototype/release-layout-offline/final/store verify
python3 tools/prototype-ui/persistent/releases/manager.py \
  --root firmware/ui-prototype/release-layout-offline/final/store gc-plan
```

**Piano live successivo, da revisionare dopo l'audit:**

1. Cattura seriale e POR per confermare v15 salvata. Inventario read-only con
   `audit-disk.sh`: identita, tutti gli start/size, tipo tabella, fdisk/sfdisk,
   UUID, feature ext4, mount e spazio. Nessun mount aggiunto dallo script.
   Registrare separatamente in U-Boot solo le variabili necessarie
   (`radio4g_path`, `bootcmd`, `bootcmd_radio4g`), senza saveenv. Tool mancanti
   o tabella incompleta sono informazioni da acquisire, non permesso di procedere.
2. Conservare raw MBR e tutti gli EBR oppure header/array GPT, boot areas e
   ambiente nelle loro posizioni accertate. Backup esterni verificati di
   p10 e p4 con tutti i contenuti Android e archivi; preferibile immagine
   completa user-area prima delle modifiche. Trasporto e tempi da scegliere
   in base all'audit: RAM eMMC stessa non sono backup indipendenti. Verificare
   hash, metadati/file e una prova di ripristino su immagine locale; annotare
   settori e hash delle aree da preservare, compresa p6.
3. Da RAM con filesystem coinvolti smontati: verificare filesystem, minimo
   riducibile e feature, spazio del backup e stabilita dell'alimentazione.
   Scegliere piano concreto fra spostamento verificato e ricostruzione/ripristino
   p4; non eseguire una copia sovrapposta improvvisata. Presentare esattamente
   tabella prima/dopo, modifiche al contenitore e procedura inversa prima
   della prima scrittura. Nessun comando distruttivo e generato dai tool offline.
4. **Prima della migrazione** preparare e verificare una build che accetti la
   geometria scelta in UI, Camera, Microfono e script di mount/staging/check.
   `geometry-contracts.json` elenca 40 riferimenti correnti, inclusi builder
   e test storici: non sostituirli tutti indiscriminatamente. Le baseline
   RAM e i bundle conservati restano congelati. V15 originale e repair5
   controllano start/size vecchi: un boot Home non prova persistenza/p4 dopo
   resize. V15 byte-identica rimane rollback del disco originale, tramite
   ripristino della geometria e dei backup; serve un recupero separato e
   qualificato per la geometria nuova. Non allentare i controlli d'identita.
5. Solo con piano confermato e recupero pronto: migrazione, verifica tabella,
   filesystem e hash delle aree preservate; boot temporaneo senza saveenv.
   Collaudare tre release, aggiornamento/rifiuto/rollback, runtime condiviso
   e differente, preferenze, foto/WAV e riapertura dopo POR. Arresto con sync,
   smontaggi e stato sicuro. Il nuovo layout non promuove Browser/DAB/CD.

Confidenza alta sui test dello store e sui calcoli; fattibilita/tempi della
migrazione dipendono da tabella completa, contenuto attuale p4 e recupero.
Primo discriminante minimo: audit read-only del disco reale, senza ridimensionare.

### YouTube6 con barra laterale: scroll7 offline

**Variante nuova geometria, 19 ottobre:** l'originale sotto
`v1-browser-r8-scroll7/` resta invariato. La variante revisionata offline e
`firmware/ui-prototype/v1-browser-r8-scroll7-2gib-reviewed/`, ID
`p4-e26bcf787feff28d`; la prima bozza locale `v1-browser-r8-scroll7-2gib/`
non va trasferita. Payload 35.091.449 byte, SHA-256
`74f6d325f72e47f78cc6990db7939f50f01dd27498e678a7576d332b0b8b181c`;
initramfs SHA-256
`f298a14d9ec1e779e3e2701fbf1c1ff1dfad7433c85ee57fcce179fa0047bdd9`.
Due build ARM con profilo `proposed-2gib` coincidono; il packager ha prodotto
due payload byte-identici. Il confronto con l'initramfs scroll7 originale
trova solo otto voci cambiate: boot, installazione, inventario/check,
mount p4 e i tre binari UI/Camera/Microfono. QEMU conferma la stessa
identita incorporata nei tre binari; manifesti, archivio e sintassi shell
passano; la suite host nello stesso profilo ha 57/57 test superati.
Runtime Chromium gia su p10 verificato live per SHA-256
`7687a1f2906e2cd5d638703323d70b24db733d302b8ebb6a5a511d5bbf5d9f56`;
lo staging ne richiede l'hard link verificato. Test host e QEMU non
qualificano il boot o le funzioni ARM sulla radio.

Preflight read-only con cattura COM8 dopo POR: CID, p10
`3272704/4194304`, p4 `7475200/7405568`, UUID, marker
`radio4g-u28a-v2-2gib`, mount RO e `tainted=0` coincidono. P10 aveva
1605487 KiB liberi. U-Boot ha confermato `bootcmd=run bootcmd_radio4g`
e `radio4g_path=/bundles/p4-e49c0872ee18733a/boot`; il boot ponte e
avvenuto senza `saveenv`. SHA live del suo trio, app ponte e runtime
coincidono con i riferimenti del nuovo bundle. In quel preflight Home fisica
e funzioni scroll7 non erano ancora verificate. Cattura sotto
`firmware/evidence/serial/2026-10-19-scroll7-2gib-live/`.

**Transazione approvata ed eseguita prima della prima scrittura del bundle:** trasferire
il payload a `/tmp` in Linux, verificare SHA host/target e tutti i file;
riconfermare identita, marker, RO, hash ponte/runtime e `df`. Lo script
`stage-p10.sh` richiede spazio libero maggiore di payload installato piu
16 MiB, ferma UI, crea solo la nuova directory bundle p10, verifica copie,
fa sync e riporta p10 RO senza cambiare il boot. Dopo verifica, il tool ARM
`boot-exchange` con `switch-boot.sh activate` scambia soltanto le due
directory boot; il percorso U-Boot salvato resta invariato e il trio ponte
resta nello slot candidato. Sync, mount RO, arresto sicuro, POR e qualifica
funzionale separata. `switch-boot.sh rollback` riporta il ponte nel percorso
salvato; se Linux non avvia, usare il rescue RAM indipendente da p10 per
ispezione e ripristino. Nessun backup esterno p4/p10 esiste: i file di prova
e i bundle precedenti restano intatti.

**Installazione autorizzata il 20 ottobre e primo boot osservato:**
l'utente ha approvato la transazione. COM8 a 460800 ha trasferito in `/tmp`
35.091.449 byte; SHA-256 host/target e `gzip -t` coincidono, estrazione
RC0 e tutte le 22 voci del manifesto `OK`. Preflight immediato: geometria,
UUID, marker, mount RO, `tainted=0`, trio/app ponte, runtime e i due file
di prova coincidono; 1.605.487 KiB liberi contro 52.200 KiB richiesti.
`stage-p10.sh` RC0 ha verificato temporaneo e directory finale, lasciando
la selezione invariata. Dopo staging: p10 1.569.901 KiB liberi, p4/p10 RO,
runtime condiviso tramite lo stesso inode, file di prova SHA invariati.
`switch-boot.sh activate` RC0 ha messo kernel
`fd190c302155314b4bc0bd10fca71d27578adbbce4653c1abd8032b92999104a`,
DTB `a14368d05a50c91bac13af73a2b6962812b9aea29dbf5bed59e91b6f6764af78`
e initramfs scroll7 nel percorso U-Boot salvato; lo slot candidato conserva
il trio ponte. Dopo lo scambio, SHA di entrambi i trii, RO, `tainted=0` e
GPIO audio/DAB sicuri sono stati osservati. `radio4g-app shutdown` RC0 ha
smontato p4/p10, poi `sync; halt -f` ha prodotto `System halted`.
In questa installazione nessun `saveenv`, scrittura p4/p6 o ClearDB. Dopo POR, U-Boot ha caricato
kernel e initramfs nuovi dal percorso salvato; Linux ha montato p10/p4 RO,
verificato il runtime e avviato `radio4g-ui: OK` dalla nuova app. Il carico
dell'initramfs in U-Boot ha impiegato 83.778 ms. CID, geometria, UUID, marker,
mount RO e `tainted=0` sono stati riconfermati; p10 ha 1.569.901 KiB liberi,
p4 3.369.400 KiB. L'utente ha visto Home leggibile e touch funzionante.
UI, Camera e Microfono riportano la nuova identita; `UI --storage-check`
segnala `RADIO4G_MEDIA_READY 1`, senza qualificare foto o WAV. La cattura
del boot e sotto `firmware/evidence/serial/2026-10-20-scroll7-2gib-boot/`.

Con UI ferma, i probe Browser `pipe` e `local` sono riusciti: Chromium pronto,
frame locale renderizzato e cleanup con zero processi residui. Il probe
`light` prima del Wi-Fi ha terminato `unreachable` dopo 161 s, senza crash,
con cleanup e mount RO; non discrimina un difetto Browser con rete assente.
La UI ha poi connesso Wi-Fi con IP `10.55.59.28`, DNS e ora affidabile da NTP;
il salvataggio preferenze risulta committed. Scansione FM interrotta:
`FM_SCAN_CLEANUP safe=1`; la ricezione audio e stata poi verificata nella
prova manuale sotto. Le funzioni sono qualificate solo dove riportato un
risultato live; il rollback al ponte resta non eseguito live.
Prima prova YouTube dalla UI con rete e NTP attivi: il frame appare, ma
l'utente osserva il messaggio «pagina lenta, puoi attendere o tornare
indietro» prima che i contenuti siano navigabili. Il messaggio e emesso
dopo 30 s di caricamento, senza abortire la pagina. Il renderer Chromium resta
attivo, la RAM disponibile e ampia e `tainted=0`. In seguito la UI ha
mostrato `Pronto`; l'utente ha visto il consenso YouTube, ha usato lo scroll
e ha chiuso il consenso salvando le preferenze. I contenuti erano ancora in
caricamento: questo qualifica lo scroll sulla pagina consenso, non i risultati
YouTube o il video. La pagina si e ridimensionata da quattro a due video,
ha mostrato «Cerca qualcosa», poi Browser si e chiuso senza input secondo
l'utente. La UI e tornata alle Impostazioni con touch e Wi-Fi funzionanti;
`WEB_CLEANUP safe=1 failed=0 cancelled=1`, nessun Chromium residuo,
p4/p10 RO e `tainted=0`. Il motivo della chiusura non emerge dai log normali;
la seconda apertura diagnostica e descritta sotto. YouTube6 fallisce
il gate live di sessione continua; scroll7 e riuscito sulla sola pagina
consenso e non e ancora qualificato su risultati lunghi.
La seconda apertura con `RADIO_BROWSER_DIAGNOSTICS=1` ripete la chiusura
spontanea, ancora poco dopo un ridimensionamento visivo. La diagnostica
riporta un timeout isolato `Runtime.evaluate`, poi frame/ACK ancora attivi,
infine `BROWSER_BRIDGE_FAILURE type=ProtocolError` e
`BROWSER_NAMESPACE_EXIT status=256 interrupted=0`. `memory.events` mostra
`oom=0`, `oom_kill=0`; cleanup audio sicuro, zero processi residui, mount RO
e `tainted=0`. Il tipo preciso di errore di protocollo resta sconosciuto:
la possibile saturazione degli ACK di frame e un'ipotesi, non un risultato.
Il probe YouTube isolato dopo stop UI ha perso il Wi-Fi e ha restituito
`unreachable`, dunque non e un test YouTube valido. UI normale ripristinata
con `radio4g-ui: OK`.
Sul percorso FM, dopo il ripristino UI, il T4B ha confermato la sintonia
manuale a 90,7 e 101,8 MHz e una ricerca a 101,9 MHz; codec 48 kHz e
amplificatore sono entrati in funzione. L'utente conferma audio reale dagli
speaker e manopola volume funzionante; Stop funziona e le linee sono tornate
sicure. DAB da catalogo, senza ClearDB: `DAB_START index=3`,
poi NAK T4B `status=3 nak=fe` nello startup e `FM_STEP_FAILED` al passo 10.
L'utente vede prima «sintonia in corso» e poi «Errore DAB», senza audio:
gate DAB fallito. Cleanup audio sicuro e `tainted=0`.
CD sulla nuova radio: TOC di 14 tracce, Play delle tracce 1 e 4,
audio reale dagli speaker confermato dall'utente; cambio traccia con
`CD_CLEANUP safe=1`. `CD_EJECT ok=1` e cassetto espulso secondo l'utente.
Le successive letture TOC con vassoio vuoto falliscono a `drive_status=2`,
coerente con Eject; p4/p10 RO e `tainted=0`.
MicroSD sulla nuova radio scroll7: exFAT RO (`block_ro=1`), indice di
54 file senza scarti, WAV PCM 48 kHz avviato; l'utente conferma indicizzazione
e audio dagli speaker. `U27_PREFERENCES_SAVE committed=1` osservato;
ricarica delle preferenze dopo POR verificata come `loaded=1`, valori singoli
non confrontati. Stop del WAV ha
poi dato `SD_AUDIO_CLEANUP safe=1 failed=0`.
Nel POR successivo un MP3 microSD di 30 s a 48 kHz stereo ha prodotto
`SD_DECODE_END ok=1 frames=1440000`; l'utente ha ascoltato tutti i 30 s
dagli speaker e conferma Stop. Il successivo `item=3` ha invece dato
`SD_DECODE_END ok=0 frames=0`, cleanup sicuro `failed=1`; tipo file e
messaggio UI non identificati. MP3 qualificato per il primo file soltanto.
Camera: OV5640 configurato per VGA 640x480; anteprima visibile secondo
l'utente e ritorno alla UI reattivo, senza scatto in questa prima prova.
L'utente ha poi autorizzato una foto e un WAV su p4, senza backup esterni.
Preflight: CID/geometria/UUID/marker attesi, directory Camera/Microfono vuote,
3.369.400 KiB liberi, file di prova SHA invariato, p4 RO e `tainted=0`.
Il primo scatto ha catturato i frame, ma il salvataggio ha fallito:
`CAM_SAVE_RESULT id=1 stage=space ok=0 errno=17`; nessuna foto creata,
p4 di nuovo RO, `tainted=0`. Causa nel controllo `mkdir_private`: le
directory genitrici `/data/radio4g` e `/data/radio4g/v1` sono root `0755`,
mentre richiede `0700`; Camera e Microfono sono gia root `0700` e vuote.
Per il gate di arresto approvato, prova p4 sospesa prima del Microfono.
L'utente ha approvato la correzione mirata: dopo nuova identita e SHA,
`chmod 0700` su `/data/radio4g` e `/data/radio4g/v1` e riuscito (RW breve,
`sync`, ritorno RO). Il file di prova conserva lo SHA, le directory dedicate
restano vuote e `tainted=0`. Il servizio Camera richiede POR per nuovi scatti.
`radio4g-app shutdown` RC0 ha smontato p4/p10, poi `sync; halt -f` ha
prodotto `System halted`. Il POR di verifica seguente e descritto sotto.
Il POR successivo ha riavviato scroll7 dal percorso U-Boot salvato; identita,
geometria, UUID, marker, mount RO, `tainted=0` e SHA del file di prova
coincidono. Le due directory genitrici mantengono `0700` e
`U27_PREFERENCES loaded=1`. Il nuovo scatto `00000001` ha dato
`CAM_SAVE_RESULT stage=record-verify ok=1 errno=0`; quattro file p4
(record, raw, first, thumbnail) hanno SHA verificati, `CAM_LOAD id=1`
riuscito, p4 di nuovo RO. L'utente ha poi confermato la vista in galleria.
L'utente conferma scatto, salvataggio in galleria e visualizzazione della
foto a schermo intero: percorso Camera qualificato fino alla riapertura
nello stesso boot. La persistenza dopo POR e verificata sotto.
Microfono dopo lo stesso POR: registrazione duale J18+J19 di circa 10 s,
`MIC_SAVE_RESULT stage=directory-sync ok=1`, WAV PCM stereo 48 kHz di
1.920.044 byte e sidecar SHA-256 concorde
`b87676a931e375074717152655da603e4c6daabe18a4ea1e078d682d6d235592`.
`MIC_PLAY` e cleanup sicuro osservati; l'utente conferma registrazione e
playback udibili dagli speaker, UI reattiva dopo Stop. La riapertura dopo
POR e verificata sotto. P4 RO,
file di prova SHA invariato, `tainted=0`.
Prima del POR di persistenza, SHA di foto (quattro file), WAV e file di prova
riconfermati identici; Camera `count=1 corrupt=0`, Microfono con cleanup
sicuro. `radio4g-app shutdown` RC0 ha smontato p4/p10 e `halt -f` ha
raggiunto `System halted`, `tainted=0`.
Nel POR successivo U-Boot ha avviato ancora scroll7. Foto `00000001`
(quattro SHA), WAV/sidecar e file di prova p4 hanno SHA invariati; Camera
scansiona `count=1 corrupt=0`, `U27_PREFERENCES loaded=1`, p4/p10 RO,
`tainted=0`. Riapertura visiva della foto e riascolto WAV dopo questo POR
sono riusciti secondo l'utente: foto visibile, WAV udibile e UI reattiva.
Durante la riapertura, `CAM_LOAD id=1` e riuscito ma un tentativo di
anteprima ha dato nel kernel `Runtime PM usage count underflow`, errore
OV5640 reg `3821` e `pipeline start failed -6`; il servizio ha marcato
`Anteprima interrotta: richiesto POR` e poi cleanup `safe=1`. Quindi la
persistenza della foto non qualifica la ripetibilita dell'anteprima dopo POR.
Il WAV e stato riprodotto (`MIC_PLAY`, `MIC_CLEANUP safe=1`) e ascoltato
fisicamente dopo POR. P4/p10 RO, `tainted=0`.
Dopo questo POR la UI FM mostra «Nessuna stazione disponibile» senza una
nuova ricerca; sintonia manuale e audio nel boot precedente restano validi.
Serve una cache persistente FM distinta dalla prova di ricezione corrente;
anche DAB richiede una cache dei servizi con provenienza/freschezza,
senza usare ClearDB. Il catalogo Web gia esiste. Nello stesso boot Web radio
ha decodificato MP3 da 44,1 a 48 kHz e l'utente riferisce che funziona;
audio reale dagli speaker e Stop confermati. `WEB_CLEANUP safe=1 failed=0`
con 1.446.958 frame PCM, nessun decoder residuo, mount RO e `tainted=0`;
lo stream ha alternato ascolto e buffering. Questa prova qualifica la
stazione scelta, non tutto il catalogo.
La sessione live si e chiusa con hash di foto, WAV e file di prova invariati,
`radio4g-app shutdown` RC0, sync, p4/p10 smontate, `tainted=0` e
`System halted`; radio lasciata arrestata, senza nuovo POR. Catture continue
di preflight, trasferimento e boot/collaudi con `SHA256SUMS.txt` sotto
`firmware/evidence/serial/2026-10-19-scroll7-2gib-live/`,
`firmware/evidence/serial/2026-10-20-scroll7-2gib-transfer/` e
`firmware/evidence/serial/2026-10-20-scroll7-2gib-boot/`.

Variante finale **`p4-e97ae35e89e71a16`**, directory
`firmware/ui-prototype/v1-browser-r8-scroll7/`; YouTube6 precedente conservato.
Payload 34.864.575 byte, SHA-256
`e7d323506d2115f378469e90f712361a345899acc3a49df9b2401f916d619459`.
Initramfs SHA-256
`baaad729d53cadf6b1831174b1d39f3b16910f281f67cad1934e8bea053f2260`.
Runtime Chromium esterno, kernel/DTB, default 768 MiB e sicurezza invariati.

Su/Giu eliminati dalla toolbar; scrollbar nativa Chromium larga 48 px nella
fascia destra, con stile coerente e cursore proporzionale al documento.
Trascinamento e click sulla pista; rilascio anche fuori fascia, nessun click
pagina dopo drag. Mosse intermedie accorpate nel bridge per evitare code;
posizione finale inviata prima del rilascio. Nessun polling JS della pagina.
Stile installato a ogni documento; pagine con contenitori speciali, iframe o
shadow DOM possono richiedere adattamenti: YouTube reale resta da verificare.
Su documento senza overflow la pista resta disponibile senza cursore attivo.

La prova tastiera ha rilevato un frame statico mancante dopo resize 216->480:
corretto con stop/start screencast una volta per cambio viewport. Test locale
Chromium: drag su documento crescente, mosse rapide, resize e seconda
navigazione; simulatore LVGL: due aperture/Back, tastiera, drag, crash e cleanup.
Schermate controllate visivamente, 57/57 CTest e test Browser host passati;
due build ARM e confezioni indipendenti confrontate, identita/API e hash
verificati offline. Evidenze e immagini in `v1-browser-r8-scroll7-work/`.
Nessuna connessione o scrittura radio; nessuna qualifica live aggiunta.

Restano i gate YouTube6 sottostanti: rollback v15, capacita p10, staging
revisionato, poi clip locale e YouTube 144/240p. Il collaudo touch della
scrollbar su risultati crescenti, pagina video e tastiera e un gate aggiunto.
Confidenza alta sui casi locali; compatibilita e fluidita YouTube sul target
ancora aperte. Non confondere la nuova UI ARM con la UI byte-identica del
precedente YouTube6: questa variante richiede il proprio bundle coerente.

### Bundle youtube6 offline

Successore di repair5, **`p4-9b7defec28df7251`**, in
`firmware/ui-prototype/v1-browser-r8-youtube6/`; riproduzione indipendente
`v1-browser-r8-youtube6-repro/`, evidenze in `v1-browser-r8-youtube6-work/`.
Preparato il 19 ottobre senza connessione alla radio, installazione o saveenv.
Le directory `*-pre-review` sono intermedie conservate, non candidate finali.

Payload **34.858.735 byte**, SHA-256
`c1dee6a259e4414731cfacf32bf4bd11c895a139543437cf37f35be496d003a7`.
Initramfs SHA-256
`dbd3eb1579b28ee1782dcb078d68b8165a20e61861be025134b756560d47fbce`.
Runtime esterno invariato: 194.609.152 byte, SHA-256
`7687a1f2906e2cd5d638703323d70b24db733d302b8ebb6a5a511d5bbf5d9f56`.
Kernel, configurazione, moduli, DTB, UI ARM e percorsi legacy restano quelli
di repair5. Nel confronto initramfs cambiano solo boot (nuovo riferimento),
launcher diagnostico, `bridge.py` e `cdp.py`. Conservati i fix DAB/CD/preferenze.

- Default **768 MiB**, swap disabilitata e 256 task. Solo launcher diagnostico:
  `RADIO_BROWSER_MEMORY_MIB=768|1024`; nessuna assegnazione illimitata o CMA ridotta.
- Comandi interattivi con attesa risposta limitata; timeout dopo scrittura
  completa distinto da trasporto rotto. Heartbeat browser e avviso pagina
  occupata, senza replay automatico di click/navigazione. Rilascio touch/tasto
  anche dopo timeout; Back/EOF interrompono l'attesa CDP. Errori di trasporto
  e crash restano terminali e attivano cleanup, non retry senza limite.
- JPEG qualita 65 a 1024 pixel, intervallo adattivo 50..500 ms dal consumo UI;
  un solo frame UI pendente, recupero graduale dopo consumer lento.
  `RADIO_BROWSER_FRAME_PROFILE=baseline` nel launcher diagnostico ripristina
  JPEG 75/200 ms per confronto. Nessuna promessa di 20 FPS sul target.
- Home Browser con accesso touch YouTube, senza autoplay. Diagnostica: supporto
  dichiarato MediaSource, decoder/codec riconosciuti, errori media/rete in
  categorie fisse, buffer e avanzamento video, frame/drop, costo base64/pipe
  e presentazione. Nessun URL/token/cookie o messaggio pagina nei log aggiunti.
  `memory.stat`, pressione e `MemAvailable` completano i contatori esistenti.
  Eventi Network/Media non occupano la coda dei comandi; le sonde JS si
  sospendono dopo timeout. Le capacita codec host non qualificano la build ARM.

Verifiche offline: 57/57 CTest, 7 test CDP (incluso flood diagnostico senza
contenuti privati), 11 staging; Chromium host reale con renderer occupato,
click eseguito una volta, ripresa frame e close durante attesa sotto 2 s;
caricamento locale di 33 s con avviso e completamento. Confronto sintetico
host finale: circa 55 ms per frame in diagnostica adattiva contro 206 ms
nel profilo baseline, consumer senza LVGL. Non sono FPS della radio.
Sandbox UID490/userns/seccomp, SIGKILL/riaperture e cgroup vuoto; VP8/Opus e
VP9/Opus con PCM non silenzioso, anche con budget diagnostico 1024 MiB.
TLS autofirmato rifiutato. Due nuove build app ARM indipendenti; kernel/moduli
riusati dai due output repair5 e ricontrollati, non una nuova compilazione
Chromium/kernel. Confezioni byte-identiche e sorgenti archiviati confrontati
col workspace; API/identita ARM e sintassi shell verificate separatamente.

**Qualifica YouTube ancora aperta.** Il payload include
[`youtube-gates.txt`](../../../tools/prototype-ui/browser/youtube-gates.txt):
prima pipe/local, clip controllata in LAN, poi YouTube pubblico senza login
144/240p, ricerca/consenso/Play/seek, almeno tre video, 30 minuti e dieci
aperture/Back; speaker/BT, perdita rete, memoria stabile, AV sync e cleanup.
Confrontare baseline768/adaptive768; adaptive1024 solo se il carico mostra
necessita e margine host adeguato, non per mascherare un timeout senza OOM.
Misurare FPS presentati distinti da quelli decodificati. Confrontare anche
avvio normale/diagnostico: la telemetria ha un costo. MemAvailable sotto
256 MiB persistente e pressione crescente sono criteri prudenziali di stop,
non una riserva di memoria garantita dal codice.

Output grafico diretto Chromium **non implementato**: il nuovo percorso
misura se JPEG/pipe/LVGL e il collo di bottiglia. Se la decodifica locale e
regolare ma la presentazione non raggiunge una UX adeguata, serve un prototipo
separato con contratto display/input, compositor e recupero prima di introdurre
GPU/VPU o sostituire il proprietario LVGL. Non si considera fluido un video
presentato a 5 FPS. Riferimenti: [CDP Media](https://chromedevtools.github.io/devtools-protocol/tot/Media/)
e [screencast Page](https://chromedevtools.github.io/devtools-protocol/tot/Page/).

Primo gate operativo invariato: POR/rollback v15 e inventario p10 RO.
Il nuovo bundle mantiene il layout attuale; **non integra il resize/store**.
Gli ultimi 36445 KiB liberi non bastavano al budget repair5 con riserva;
nessuna liberazione o scrittura autorizzata implicitamente da youtube6.
Confidenza alta sui casi software riprodotti; causa originale dei timeout,
compatibilita YouTube, prestazioni ARM e ascolto sul target non verificati.

### Bundle integrato repair5 offline

Candidata **`p4-6b8315382b3a1006`**, verificata offline in `firmware/ui-prototype/v1-browser-r8-repair5/`,
con seconda confezione indipendente `v1-browser-r8-repair5-repro/` e verifiche
locali in `v1-browser-r8-repair5-work/`. Nessun accesso alla radio in questa
fase, nessun POR, trasferimento, modifica U-Boot o scrittura eMMC.
V15 resta il boot salvato; rollback effettivo ancora da osservare al prossimo POR.

| Artefatto repair5 | Byte / SHA-256 |
| --- | --- |
| Payload | 34.836.802 byte; `c721ac5eea4bb3df443d96bb28d27aae7a067aaa80cc4eeff8584e4314e8ca22` |
| UI ARM | `e24bc448dc264d0c9977d0a15e5cfb3869ec999830df94a086cef21a1fd222e7` |
| Initramfs | `04b36079e726ce78c2b017ac8ee3d0919a080ff8928e709330fe6d5de5ea89d9` |
| Kernel | `fd190c302155314b4bc0bd10fca71d27578adbbce4653c1abd8032b92999104a` |
| Runtime esterno invariato | 194.609.152 byte; `7687a1f2906e2cd5d638703323d70b24db733d302b8ebb6a5a511d5bbf5d9f56` |

Verifiche: 57/57 CTest; 11 test staging con device simulati, incluso riuso
hard link e rifiuto runtime corrotto prima del remount. Due output ARM/kernel
indipendenti, 14 artefatti identici inclusi tutti i quattro moduli; due
pacchetti prodotti dai rispettivi output, 20 file verificati identici.
Identita UI/Camera/Microfono, API v2 sotto QEMU, shell target, preservazione
baseline e sorgenti archiviati confrontati con il workspace. Runtime originale
verificato e mai ricompilato/modificato in questa fase.

Chromium host reale: renderer occupato con browser heartbeat disponibile,
scarto risposta tardiva e recupero; caricamento locale di 33 s con avviso e
completamento; frame/consumer lento, PCM e TLS autofirmato rifiutato.
Sandbox host UID490: video sintetico VP8/Opus, PCM non silenzioso e cleanup.
Il primo test lento ha rilevato un evento della pagina precedente che azzerava
il timer: fix al commit del nuovo documento e test ripetuto passato.
Le confezioni intermedie `*-pre-timer` sono conservate solo come evidenze;
non sono release da proporre. Nessuna misura PC qualifica ARM o ascolto live.

Fix circoscritti:

- Browser: il superamento dei 30 s mostra `Pagina lenta` senza interrompere
  automaticamente il caricamento. Diagnostica con metodo CDP esatto,
  scope browser/renderer e fase write/reply; dopo timeout health vengono
  sospese le sonde JS ripetute. Sandbox, UID490, TLS, API v2, player audio
  e runtime Chromium originale restano invariati.
- DAB: attesa esplicita della cancellazione e del rilascio sicuro della
  scansione FM prima di acquisire UART/T4B; rifiuto se cleanup non confermato.
  Reset/Ready, attese, volume T4B 2, routing e sequenza speaker invariati.
  Nessun ClearDB o AutoSearch automatico aggiunto.
- CD: Eject riapre e alimenta il dispositivo anche dopo TOC fallito, senza
  richiedere un TOC valido; errori distinti per apertura, drive/disc status,
  header ed entry. La causa del TOC live non e ancora identificata.
- Preferenze: conservato `music_tab<=4`; test di rilettura microSD anche in
  un nuovo processo, rifiuto di 5 senza alterare il record e recupero della
  generazione precedente in caso di corruzione. Non equivale a un POR reale.

Le catture con manifesto (60 file verificati, inclusa la precedente verifica
offline) mostrano in DAB ACK Reset/Ready/versione/stereo/volume, NAK `fe`
su Play `1/0`, poi Stop ACK. Il catalogo da 57 nomi caricato da p10 non prova
il database del tuner di questa unita. Il rischio di concorrenza della
scansione e reale nel codice, ma non e dimostrato come causa di quel NAK.
L'antenna FM/Band III e un percorso fisico condiviso: non e un lock software.
Confidenza alta sui difetti software riprodotti; causa RF/database DAB e
causa originaria dei timeout Browser ancora aperte. `oom_kill=0` e picco
211427328 byte non supportano l'attribuzione del fallimento osservato a OOM.

**Piano della prossima sessione, non eseguito:**

1. Cattura prima del POR; lasciare avviare v15 salvata e verificare Home,
   CID `150100384753443452137d1358903400`, UUID p4/p10, boot/app hash e mount RO.
   Questo e il primo gate di rollback, ancora aperto. Nessun rescue Linux p6.
2. Inventario p10 RO con `df -k`, dimensioni bundle e hash runtime installato.
   Staging repair5 supporta hard link del solo runtime verificato in
   `/persist/bundles/p4-dfda89df0e10fa3c/browser/runtime.squashfs`; non altera
   il vecchio file, boot o app. Budget: nuova app+boot+metadati e 16384 KiB
   di riserva. `du` offline system/app/browser = 31516/4160/128 KiB,
   soglia 52188 KiB, superiore di 15743 KiB agli ultimi 36445 KiB liberi.
   Non e una misura del filesystem target dopo estrazione: rileggere `du`/`df`.
   A parita di spazio osservato il gate rifiutera lo staging:
   se il controllo fallisce, fermarsi senza remount/cancellazioni. Qualunque
   liberazione di spazio richiede inventario, conservazione verificata e
   piano separato autorizzato; mai toccare v15, p4, p6 o ridimensionare.
3. Solo dopo revisione e autorizzazione del piano con spazio reale: payload
   in RAM, SHA256SUMS, staging transazionale p10, sync/RO e halt; boot
   temporaneo dai comandi del nuovo pacchetto, senza saveenv.
4. Browser, UI/audio fermi: `radio4g-browser-probe pipe` per pagina locale
   senza screencast/LVGL/rete; poi `local` con screencast e pixel scartati.
   Confrontare Browser.getVersion e Runtime.evaluate, fase timeout, exit e
   cgroup. Solo dopo `light`, quindi UI e YouTube/Play esplicito 144p/240p.
   Confronto normale/diagnostico; audio speaker/BT, volume/mute, perdita BT
   senza fallback, Back e cleanup. Non chiamare rete un timeout renderer.
5. DAB da stato sicuro: verificare scanner rilasciato, Reset/Ready/versione,
   interrogare database tuner senza scansione e confrontarlo col catalogo.
   Play di un indice realmente presente, poi FM->DAB con cleanup osservato.
   Se NAK persiste, conservare prima risposta/stato; nessun retry mutante
   automatico, ClearDB o ricostruzione database implicita.
6. CD: inserito da boot, Refresh e log della prima fase fallita; Eject dopo
   errore senza fd, reinserimento/TOC, ascolto e Stop. Regressione FM/Web/SD,
   Wi-Fi e Web->BT. Camera/scatto e Microfono/WAV richiedono il gate separato
   di scrittura p4, record/sidecar/hash, ascolto e riapertura dopo POR.
7. Selezionare microSD, osservare un commit preferenze riuscito e assenza di
   remount periodici; halt sicuro/POR e rilettura. Verificare cleanup audio,
   MIC Bias, processi, sync/smontaggio e tainted=0; ritorno v15 effettivo.

### Bundle integrato finale offline

**Collaudo persistente sulla nuova radio, 18 ottobre 2026:** dopo autorizzazione
esplicita, COM8 460800 ha trasferito in RAM runtime e payload, entrambi verificati
per SHA-256. `du -sk system app browser` = 31516+4160+190180 KiB;
`df -k /persist` = 262070 KiB disponibili, soglia staging 242240 KiB,
margine 19830 KiB. `stage-p10.sh` RC0 ha verificato copie e rollback v15,
pubblicato `p4-dfda89df0e10fa3c`, restituito p10 RO; 36445 KiB liberi dopo
staging. `sync; halt -f` ha mostrato `System halted`. Al POR, boot temporaneo
senza `saveenv` dal nuovo bundle: CID, UUID p4/p10, hash boot/runtime,
identita UI/Camera/Microfono e API `radio4g-browser-v2` coincidenti; p4/p10
RO e `tainted=0`. La selezione persistente U-Boot resta v15. Rollback
effettivo rinviato dall'utente al prossimo POR; radio ora arrestata.

Browser: Home e `google.com` visibili dopo una prima chiusura spontanea.
YouTube ha mostrato `Caricamento interrotto` e chiuso Browser, senza video
o ascolto qualificati. Riavvio diagnostico `radio4g-app stop` /
`RADIO_BROWSER_DIAGNOSTICS=1 radio4g-app start` RC0: pagina leggera navigata,
`BROWSER_LOAD load_ms=30084.8`, presentazioni iniziali 400-600 ms e poi
129-198 ms (sonde attive). In seguito piu `Runtime.evaluate` scaduti a
circa 2 s, comando CDP `other` scaduto a 30052 ms, worker exit status 1,
`BROWSER_NAMESPACE_EXIT status=256`; picco cgroup 211427328 byte,
`oom_kill=0`, `pids.events max=0`. Nessun processo Browser orfano dopo cleanup.
La causa a monte dei timeout renderer/CDP resta aperta: prossimo test minimo,
stessa navigazione con sonda CDP leggera e codice d'uscita, senza YouTube.

Regressioni sulla stessa radio: FM e Web radio udibili secondo l'utente;
Web MP3 ha prodotto 1163393 frame PCM e cleanup `safe=1`. microSD exFAT RO,
54 file indicizzati, WAV PCM 48 kHz udibile, Stop `SD_AUDIO_CLEANUP safe=1`.
Web verso cuffie Bluetooth udibile. DAB mostra `Errore DAB`; non eseguito
ClearDB. CD audio inserito: nessun TOC, `CD_STATE state=7`, eject fallito
(`CD_EJECT ok=0 errno=0`, worker senza fd aperto). Camera/Microfono non
collaudati nÃ© autorizzati a salvare su p4; SAE/OWE/Enterprise/PPP non provati.
P10 ha mostrato ripetuti remount RW/RO dopo la selezione microSD, con
`U27_PREFERENCES_SAVE committed=0` ogni circa 2 s. Discriminante nel sorgente:
`RADIO_SD=4` ma `preferences_valid()` accettava `music_tab<=3` (confidenza
alta). UI fermata con `radio4g-app stop` RC0; p4/p10 RO, audio sicuro,
`tainted=0`, quindi `sync; halt -f` e `System halted`. Correzione minima
`music_tab<=4` preparata solo nei sorgenti, test host persistente superato;
il bundle installato resta invariato e non e qualificato. Evidenze sotto
`firmware/evidence/serial/r8-new-radio-integrated-{live-20261018,live-20261018-fastserial,boot-20261018}/`.

**Bundle precedente gia collaudato con difetti: `p4-dfda89df0e10fa3c`,
`firmware/ui-prototype/v1-browser-r8-integrated-final/`.** Confezionato due
volte byte-identico il 18 ottobre; finale offline, non promosso live.
Sostituisce offline3 e la confezione intermedia integrated4
`p4-fe7a3e4c52d78ba9`, non destinata al trasferimento. V15 resta installata.

| Artefatto | Byte / SHA-256 |
| --- | --- |
| `payload.tar.gz` | 34.832.196 byte; `76a5aacc1e4def25ecafa4a52434cac695b098ced62da665c4fda870c4ac22d4` |
| UI ARM | `67ce7ae2d1e1aec091df6515135dcd536fba7793b42f5555c20b20689e2aeaef` |
| initramfs | `ccbbe259f8ba369fe29c2545c51a93989fd7a3278de38eda5fb7b00f2d7bae3e` |
| runtime esterno invariato | 194.609.152 byte; `7687a1f2906e2cd5d638703323d70b24db733d302b8ebb6a5a511d5bbf5d9f56` |

Kernel/initramfs, UI, fix identita Camera/Microfono, Wi-Fi r7 e percorsi
legacy sono integrati. Restano invariati DTB, firmware, servizi Camera e
Microfono e init rispetto alla candidata r7 gia preparata per questa radio.
`target.json`, `preservation.json`, `SHA256SUMS` e `TRANSFER-SHA256SUMS`
sono le autorita del pacchetto. Il runtime originale non e duplicato nel
payload: usare quello in `v1-browser-r8/browser/runtime.squashfs`, verificato
contro `browser/runtime-reference.json`. Il runtime e stato poi installato e verificato su p10 nel collaudo del 18 ottobre.
Repair5 ne prevede il riuso verificato, senza duplicarne i 195 MB.

Il Browser ora usa JPEG qualita 75 a 1024 pixel e ACK dopo il refresh LVGL,
con obiettivo 200 ms e nessuna coda di immagini vecchie. La UI conserva
refresh configurato 16 ms: non e una misura del refresh fisico o dei FPS ARM.
Audio acquisito come sorgente esclusiva del player; PCM S16_LE stereo 48 kHz
via FIFO in sola scrittura per Chromium UID490, senza `/dev/snd` nel suo
namespace. Il ricevitore e temporizzato, prebuffer 100 ms, con uscita
esplicita speaker/BT, volume/mute e stato attesa/errore. Perdita BT senza
fallback speaker; Back, stop del player, standby e crash rilasciano Browser,
audio e FIFO. Uscite cablate diverse dagli speaker restano non abilitate.
API app `radio4g-browser-v2` impedisce aggiornamenti UI incompatibili con
ACK e proprieta audio. Sandbox e verifica TLS rimangono attive.

| Gate offline | Comando | Osservazione / limite |
| --- | --- | --- |
| Regressioni | `integrated/verify-host.sh` nella sessione evidenze | 57/57 CTest; dopo revisione, test ownership ripetuto con caso `WEB_FAILED` prima di `AUDIO_STARTED` |
| Flusso video | `test_frame_flow.py --executable <Chromium host>` | 212?214 ms, media 213 ms su animazione locale; UI lenta non accoda frame e continua a ricevere comandi |
| Audio gestito | `browser-pcm-contract`, `test_audio_adapter.py`, `test_audio.py` | PCM, esclusivita, output speaker/BT simulati, perdita senza fallback, volume/mute, cleanup/fault e riapertura; Chromium host reale produce PCM non silenzioso, nessun ascolto hardware |
| Video + sandbox | `test-isolation.sh`, variante `headless` | Video sintetico VP8/Opus 320x180 di 8 s, 120 frame decodificati, 0 dropped dichiarati dal browser, 37 immagini consegnate, PCM non silenzioso, UID490 e cleanup; non e YouTube e non e ARM |
| UI e TLS | simulatore `--browser-test` con `RADIO_BROWSER_TEST_AUDIO_LEASE=1`; `test_tls.py --online` | Due aperture/Back, tastiera, crash e rilascio sorgente; certificato pubblico accettato e autofirmato rifiutato |
| Riproduzione / confezione | `integrated/package.sh`, `verify-build-reproduction.py`, `verify-r8.py`, `verify-v1.py` | Due build ARM/kernel/moduli e due payload identici; identita dei tre binari, dipendenze runtime, archivio sorgenti e procedure verificati offline |

I primi tentativi del test video avevano il tocco fuori dal pulsante Play:
telemetria `paused=1,time=0,ready=4` ha discriminato un difetto della fixture,
non una causa del precedente crash YouTube. Corrette le coordinate assolute,
il video termina a 8,008 s. I log falliti restano conservati. Nessuna
attribuzione nuova alla causa della morte Chromium osservata il 17 ottobre.

Ricerca tecnica: [screencast CDP](https://chromedevtools.github.io/devtools-protocol/tot/Page/),
[plugin PCM ALSA](https://www.alsa-project.org/alsa-doc/alsa-lib/pcm_plugins.html),
[codec Chromium](https://www.chromium.org/audio-video/).
Preparazione per YouTube senza login: Play esplicito, iniziare a 144p/240p;
software decode, niente promessa HD/VPU/H.264/AAC. I 5 FPS dello screencast
non equivalgono ai FPS decodificati del video. Sincronizzazione AV, qualita
sonora, CPU/RAM e stabilita sul target restano gate live aperti.

**Prossimo gate richiesto: persistente, non una nuova sessione solo RAM.**
`persistent-gates.txt` contiene comandi esatti di inventario, hash, staging,
arresto, boot temporaneo e rollback. Prima di qualsiasi staging, acquisire
CID/UUID, mount RO, `df -k /persist`, hash v15 e dimensione reale da `du`.
Il bundle installato richiede 231.025.764 byte di file; lo staging controlla
spazio disponibile maggiore di `sum(du -sk system app browser)+16384` KiB.
Il budget geometrico da 350 MiB non e spazio libero osservato: dopo lo staging
precedente erano disponibili 36445 KiB; una nuova candidata richiede un nuovo gate di capacita. Presentare questi numeri live e attendere
approvazione esplicita del piano prima della scrittura p10. Nessuna scrittura
p4/p6, modifica persistente U-Boot o `saveenv` prevista. Boot selezionato
inalterato dallo staging; rollback preservato `/bundles/p4-e49c0872ee18733a/boot`.

`RADIO_BROWSER_DIAGNOSTICS=1 radio4g-app start` sul futuro boot integrato,
dopo `radio4g-app stop`, seleziona la diagnostica gia inclusa: memory/pids/CPU
ogni 0,5 s, exit prima del cleanup, tempi DNS/TLS/TTFB/DOM, IPC/renderer,
media frames/drop/time e ritardo presentazione. Nessun URL o contenuto nei
log. Per repair5 il primo discriminante live e pipe/local, poi sito leggero e YouTube senza login,
confrontando avvio normale e diagnostico; se fallisce, Stop/cleanup sicuro
prima di qualsiasi altro gate. Poi regressioni periferiche sulla nuova unita,
persistenza autorizzata e ritorno effettivo alla v15.

Evidenze e comandi in `firmware/evidence/serial/r8-new-radio-playback-20261018/integrated/`,
con manifesto SHA-256 della sessione. Nessuna connessione seriale o scrittura
radio in questa fase; confidenza alta sull'integrita offline, prestazioni e
compatibilita live ancora aperte.

### Candidata offline3 precedente

**Candidata precedente, 18 ottobre: `p4-efb6fdbeff2a809a`.** Directory
`firmware/ui-prototype/v1-browser-r8-offline3/`. Preparata su richiesta
dell'utente senza nuovo collaudo radio: v15 resta installata e rollback;
nessuno staging, mount/scrittura eMMC o comando U-Boot eseguito. COM8 e stata
aperta in attesa del POR e poi chiusa senza inviare comandi, quando il lavoro
e stato limitato all'offline. Nessuna nuova misura di spazio libero p10.

Payload leggero **34.794.776 byte**, SHA-256
`64d60d5b70913562336e2ecd3f2081926107d6c335a3d37d7456a35da07d7315`.
Non duplica il runtime originale da **194.609.152 byte**, hash
`7687a1f2906e2cd5d638703323d70b24db733d302b8ebb6a5a511d5bbf5d9f56`,
conservato in `v1-browser-r8/browser/runtime.squashfs`.
`browser/runtime-reference.json` rende questa dipendenza obbligatoria;
il payload da solo non avvia Chromium e lo staging rifiuta runtime assente,
corrotto o symlink prima del remount. La copia RAM del 17 ottobre non esiste
piu dopo halt/POR: evitare una duplicazione nel pacchetto PC non evita il
primo trasferimento sulla radio. Questo descriveva offline3 prima del collaudo: il 18 ottobre il runtime e stato installato su p10 con il bundle integrato.

Bridge/CDP/URL sono ora nell'initramfs, montati RO nel namespace Browser
sopra le copie dell'immagine invariata; motore, librerie e CA non cambiano.
Include fix loop, timeout iniziali e screenshot retry/cadenza 2 s prima
separati. La configurazione LVGL disabilitava la cache, contrariamente
all'intento del codice: Browser ora abilita fino a 4 MiB solo mentre possiede
lo schermo e non ridisegna il PNG per soli cambi di stato. Al ritorno alla UI
ripristina la cache disabilitata. Beneficio ARM ancora da misurare.

La sonda inclusa `radio4g-browser-probe light|youtube` usa un launcher
diagnostico separato, scarta i pixel e non fa login/click automatici.
Ogni 0,5 s campiona nel namespace proprietario memory.current/peak/events,
pids.current/events, cpu.stat, CPU/thread/exit status per PID, NSpid e
sandbox, spazio tmpfs profilo e `/dev/shm`; conserva un campione finale
prima della rimozione cgroup. CDP distingue timeout, EOF e coda piena,
evento crash renderer e wait status Chromium prima/dopo cleanup. Dopo un
timeout screenshot, solo in diagnostica, prova IPC browser ed esecuzione
renderer costante per massimo 2+2 s. Nessun URL, credenziale o contenuto
pagina nei log della sonda. I processi brevi gia raccolti dal proprio padre
possono sfuggire al campionamento: non attribuire loro un exit non osservato.

| Gate offline | Comando/prova | Esito e limite |
| --- | --- | --- |
| Provenienza | SHA256SUMS delle due catture precedenti e livefix2 | 37+17 file coincidenti; nessuna nuova osservazione hardware |
| Build/regressioni | `build.sh`, due `build-linux.sh`, `verify-build-reproduction.py` | 55/55 CTest; 14 artefatti kernel/moduli/app byte-identici |
| Browser PC | `test_cdp.py`, `test_stage.py`, `test-isolation.sh`, `test_chromium.py`, `test_tls.py --online`, simulatore `--browser-test` | 5 test CDP e 9 staging; input/riapertura/Back, rete simulata, TLS pubblico/rifiuto autofirmato, UID490/seccomp/userns e cleanup SIGKILL; nessuna qualifica ARM |
| Confezione | `finish-release.sh` con runtime riusato; `verify-r8.py --runtime ...`, `verify-v1.py` | Due payload identici, identita UI/Camera/Microfono e API ARM, preservazione r7/DTB/init/legacy e sintassi di 19 script target; runtime non ricompilato |

Comandi riproducibili nel [README app](../../../tools/prototype-ui/README.md#correzioni-browser-con-runtime-esterno-invariato).
Log, immagini PC e comando di confezionamento in
`firmware/evidence/serial/r8-new-radio-diagnostic-20261018/offline/`, con
manifesto della sessione. Il bundle contiene `target.json`,
`preservation.json`, `SHA256SUMS`, `recovery-ram.txt` e `ram-gates.txt`.
Confidenza alta su integrita/riproduzione offline; **causa della chiusura
YouTube ancora aperta**, nessun video riprodotto. Primo discriminante:
boot RAM di questa candidata, runtime originale verificato, sito leggero
poi sonda YouTube, raccolta contatori ed exit prima del cleanup. Poi UI/cache
sul display e gate legacy. Non presentare questa candidata come bundle
finale qualificato; staging, spazio reale/margine, boot integrato e rollback
effettivo v15 richiedono ancora piano e autorizzazione esplicita.

**Passaggio intermedio, superato dal bundle integrato finale sopra:** prossima
prova persistente su eMMC, playback YouTube senza login e uscita audio
selezionabile tramite il gestore della radio. Questo supera il requisito
iniziale Browser muto; non significa che l'audio sia gia collegato o
qualificato. Prima dello staging resta necessario presentare hash finali,
spazio p10 reale, transazione e rollback v15 e ottenere autorizzazione sul
piano concreto. Nessuna nuova scrittura o connessione alla radio.

Nei sorgenti, successivamente a offline3, il flusso immagini usa
`Page.startScreencast` al posto delle richieste screenshot bloccanti.
Obiettivo 200 ms (5 frame/s): conserva solo l'immagine piu recente e attende
la conferma dopo `LV_EVENT_REFR_READY` prima di inviare la successiva.
Una UI lenta abbassa la frequenza effettiva senza accumulare frame vecchi.
PNG e risoluzione 1024 rimangono invariati in questo gate: costo decode ARM
ancora aperto; JPEG e video/audio non sono qualificati da questa modifica.
La UI mantiene `LV_DEF_REFR_PERIOD=16`, che non dimostra 60 FPS hardware.

Gate performance solo PC: `test_frame_flow.py --executable <Chromium host>`
su animazione locale misura 211â€“212 ms fra frame, media 212 ms; withholding
dell'ACK per 1 s non blocca comandi e non genera coda pixel. Passano sei
test CDP, smoke bridge, 55/55 CTest e simulatore `--browser-test`
(tastiera, due aperture/Back, crash e cleanup). Build ARM riuscita,
non eseguita sulla radio. Diagnostica `BROWSER_LOAD` aggiunge solo numeri
Navigation Timing (DNS, connect/TLS, TTFB, download, DOM e load), mentre
`BROWSER_PRESENT` misura tempo fino alla conferma UI: non sono campioni
di rete/CPU ottenuti sulla nuova unita. Log e immagini sintetiche in
`firmware/evidence/serial/r8-new-radio-playback-20261018/performance/`.
Queste modifiche non sono nel payload offline3 e richiedono nuova confezione
e riproduzione dopo completamento del percorso audio/video.

La candidata precedente e **r7 `p4-f18f3d3cd80c5b95`**, directory locale
`firmware/ui-prototype/v1-wifi-r7/`. Estende r6 con WPA/WPA2/WPA3
Personal, Open/OWE, Enterprise e WEP legacy, profili v2 e importatore
certificati. [Contenuto, verifiche e limiti Wi-Fi](wifi-network.md#candidata-r7-costruita-offline).
52/52 CTest, build host/ARM, configurazioni supplicant e importatore ARM,
identita/API, hash, confronto completo con r6 e pacchetto riprodotto
byte-identico. Nessun nuovo handshake AP/RADIUS o risultato hardware.
Camera/Microfono, kernel/DTB/firmware e librerie sono identici a r6.
Usare `boot-temporary.txt`, `boot-rollback.txt`, `recovery-ram.txt` e
`stage-p10.sh` di r7; rollback verso la v15 installata. R6 resta conservata.
Prima discriminante Wi-Fi: WPA2 poi SAE-only con PMF in RAM senza mount
eMMC; i gate p4/POR/cleanup restano necessari per il sistema persistente.

Baseline precedente **r6 `p4-466a92d53729acdc`**, directory locale
`firmware/ui-prototype/v1-names-time-r6-ready/`, sviluppo della r5 descritta
sotto. Non installata e non collaudata live; r5 conservata integra.
Nell'initramfs rispetto a r5 cambiano solo `radio4g-ui` e il percorso bundle
in `radio4g-boot`; kernel, DTB, configurazione e gli altri entry sono identici.
Identita p4 e fix LTE/Microfono/cleanup della r5 restano inclusi.

- Bluetooth: alias leggibile, altrimenti `Name`, senza dipendere dall'ordine
  delle proprieta D-Bus. Alias uguale al MAC (anche con trattini) non oscura
  il nome remoto. In assenza di entrambi: `Dispositivo senza nome`, con MAC
  separato per distinguere le righe. I nomi tardivi seguono il polling gia
  presente durante la discovery; nessun pairing/collegamento automatico
  introdotto per ottenere un nome. Riferimento: [Device1 BlueZ](https://bluez.readthedocs.io/en/latest/device-api/).
- Wi-Fi: ripristino delle reti salvate UTF-8 attraverso lo stesso decoder
  della scansione, eliminando il precedente rifiuto dei byte non ASCII.
  SSID assente/non decodificabile: `Rete nascosta`/`Nome rete non leggibile`
  con BSSID distinto, selezione disabilitata; SSID reali e chiavi esadecimali
  non vengono rinominati. Il parser precedente gia usava SSID, non BSSID:
  la causa precisa delle reti segnalate con nome simile a MAC resta incerta.
- Ora: al primo uplink Wi-Fi con IP o LTE online avvia il worker NTP esistente,
  anche da Home. Il link consente il tentativo, non attesta Internet:
  solo risposte NTP valide e concordi consentono aggiornamento RTC/Linux e
  successiva attestazione HTTPS. Nessun requisito HTTPS per interrogare NTP.
  Retry monotoni a 1, 2, 4, 8, poi 15 minuti; dopo successo rinnovo a 12 ore.
  Nessun nuovo tentativo senza uplink o in standby, nessun worker duplicato;
  ritorno rete rispetta il backoff. Comando manuale conservato, regolazione
  manuale serializzata rispetto al worker. Un tentativo gia attivo puo
  terminare dopo perdita rete/ingresso standby. SNTP resta non autenticato.

Verifiche r6: build host/ARM, 51/51 CTest e 8/8 test mirati rieseguiti,
test parser/Wi-Fi, D-Bus privato con nome
ritardato e alias-MAC/personalizzato, scheduler offline/retry/rinnovo,
identita dei tre binari ARM eseguita in QEMU, quattro test staging e
manifesti r5/r6 verificati. Log locali `firmware/ui-prototype/v1-r6-*.log`,
confronto entry in `v1-r6-comparison.json`. Nessuna prova hardware nuova.

Prossimo test discriminante aggiuntivo: boot temporaneo r6, Wi-Fi salvato
con IP e Home aperta; osservare `UI_TIME_AUTO` e `UI_TIME_NETWORK`, RTC/Linux
concordi e Web HTTPS senza aprire Data e ora. Provare poi rete locale senza
Internet/NTP e ripristino, retry senza raffiche; LTE resta un gate separato.
Scansionare Bluetooth con almeno un secondo dispositivo dal nome noto,
aspettare fine discovery e confrontare `Name`/`Alias` con UI; Beats e bond
restano una regressione. Confrontare SSID grezzo/UI per una rete segnalata,
una accentata e una nascosta, poi reconnect dopo POR. Nomi non trasmessi
non sono ricostruibili dal MAC. Restano obbligatori i gate p4 e cleanup sotto.
Per questa candidata usare `boot-temporary.txt`/`boot-rollback.txt` del
bundle r6; il rollback resta verso la v15 installata, non verso r5.

Baseline precedente r5, preparata offline `p4-eba1163e404863c6`, in
`firmware/ui-prototype/v1-fixes-r5/`; non installata e non collaudata live.
Sostituisce come candidata `v1-cellular-r4` (`p4-c42ae8ff13c07609`), conservata
integra. Corregge i difetti riprodotti in `v1-review-verification/`:

- Microfono: gli ID di WAV, sidecar e transazioni incomplete sono riservati;
  il servizio supera un `.wav.tmp` residuo anche dopo restart, senza cancellarlo.
- `Spegni modem` conserva la selezione Wi-Fi quando gia attiva. La UI
  disabilita le azioni non applicabili prima di fermare l'ascolto e mostra
  eventuali rifiuti del backend.
- PPP: un helper pubblica atomicamente PID/tempo d'avvio prima di autorizzare
  l'exec del figlio. La morte del lanciatore chiude la pipe e impedisce
  l'avvio senza ownership; il cleanup conserva il rifiuto dei PID estranei.

Log aggiunti: fase, PID, tempi monotoni, errno, risultato e timeout LTE;
controllo p4 fallito (CID/geometria/UUID/clean/mount) e fase di salvataggio
Camera/Microfono. `radio4g-debug` esporta su console una selezione limitata,
senza PIN/APN/password o risposte AT/PPP grezze. Eventi LTE in
`/run/cellular/events.log`, rotazione a 64 KiB con una generazione precedente;
app e Camera conservano 64 KiB della sessione precedente al restart.
Il log corrente completo app/Camera non ha nuova rotazione live.
Tutto resta volatile in `/run`: acquisire prima del POR, nessuna scrittura
eMMC automatica per i log. Il cleanup fallito resta un fault, non viene ignorato.

Kernel/DTB v15 invariati. UI, Camera e Microfono sono ricompilati da un solo
profilo CID/UUID p4, senza patch binarie. Il gestore verifica API e identita
dei tre programmi rispetto al marker immutabile dell'initramfs prima di
avvio/update/rollback della sola app; le vecchie app incompatibili sono rifiutate.

Integrazioni aggiunte: pagina Dati mobili e servizio SIM/APN/PPP asincrono,
selezione esclusiva Wi-Fi/LTE, controllo perdita rete e cleanup in standby/
arresto; modem spento al boot. APN volatile, PIN mascherato senza retry,
roaming bloccato. [Contratto e limiti LTE](cellular.md#integrazione-app-v1-preparata-offline).
Volume Bluetooth dalla manopola destra: PCM scalato dalla radio e guadagno
BlueALSA esplicito ad ogni apertura; overlay Bluetooth. Non forza i controlli
locali delle cuffie. [Dettagli](bluetooth.md#volume-comandato-dalla-radio-candidata-offline).
Batteria/energia e finitura UI restano aperte.

Correzioni incluse: stato Bluetooth osservato e refresh di Impostazioni/
Diagnostica; reconnect verificato con `Connected: yes`; MIC Bias disattivato
con readback nel routing/cleanup FM/DAB; chiusura dei player prima del Wi-Fi,
timeout di cleanup Wi-Fi estesi e ownership conservata per ritentare dopo
un errore. Un fault resta segnalato e `tainted` non viene aggirato. La causa
del warning/recovery SDIO precedente non e dimostrata risolta.

Verifiche offline: 51/51 CTest; 11 test del gestore persistente (incluso
rifiuto di identita incompatibile) e 4 test staging (copia interrotta, hash/
CID errati, conservazione boot precedente). Identita/API ARM eseguite in
QEMU, 18 script analizzati dal BusyBox target, manifesti e due payload
identici byte per byte. Runtime PPP 2.5.2 avviato in QEMU, provider OpenSSL
legacy incluso; test SIM/PIN/APN/roaming/ownership/cleanup e catena manopola->PCM
Bluetooth, pagina Dati mobili e PIN mascherato nel simulatore. Aggiunti test
di recupero Microfono, stato Wi-Fi, connect/status/off simulato, interruzioni
reali del lanciatore PPP con processo fittizio, export limitato e assenza di
segreti nei nuovi log. Dopo l'ultima rifinitura rieseguiti i test cellulari.
Log e verifiche in `firmware/ui-prototype/v1-fixes-r5-validation/`.
Questi risultati non chiudono i gate hardware.

`stage-p10.sh` verifica CID/geometria/UUID/hash vecchi e nuovi/spazio,
ferma l'app, copia in staging, verifica, sync, rename e ritorno RO; conserva
il trio attuale e non scrive p4/p6 o l'ambiente U-Boot. Selezione temporanea
`/bundles/p4-eba1163e404863c6/boot`; il percorso precedente resta
`/bundles/p4-e49c0872ee18733a/boot`. `boot-temporary.txt`,
`boot-rollback.txt` e `recovery-ram.txt` nel bundle contengono i comandi:
nessun `saveenv`. Il recupero RAM omette `radio4g.uuid` e quindi non monta
storage. Il rollback ripristina Home v15 ma anche il suo blocco di salvataggio
p4; i nuovi dati restano conservati.

Primo test discriminante: rilettura identita e hash live, boot temporaneo,
`--storage-check`, scatto e WAV dalla UI, hash e riapertura dopo POR.
Poi microSD RO/WAV/MP3/rimozione, FM/DAB->Microfono e MIC Bias, DAB dopo POR,
CD speaker->BT durante Play, stato cuffie, preferenze/reti/bond/RTC dopo POR,
update/rollback, cambi sorgente/standby/perdita rete/arresto integrato.
`radio4g-v1-check` raccoglie osservazioni in sola lettura senza avviare audio.
FM/DAB->BT resta non qualificato: non e stato introdotto un percorso PCM
presunto. U30/finitura grafica esclusa da questa candidata.

### Radio precedente: baseline U26/U28a e collaudo v15

U26/U28a sono completate. Il target autorizzato e esclusivamente p10;
non formattare altre aree, modificare la tabella partizioni o riscrivere
il bootloader. Prima di una nuova scrittura rileggere l'identita effettiva.

| Identificatore | Valore osservato |
| --- | --- |
| eMMC | `8GSD4R`, CID `150100384753443452137c5b58e83400` |
| Selettore U-Boot / Linux | `mmc 1:a` / `/dev/mmcblk2p10` |
| p10 | start `3272704`, size `716800` settori; ext4, label `uppylite` |
| UUID p10 | `0d52e73e-cf1f-43d0-a574-ae29aab6fb90` |
| Marker | `/radio4g-layout` = `radio4g-u28a-v1` |
| Mount | `/persist`, normalmente `ro` |
| Rescue p6 | settori `2183168..3231743`, UUID `f43c9abd-6ddd-4258-a9e0-9940e5fcb872` |

U-Boot interpreta la partizione in esadecimale: `1:a` e p10, `1:10` e p16.
`bootcmd=run bootcmd_radio4g` carica il trio da `radio4g_path`, passa l'UUID
al kernel e usa `bootcmd_rescue` da p6 se il caricamento fallisce.
Questo fallback non garantisce recupero da un errore avvenuto dopo il boot.
L'ultima selezione persistente documentata e `/boot/u27-2f85d138ea52`;
il bundle Camera r16 e stato provato con selezione temporanea, senza `saveenv`.
Rileggere ambiente e hash live prima di assumere quale app sia corrente.

Configurazione precedente:
`firmware/evidence/serial/u26-u28a-emmc-connected/uboot-environment-before.txt`.
Per tornare manualmente alla rescue da U-Boot:

```text
setenv bootcmd 'run bootcmd_rescue'
saveenv
```

Il comando modifica l'ambiente persistente: usarlo per il recupero, non per
una prova RAM. `bootcmd_rescue` e file p6 sono conservati. Restano disponibili
YMODEM, gli [indirizzi RAM](README.md#contratto-comune) e gli artefatti locali
U28a in `firmware/ram-test-6.18/artifacts-u28a-development-r4/`.
Usare dimensioni e CRC del manifesto del bundle scelto, non quelli di un'altra release.

Layout applicativo: `/app/releases/SHA256/`, link relativi `/app/current`
e `/app/previous`; dati separati in `/radio4g-data/`. Kernel/initramfs/DTB,
moduli, firmware e servizi devono restare un insieme coerente. Un bundle
camera o un nuovo driver non si distribuisce come sola app.

### Capacita eMMC osservata

Ispezione seriale in sola lettura: eMMC 7.818.182.656 byte (7456 MiB),
CID e geometria p10 invariati. Radio avviata in RAM senza eMMC montata,
`tainted=0`; `boot0`/`boot1` con `force_ro=1`.

| Area | Dimensione partizione | Blocchi liberi nel filesystem |
| --- | ---: | ---: |
| p1 / p2 | 16 MiB ciascuna | Ruolo/contenuto da verificare |
| p3 estesa | 1912 MiB | Contenitore p5..p10, non spazio aggiuntivo |
| p4 `data` | 5314 MiB | 4959,2 MiB, di cui 265,7 riservati |
| p5 `system` | 1024 MiB | 532,4 MiB; filesystem effettivo 992,1 MiB |
| p6 `RESCUE` | 512 MiB | 487,5 MiB, di cui 25,6 riservati |
| p7 `device` / p8 / p9 | 8 / 6 / 2 MiB | Contenuto da preservare finche non identificato |
| p10 `uppylite` | 350 MiB | 95,2 MiB, di cui 17,5 riservati |
| Coda fuori partizioni | 190 MiB | Non equivale a spazio filesystem utilizzabile |

Contatori letti direttamente dai superblock, senza mount: includono metadati
nell'allocato e non sono un inventario dei file. p4 e p5 hanno etichette del
layout precedente; contenuti attuali non ispezionati. I primi 8 MiB precedono
p1 e non vanno trattati come spazio libero. `boot0`/`boot1` sono aree hardware
separate, 31,875 MiB ciascuna; posizione effettiva di U-Boot e ambiente ancora
da accertare, non deducibile dalla loro presenza o da `force_ro`.

Per ampliare i dati, valutare prima il riuso del filesystem p4 esistente,
con directory dedicata, senza modificare tabella, p10 o boot. Richiede
inventario contenuti, salvataggio/migrazione, transazioni dati e verifica
applicativa; p4 non e inclusa nella precedente autorizzazione di scrittura p10.
Allargare p10 richiederebbe invece intervenire sul contenitore esteso e sulla
p4 adiacente: non e un semplice resize nel vuoto. Prima di ripartizionare
servono mappa delle aree di boot/ambiente, backup verificato MBR/EBR e aree
interessate, rescue da POR e piano settori/rollback preciso.

### Inventario p4 live e candidata offline

Il preflight e stato svolto su COM8/Prolific USB-UART, con una sola cattura
`firmware/evidence/serial/p4-storage-inventory-live/`. COM3 era una porta
Bluetooth locale e non si apriva; nessun comando e stato inviato su COM3.
Boot RAM 6.18, CID/UUID/settori invariati, superblock ext4 p4 e p10 `clean`
e `tainted=0`. Entrambe le partizioni sono state montate separatamente
`ro,noload,nosuid,nodev,noexec`, senza replay del journal, poi smontate;
nessuna eMMC montata alla fine. Nessuna scrittura, fsck o formattazione.

p4 contiene un vecchio filesystem Linux (`bin`, `boot`, `etc`, `usr`, `var`
e altre directory), da conservare. File visibili circa 136 MiB; `df`
riporta 4.789.800 KiB disponibili ai processi non riservati. Il superblock
riporta 4.959,2 MiB liberi includendo 265,7 MiB riservati. Nessuna directory
Radio4G era presente al primo livello. p10 contiene 26 directory Camera,
104 file e 33.061.392 byte; ogni file ha SHA-256 nel manifesto
`camera-p10.sha256` (SHA-256 del manifesto
`ede183a5bae9b700503c63fcabb7e2562099e95da69506e543727988c06fd09a`).
I nove file U27 di preferenze, Wi-Fi e due slot bond restano su p10; non
risulta un archivio Microfono persistente. `df` p10: 75.512 KiB disponibili.
Il trio `/boot/u27-2f85d138ea52` e l'app corrente corrispondono agli hash
in `boot-app-p10.sha256`; link app corrente
`releases/2a00a4b497af04ae8384269af538f8175251077832dfe6386a54f20ccae7f6a7`.
Questa lettura non prova assenza di errori futuri sotto scrittura.

La candidata usa `/data` per p4 e `/data/radio4g/v1/` privata, con `camera/`
e `microphone/`; `/persist` p10 mantiene boot, app, rollback, preferenze,
Wi-Fi e bond U27. Il mount p4 e `ro,noload`; la transazione verifica di nuovo
CID, UUID del superblock e geometria, acquisisce lock, rimonta RW, fsync/sync
e ritorna RO. Nessun fallback di scrittura su p10 o RAM. Kernel r4, DTB
Camera, initramfs e binari UI/Camera/Microfono richiedono un bundle coerente.

Bundle candidato offline: `firmware/ui-prototype/p4-candidate-offline-v14/`,
ID `p4-fd3aaafab6c748fc`, con `SHA256SUMS`, inventario, copia
conservativa, staging p10 e scambio atomico del boot trio. Il packager e
`tools/prototype-ui/package-p4.py`. Lo scambio usa `renameat2(RENAME_EXCHANGE)`
tra `/persist/boot/u27-2f85d138ea52` e il boot nuovo in
`/persist/bundles/ID/boot`, lasciando la versione precedente nel bundle.
L'ambiente U-Boot non cambia. Prima di attivare occorre confermare live che
`radio4g_path` punti a `/boot/u27-2f85d138ea52`. Lo scambio del trio
consente il collaudo POR senza modificare U-Boot.

Budget massimo iniziale 4 GiB **subordinato all'inventario**: almeno 512 MiB
liberi non riservati restano margine, oltre a blocchi ext4 riservati e
contenuti preesistenti. La candidata limita Camera a 256 MiB/128 foto e
Microfono a 256 MiB/64 WAV. Il resto non e assegnato automaticamente.

Offline: build ARM statica dei tre programmi, test galleria/servizio Camera,
Microfono e stato U27, verifica SHA-256 del bundle, sintassi degli script,
API Camera/Microfono via ARM-QEMU e prova di `renameat2` su due directory.
Un ext4 temporaneo su WSL ha accettato `ro,noload` -> remount RW -> sync ->
remount RO. La prima esecuzione del test servizio Camera ha rivelato che
il fixture serializzava ancora 32 record; corretto a 128, il test passa.
Identita errata, volume assente/RO, ENOSPC, I/O, interruzione durante
transazione e arresto con storage attivo restano da discriminare sulla
radio senza togliere alimentazione durante scritture.

Sequenza eseguita dopo autorizzazione esplicita: conferma di
`radio4g_path` in U-Boot senza modificarlo, boot RAM e una cattura COM8,
mount p10 e p4 RO, controllo identita/clean/manifesto, migrazione con
confronto di 104 hash e metadati, staging e attivazione. Un errore interrompeva la sequenza:
nessuna rimozione degli originali o delle directory preesistenti. Il boot
precedente resta nello slot scambiato e il rollback usa
`rollback-p10.sh` dopo l'eventuale esportazione verificata dei nuovi scatti.

L'utente ha autorizzato le scritture p4/p10 dopo il preflight live e scelto
di conservare i 26 scatti su p10, copiandoli localmente su p4 per la
candidata. La lunga esportazione seriale non e richiesta. Gli hash letti su
p10 coincidono con copie locali: kernel e initramfs in
`firmware/ui-prototype/evidence-u27/bundle-r10/system/`, DTB in
`firmware/ram-test-6.18/artifacts-dab-r9/system/`, app in
`firmware/ui-prototype/evidence-dab-r9-persistent/`. Prima del rollback
`export-p4-camera.sh` crea in RAM archivio e manifesti SHA-256 dell'intera
galleria; `capture-backup` li trasferisce e verifica sul PC. Solo dopo
l'esportazione verificata si abilita `rollback-p10.sh`: la vecchia app legge
p10, mentre la galleria p4 rimane intatta.

Una successiva esportazione seriale Camera e stata interrotta su richiesta
dell'utente perche le foto non sono prioritarie: le catture incomplete
`p4-storage-backup-live/` e `p4-storage-backup-live-2/` **non sono backup**.
Nell'ultima osservazione di quella sessione p10 era montata `ro,noload`
in `/run/radio4g-p10-inspect`; COM8 e stata chiusa senza conferma live dello
smontaggio. Il nuovo POR ha confermato che il mount e il processo di
esportazione erano assenti, poi `tainted=0`.
Gli originali su p10 non sono stati rimossi.
La rinuncia alla copia esterna non era stata assunta come autorizzazione a
scrivere p4. Nel nuovo POR, una sola cattura COM8 e stata aperta in
`firmware/evidence/serial/2026-10-12-p4-live-v14/`. U-Boot ha confermato
`radio4g_path=/boot/u27-2f85d138ea52` senza `saveenv`. La baseline RAM6b
ha superato i tre CRC ma non espone eMMC; il suo `reboot -f` e terminato
con `System halted`. Dopo POR, il trio p10 e stato caricato in RAM con
`rdinit=/bin/sh` temporaneo. Nessuna eMMC montata all'avvio, nessuna
esportazione residua, `tainted=0`. CID, geometria, UUID, ext4 `clean` e
mount p4/p10 `ro,noload` coincidono con l'inventario precedente; p4 ha
4.789.800 KiB disponibili, p10 75.512 KiB. I quattro hash live di boot/app
coincidono con le copie locali e il digest dell'elenco ordinato dei 104
hash Camera e `4c5f372d35b014b0b8afce1ef2d5f315baa7baec26a3ffd403cbdc92b5b2e84a`.
Nessuna scrittura eMMC effettuata nel preflight. Dopo l'autorizzazione,
`migrate-p4.sh` ha verificato 104 hash ma si e fermato sul confronto della
dimensione allocata delle directory: 1024 byte su p10, 4096 su p4. Il
controllo e stato corretto per ignorare solo quel campo; permessi,
proprietari, link, orari, percorsi e hash sono risultati uguali. La copia
temporanea e stata promossa a `/data/radio4g/v1/camera` con sync e ritorno
RO: 26 directory/104 file su entrambe le partizioni, originali p10 intatti.
P4 restano 4.757.236 KiB disponibili. Script corretto nei sorgenti e nel
bundle offline; hash del solo helper aggiornato nel manifesto.

I quattro artefatti candidati sono stati trasferiti via XMODEM e verificati
SHA-256 in RAM. `stage-p10.sh` ha creato
`/persist/bundles/p4-fd3aaafab6c748fc/` (27.888.678 byte di payload) e
verificato gli hash dopo sync: p10 restano 48.264 KiB disponibili. Lo
scambio atomico ha posto il nuovo trio nel percorso U-Boot invariato e il
vecchio trio nello slot del bundle; app vecchia e dati U27 restano su p10.
Un primo tentativo di `activate-p10.sh` non ha scritto nulla perche
`boot-exchange` era in `/tmp` invece che nella directory sorgente prevista;
ricollocato in RAM e verificato, il secondo tentativo ha concluso con
`RADIO4G_P4_BOOT_ACTIVATE_SYNCED`. Dopo l'attivazione p4/p10 sono state
smontate, ext4 `clean`, `tainted=0`, GPIO sicuri.

Il POR fisico successivo ha avviato `p4-fd3aaafab6c748fc` dal percorso
U-Boot invariato; p10 era `/persist` RO e p4 `/data` RO con `norecovery`.
La galleria ha letto 26 miniature e l'utente ha aperto una foto a schermo
intero anche dopo l'errore Camera. L'anteprima ha prodotto 202 frame;
lo scatto ha acquisito 10 frame UYVY (6.144.000 byte) ma il controllo finale
ha richiesto una riga `CSI_SENS_CONF:` assente dal log kernel. Lo script e
uscito con errore, ha eseguito cleanup sicuro e bloccato altri bind fino
al POR: nessuna 27a foto e stata salvata. `CSI_HREF_FIXED` risultava
`expected=00008a02 actual=00008a02`, `tainted=0`. L'assenza del log
non prova il valore finale del registro dopo `set_dest`.

La UI ha registrato un WAV stereo di 10 s in
`/data/radio4g/v1/microphone/` (1.920.044 byte); SHA-256 del WAV e
`1c7e238e65737a6431443d0a9ac52e5d4655c5f216e5d362e322a7879db719a3`,
coincidente con il sidecar. L'utente ha confermato registrazione e playback
udibili. La persistenza dopo un altro POR, il limite di quota e gli errori
di volume/identita restano da provare. L'utente ha riferito regressione
positiva di FM, DAB, Web, Wi-Fi, Bluetooth e input sullo stesso boot,
senza misure dedicate; a quella data i due bug Bluetooth erano aperti
(intermittenze poi chiuse sulla conferma utente del 15 ottobre).
Arresto finale: `radio4g-app shutdown` RC0, p4 e p10 smontate con stato
ext4 `clean`, GPIO audio/DAB sicuri, `tainted=0`, poi `halt -f` e
`System halted`. Cattura unica e `MANIFEST.sha256` sotto
`firmware/evidence/serial/2026-10-12-p4-live-v14/`.

Prima del collaudo live, la revisione `p4-e49c0872ee18733a` era preparata offline in
`firmware/ui-prototype/p4-candidate-offline-v15/`: mantiene kernel/DTB,
aggiorna initramfs e app, corregge il testo UI a 128 foto/256 MiB e rende
esplicita la mancanza dell'audit CSI, conservando il check HREF e i 10
frame. Rispetto a v14 cambiano nell'initramfs solo `radio4g-boot`,
`radio4g-camera-hardware` e `radio4g-ui`; kernel, DTB e configurazione
sono identici. Gli script di scambio/rollback v15 si aspettano come boot
precedente proprio v14, che legge p4; il rollback v14 verso U27 continua
a richiedere l'esportazione verificata dei nuovi scatti. Manifesto SHA-256
verificato in quella fase; i risultati live sono riportati sotto.
Revisione offline del 13 ottobre: `stage-p10.sh` verifica anche gli hash
del boot v14 attivo e la root dell'app v14, richiede spazio per il payload
piu 16 MiB, copia il catalogo DAB dalla app v14 e confronta la copia.
Staging in directory temporanea su p10, hash prima della promozione con
rename; un'interruzione lascia il temporaneo per ispezione, senza
selezionarlo al boot. `activate-p10.sh` e `rollback-p10.sh` conservano
il controllo degli hash sui due slot; i trap sui segnali escono con errore.
Manifesto del bundle aggiornato e verificato. L'ID e gli artefatti
kernel/initramfs/DTB/app non sono cambiati; preflight e autorizzazione
alle scritture v15 sono stati ottenuti nel collaudo riportato sotto.

Il 13 ottobre v15 e stata autorizzata e collaudata live: 14 hash host del
bundle corretti; CID, geometria, UUID, ext4 clean, `radio4g_path`, boot e
app v14 confermati prima della scrittura. P10 aveva 48.264 KiB disponibili
contro 43.628 KiB richiesti dallo script. Il bundle completo in RAM ha
superato gli SHA-256; `stage-p10.sh` RC0 ha verificato gli artefatti nel
temporaneo e nella directory promossa, copiando il catalogo DAB v14.
`activate-p10.sh` RC0 ha scambiato il trio: initramfs v15
`1e281565cf79ce7e890a64536d5a353b9a7b8d3955297154fa257740535f88ca`
nel percorso U-Boot invariato, initramfs v14
`edfe68c3e5b0d0ad2252f3ddf71541a87ac64732c45ea1ac4213cdde8e82e8ff`
nello slot v15; kernel e DTB identici. L'app v14 resta nel proprio bundle.
P10 restavano 21.016 KiB dopo lo staging. Sync, smontaggio, ext4 clean,
GPIO sicuri e `tainted=0` hanno preceduto il POR; il boot successivo ha
selezionato app v15 `4913e52c0d180af2e2522c7038e45b4d36fe2c279d7b48be6f037f74e9c937e0`.

Nello stesso boot v15 la Camera ha salvato tre nuovi record p4 (27 e 28
scena, 29 barre), tutti con quattro file e verifica dell'archivio senza
corrotti; l'utente ha visto la nuova foto. Un solo bind Camera nel boot,
poi finish sicuro. Il WAV v14 e stato riaperto e ascoltato dopo POR; il
nuovo WAV `m000002-s2-g0-f0.wav`, 1.920.044 byte, hash
`885119654f188b06151c6b13cc784ed50ba473d87e2397f8f8ed6cdb06f57084`,
coincide col sidecar ed e stato ascoltato. P4 restavano 4.749.708 KiB.
Una successiva scansione dopo POR ha trovato 29 foto valide, ma apertura
visiva dei nuovi record e riapertura del nuovo WAV dopo POR restano aperte.
Anche quote limite, fault di volume/identita e rollback v15->v14 non sono
stati esercitati. Durante il boot di prova il Wi-Fi SDIO ha fallito la
recovery con warning kernel e `tainted=512`; l'arresto automatico ha
rifiutato il cleanup Wi-Fi. UI e stata fermata, p4/p10 smontate clean,
GPIO sicuri, poi halt. Non attribuire quel guasto alle segnalazioni Bluetooth allora
aperte. Evidenza nella cattura unica
`firmware/evidence/serial/2026-10-13-p4-v15-live/` con manifesto SHA-256.

Evidenza: `firmware/evidence/serial/emmc-layout-inspection-live/`, transcript,
contatori decodificati e manifesto SHA-256. Nessuna scrittura eMMC o `saveenv`
eseguita nell'ispezione; nessuna nuova qualifica funzionale delle periferiche.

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
La dimostrazione finale v1 richiede anche i gate funzionali U29; il bug di stato
Bluetooth mantiene una verifica dedicata e non si chiude con il polishing.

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
