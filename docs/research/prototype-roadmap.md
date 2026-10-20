# Verso il prototipo v1

La base persistente U26/U28a e completata; anche preferenze, reti e bond U27
sono collaudati. Non occorre ripetere l'installazione iniziale. Lo stato
puntuale delle funzioni e nella [matrice](peripheral-status.md).

La nuova radio con CID `150100384753443452137d1358903400` e ora il target
di lavoro. Al primo avvio aveva Linux v15 e Home in autoboot da p10, ma Camera e Microfono
non salvavano su p4 al primo avvio del 15 ottobre. Ora scroll7 avvia sulla
geometria 2 GiB/3616 MiB e foto/WAV sono riusciti nei percorsi della matrice.
Le prove v14/v15 di foto e WAV riportate sotto sono della
radio precedente; non sono gate chiusi sulla nuova. Stato e identita in
[sistema/UI](ram-test-6.18/prototype_ui.md#nuova-radio-in-uso-dal-15-ottobre-2026).

## Risultati acquisiti

Linux/UI in autoboot, aggiornamento seriale della sola app e rollback;
FM con sintonia, volume, mute e Stop; Wi-Fi WPA2; catalogo e audio Web;
CD e relativi controlli; Web/CD verso Beats Fit Pro; luminosita, timeout,
standby, ora e arresto Linux. DAB Radio1 e stato ascoltato anche dalla app
persistente. Camera VGA, galleria persistente e microfoni hanno prove dedicate.

## Lavoro aperto

**Triage8 offline:** primo NAK DAB isolato a Play, aggiunto gate read-only
del totale DB; bug cancel durante Stop scanner riprodotto e corretto sul
PC, da verificare nel ciclo Camera/Microfono->FM. Browser: timeout JS
seguito da altri frame, causa finale ancora indeterminata; aggiunta
classificazione errori, senza modificare il recupero prima del discriminante
ARM. Cache FM con identita/versione/freschezza implementata e verificata
offline: commit solo dopo scansione completa e cleanup, reload senza autoplay.
Formato DAB separato implementato; enumerazione del tuner e importazione
del catalogo ereditato non attivate senza provenienza verificata.
Preparare transazione dal launcher corrente, preservare scroll7 e ponte;
prima di scritture approvare hash/spazio/preflight/rollback, prima di POR
concordare e aprire la cattura. [Dettagli](ram-test-6.18/prototype_ui.md#triage8-dab-elenco-fm-e-browser-dopo-scroll7).

**Spazio e release, 19 ottobre:** migrazione autorizzata ed eseguita:
p10 da 2 GiB, p4 ricreata da 3616 MiB, UUID conservati. Due POR del ponte
`p4-497eb99b5e6c3249` hanno confermato mount RO, UI e file di prova
persistenti su entrambi i volumi; p10 ha 1605487 KiB liberi. Boot areas,
p6 e altre partizioni conservate per SHA. Nessun backup esterno su scelta
dell'utente: l'inversa puo ripristinare layout e payload v15 da host, non
i dati p4/p10 non esportati. Rescue RAM provato anche dopo il resize,
senza mount eMMC, con controlli di CID, geometria, UUID ed ext4.
V15/repair5 e YouTube6/scroll7
originali restano vincolati alla geometria iniziale; il gestore release con
runtime condivisi supera i test host ma non e integrato nel boot ARM.
La variante scroll7 `p4-e26bcf787feff28d` per la geometria nuova e stata
confezionata e verificata offline; POR read-only ha riconfermato il ponte
e il runtime Chromium. Trasferimento, staging e scambio boot autorizzati
sono riusciti il 20 ottobre. Il primo POR ha avviato scroll7: Home e touch
confermati, p4/p10 RO, `tainted=0`; probe Browser locale riuscito e Wi-Fi
con IP/DNS/ora NTP. Restano rollback e prove funzionali distinte. Il ponte e il rollback
compatibile con il layout corrente; v15 originale richiede l'inversa del layout.
Nel collaudo live corrente i due gate falliti sono distinti: **Browser/YouTube6**
si chiude spontaneamente dopo caricamento/resize, riprodotto due volte, con
`BROWSER_BRIDGE_FAILURE type=ProtocolError` nella prova diagnostica; **DAB**
mostra «Errore DAB» dopo NAK T4B `status=3 nak=fe` durante lo startup,
senza ClearDB. Lo scroll7 ha funzionato solo sulla pagina consenso, senza
qualificare i risultati o il video. FM/audio, CD/eject, Camera e Microfono
hanno invece avuto risultati live positivi nei rispettivi percorsi; foto
Camera e WAV Microfono sono rimasti integri e riapribili dopo POR. La Camera
ha pero fallito un nuovo avvio dell'anteprima dopo quel POR con errore
Runtime PM/CSI, pur lasciando leggibile la foto salvata: ripetibilita ancora
da correggere. I valori delle preferenze dopo POR richiedono confronto
puntuale; la UI riporta `U27_PREFERENCES loaded=1`.
Al POR seguente la lista FM mostra «Nessuna stazione disponibile» senza
nuova ricerca, pur essendo riuscita la sintonia manuale con audio nel boot
precedente. Preparare una cache persistente delle stazioni FM e una dei
servizi DAB, con identita, versione, provenienza e freschezza verificabili;
un elenco in cache non prova la ricezione attuale. Web radio dispone gia
del catalogo locale e ha riprodotto uno stream MP3 nella prova corrente.
Un MP3 microSD di 30 s e stato ascoltato interamente, con Stop; l'elemento
successivo `item=3` ha dato zero frame e richiede identificazione. Web radio
ha audio speaker e Stop verificati. La sessione e terminata con sync,
p4/p10 smontate e `System halted`, `tainted=0`.
[Layout, verifiche e sequenza operativa](ram-test-6.18/prototype_ui.md#spazio-p10-e-gestore-delle-release-preparazione-offline).

**Autoboot/rollback v15 verificato dal POR il 19 ottobre:**
`p4-dfda89df0e10fa3c` (`v1-browser-r8-integrated-final`) e stato installato
su p10 e avviato temporaneamente, ma non e qualificato: Browser/YouTube,
DAB, CD e salvataggio preferenze microSD hanno fallito sulla nuova radio.
La candidata corrente [YouTube6/scroll7](ram-test-6.18/prototype_ui.md#youtube6-con-barra-laterale-scroll7-offline)
conserva i fix repair5 per preferenze, ownership DAB/scanner ed eject; aggiunge
recupero timeout Browser, frame adattivi, diagnostica media e barra laterale touch.
Rollback v15 e 36.440 KiB liberi furono osservati prima della migrazione.
Il resize e completato; la prossima prova del bundle richiede una variante
compatibile con la nuova geometria. Cause Browser/DAB/TOC restano da
discriminare live.
Dettagli ed evidenze nel [documento UI](ram-test-6.18/prototype_ui.md#bundle-integrato-finale-offline).

Payload installato 34.832.196 byte; runtime Chromium esterno invariato
194.609.152 byte, verificati anche sul target prima della migrazione. Il
percorso U-Boot salvato ora carica il ponte; v15 originale resta utilizzabile
solo dopo ripristino della geometria iniziale. [Hash, gate e limiti](ram-test-6.18/prototype_ui.md#bundle-integrato-finale-offline).

| Area | Risultato necessario | Prossimo controllo discriminante |
| --- | --- | --- |
| Browser r8 | Nuova radio scroll7: `pipe`/`local` riusciti; scroll sulla pagina consenso YouTube riuscito, poi Browser chiuso spontaneamente due volte durante il caricamento/resize; gate YouTube6 fallito, nessun video qualificato | Riprodurre il `ProtocolError` diagnostico con frame/ACK e rete stabile; qualificare risultati, video e scrollbar solo dopo sessione stabile. [Evidenze](ram-test-6.18/prototype_ui.md#youtube6-con-barra-laterale-scroll7-offline) |
| Wi-Fi r7 | Personal, Enterprise, Open/OWE e legacy inclusi offline; nessun nuovo metodo qualificato | WPA2 poi SAE-only/PMF nel boot integrato; successivamente OWE/EAP/legacy, profili dopo POR e rollback. [Gate](ram-test-6.18/wifi-network-validated.md#candidata-r7-costruita-offline) |
| microSD U18-U20 | Nuova radio scroll7: exFAT RO, 54 file, WAV e un MP3 di 30 s udibili con Stop; preferenze `committed=1` e `loaded=1` dopo POR | Identificare `item=3` fallito con zero frame; confrontare i valori delle preferenze dopo POR e provare seek/rimozione |
| Camera | Nuova radio scroll7: anteprima/scatto 00000001, foto riaperta dopo POR; una nuova anteprima ha fallito Runtime PM/CSI | Isolare ripetibilita preview dopo POR; foto persistente non qualifica quel riavvio |
| Storage p4 | Nuova geometria: foto 00000001 e WAV con hash invariati e riaperti dopo POR; nessun backup esterno | Quote e fault volume/identita; conservare i file nel collaudo triage8 |
| Microfoni | Nuova radio: WAV stereo 10 s salvato su p4, riprodotto e riascoltato dopo POR con audio speaker e SHA invariato | Dopo FM/DAB controllare MIC Bias senza correzione manuale; associare J18/J19 ai lati fisici |
| DAB | Nuova radio scroll7: Play indice 3 NAK fe; triage8 aggiunge offline gate del totale DB | Confrontare indice/metadati attuali e catalogo, poi Play; nessuna ClearDB |
| FM/RDS | Audio scroll7 qualificato; cache e cancel/Stop corretti offline in triage8 | Cache dopo POR e Camera/Microfono->FM; nomi same-tune/qualita restano separati, strength/stereo non bastano |
| Bluetooth: stato UI | Aggiornare lo stato cuffie nelle Impostazioni; intermittenze audio chiuse sulla conferma utente del 15 ottobre (ultimo ascolto fluido) | Connettere/disconnettere con Impostazioni aperte e confrontare testo UI e stato reale. [Dettagli](ram-test-6.18/bluetooth-status.md#bug-attuali-segnalati) |
| Bluetooth: copertura | Cambio CD speaker->Beats durante Play e casi di errore UI | Confermare anche routing FM/DAB->BT, non qualificato nelle prove precedenti |
| Arresto U24/U28b | Arresto integrato con Web/CD/BT e servizi attivi | Cleanup, sync, smontaggio p10 e halt dalla UI; poweroff elettrico ancora non dimostrato |
| Ora e batteria | Retention a radio realmente spenta e misure energetiche | Confrontare RTC dopo arresto; INA226 con multimetro, LTC2944 con parametri da schema |
| Cellulare dati | Servizio e UI integrati offline; nessun gate hardware chiuso | PWRMON/USB/AT prima di SIM/PPP, poi DNS/HTTP/Web e cleanup |
| Volume Bluetooth | Autorita del livello PCM alla radio; guadagno backend esplicito a ogni apertura | Manopola destra, mute e reconnect Web/CD su Beats |
| Integrazione U29 | Dimostrazione v1 ripetibile della stessa release | POR, cambi sorgente, rete/audio, input, errori, update/rollback e arresto |
| Polishing UI U30 | Design e finitura visiva v1 fedeli alle immagini di riferimento | Confronto schermata per schermata a 1024x600 e verifica sul display reale; [criteri](ram-test-6.18/prototype_ui.md#u30-polishing-ui-del-prototipo-v1) |

Camera: schermo intero, swipe, zoom e rotazione sono richiesti ma non
collaudati; Elimina richiede rifinitura e prova. Un eventuale ampliamento
dello spazio richiede inventario e migrazione conservativa delle foto, senza
estendere implicitamente le scritture oltre p10.

## Prototipo v2: manutenzione e aggiornamenti remoti

Feature richiesta: accesso SSH e aggiornamento dell'app via rete. Solo
pianificata, non implementata ne qualificata; non modifica il bundle v1
`p4-dfda89df0e10fa3c` gia collaudato con difetti; YouTube6/scroll7 e il successore offline di repair5.

- Prima fase: server SSH ARM sulla LAN, accesso con chiavi, identita host
  persistente e IP visibile nella UI. Trasferimento separato dall'installazione;
  misurare velocita, carico CPU e ripresa dopo perdita rete. Conservare la
  seriale per boot e recupero.
- Installazione: riutilizzare i gate di identita, hash, spazio reale e
  transazione p10, con sync, ritorno RO e rollback v15 conservato. Trasferire
  solo componenti cambiati, riusando il runtime Browser verificato per hash.
- Seconda fase: download HTTPS con verifica TLS e manifesto firmato,
  verifica di compatibilita e integrita prima dell'attivazione. Progettare
  e collaudare gestione delle interruzioni, controllo dell'avvio e rollback
  automatico prima di considerarli disponibili.
- Accesso fuori LAN tramite VPN; nessuna esposizione diretta di SSH su
  Internet. Definire gestione/revoca delle chiavi e privilegi di manutenzione.

Gate iniziale v2: scegliere e verificare offline il server e le dipendenze,
poi provare autenticazione e trasferimento in LAN senza installare. Le
scritture restano soggette al piano concreto e all'autorizzazione esplicita;
questa pianificazione non autorizza modifiche alla radio o a U-Boot.
Procedure persistenti di riferimento: [sistema/UI](ram-test-6.18/prototype_ui.md).

## Perimetro e limiti

Le coppie audio qualificate sono nella [matrice UI](ram-test-6.18/prototype_ui.md#matrice-audio).
Non estendere una prova su Beats Fit Pro a tutte le cuffie o una prova del
codec a ogni sorgente. Le procedure RAM conservano il vincolo eMMC non montata;
il sistema persistente usa transazioni, sync e ritorno in sola lettura.

LTE e integrata nella candidata app offline (SIM/APN, PPP, selezione rete e
cleanup), ma non qualificata live; [procedura e limiti](ram-test-6.18/cellular-status.md).
Batteria/energia INA226/LTC2944 restano esplicitamente aperte per una fase successiva.
DVD dati/video, masterizzazione, Bluetooth ricevente, autofocus/5 MP, sveglie
e funzioni ulteriori non sono risultati v1 acquisiti. Nessuna modifica hardware
e richiesta per completare i percorsi gia dimostrati.
