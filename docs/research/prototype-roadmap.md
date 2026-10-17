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

**Prima attivita alla connessione:** candidata integrata
`p4-f18f3d3cd80c5b95` (`v1-wifi-r7`) pronta offline,
continuazione della r6 con sicurezza Wi-Fi estesa, nomi rete/dispositivi e NTP automatico, identita coerente,
fix Bluetooth/bias/cleanup, recupero Microfono, ownership PPP atomica e log
diagnostici volatili. [Contenuto, verifiche e recupero](ram-test-6.18/prototype_ui.md#candidata-integrata-v1-per-la-nuova-radio).
Rileggere CID/UUID/geometria/hash, predisporre recupero seriale (p6 non ha
rescue Linux), staging p10 e boot temporaneo; poi foto/WAV p4, hash,
riapertura dopo POR e arresto sicuro. Conservare Android p4/p5 e il boot
attuale; nessuna formattazione. Le prove offline non chiudono i gate sotto.

| Area | Risultato necessario | Prossimo controllo discriminante |
| --- | --- | --- |
| Browser r8 | Chromium corrente ARM da sorgente, sandbox e UI implementate; compilazione/confezionamento finali aperti, prove PC senza qualifica hardware | Prima boot esclusivamente RAM per kernel/namespace/driver senza browser; l'immagine browser separata richiede un trasferimento in RAM o staging futuro verificato. Poi sandbox, Back/riapertura, memoria, TLS/ora e regressioni legacy. [Stato](ram-test-6.18/prototype_ui.md#r8-browser-in-sviluppo-offline) |
| Wi-Fi r7 | Personal, Enterprise, Open/OWE e legacy inclusi offline; nessun nuovo metodo qualificato | WPA2 poi SAE-only/PMF in RAM; successivamente OWE/EAP/legacy, profili dopo POR e rollback. [Gate](ram-test-6.18/wifi-network-validated.md#candidata-r7-costruita-offline) |
| microSD U18-U20 | Indice e ascolto WAV/MP3 sulla radio; oggi verificati solo offline | Identificare USB2244 `0424:2240` nel sistema persistente, poi lettura RO e un WAV |
| Camera | V15 installata e avviata da POR; un bind, anteprima, record 27/28 scena e 29 barre salvati/verificati, nuova foto vista; 29 record validi alla scansione dopo POR | Riaprire visivamente un nuovo record dopo POR; audit CSI finale ancora non disponibile |
| Storage p4 | 26 foto originali conservate, v15 attivata; tre nuove foto e nuovo WAV con hash/sidecar, p4/p10 smontate clean dopo la prova | Riapertura nuova foto/WAV dopo POR, quote, fault volume/identita e rollback v15->v14 conservativo |
| Microfoni | WAV precedente riaperto dopo POR e nuovo WAV stereo 10 s salvato/riprodotto su p4, hash coincidente | Riaprire nuovo WAV dopo POR; dopo FM/DAB controllare MIC Bias senza correzione manuale; associare J18/J19 ai lati fisici |
| DAB | POR della release persistente e qualifica degli altri multiplex | Radio1 dopo POR; ascolto EMMEDAB con stato T4B annotato |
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
