# Verso il prototipo v1

La base persistente U26/U28a e completata; anche preferenze, reti e bond U27
sono collaudati. Non occorre ripetere l'installazione iniziale. Lo stato
puntuale delle funzioni e nella [matrice](peripheral-status.md).

La nuova radio con CID `150100384753443452137d1358903400` e ora il target
di lavoro. Ha Linux v15 e Home in autoboot da p10, ma Camera e Microfono
non salvano su p4. Le prove v14/v15 di foto e WAV riportate sotto sono della
radio precedente; non sono gate chiusi sulla nuova. Stato e identita in
[sistema/UI](ram-test-6.18/prototype_ui.md#nuova-radio-in-uso-dal-15-ottobre-2026).

## Risultati acquisiti

Linux/UI in autoboot, aggiornamento seriale della sola app e rollback;
FM con sintonia, volume, mute e Stop; Wi-Fi WPA2; catalogo e audio Web;
CD e relativi controlli; Web/CD verso Beats Fit Pro; luminosita, timeout,
standby, ora e arresto Linux. DAB Radio1 e stato ascoltato anche dalla app
persistente. Camera VGA, galleria persistente e microfoni hanno prove dedicate.

## Lavoro aperto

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
| Browser r8 | Prima del resize: Home e google.com visibili, YouTube fallito senza video/audio qualificati nel bundle p4-dfda89df0e10fa3c | YouTube6/scroll7 originale resta offline e incompatibile con la nuova geometria. Preparare variante identificata, poi pipe/local e clip controllata nella sessione successiva. [Piano](ram-test-6.18/prototype_ui.md#youtube6-con-barra-laterale-scroll7-offline) |
| Wi-Fi r7 | Personal, Enterprise, Open/OWE e legacy inclusi offline; nessun nuovo metodo qualificato | WPA2 poi SAE-only/PMF nel boot integrato; successivamente OWE/EAP/legacy, profili dopo POR e rollback. [Gate](ram-test-6.18/wifi-network-validated.md#candidata-r7-costruita-offline) |
| microSD U18-U20 | Sulla nuova radio: exFAT RO, 54 file e WAV udibile; salvataggio preferenze fallisce dopo la selezione SD | In nuovo bundle validare `music_tab=4`, poi persistenza dopo POR senza remount ripetuti |
| Camera | V15 installata e avviata da POR; un bind, anteprima, record 27/28 scena e 29 barre salvati/verificati, nuova foto vista; 29 record validi alla scansione dopo POR | Riaprire visivamente un nuovo record dopo POR; audit CSI finale ancora non disponibile |
| Storage p4 | 26 foto originali conservate, v15 attivata; tre nuove foto e nuovo WAV con hash/sidecar, p4/p10 smontate clean dopo la prova | Riapertura nuova foto/WAV dopo POR, quote, fault volume/identita e rollback v15->v14 conservativo |
| Microfoni | WAV precedente riaperto dopo POR e nuovo WAV stereo 10 s salvato/riprodotto su p4, hash coincidente | Riaprire nuovo WAV dopo POR; dopo FM/DAB controllare MIC Bias senza correzione manuale; associare J18/J19 ai lati fisici |
| DAB | Bundle finale sulla nuova radio mostra `Errore DAB` | Isolare il primo comando di startup e il servizio Radio1; nessuna ClearDB |
| FM/RDS | Nome UI positivo same-tune e filtro di ascoltabilita | Cattura PCM riconoscibile e confronto con solo fruscio; strength/stereo non bastano |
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
