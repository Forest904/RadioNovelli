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

**Prima attivita alla prossima connessione:** preparare offline e verificare
un initramfs v15 per la nuova radio con l'UUID p4 binario corretto nei tre
programmi UI, Camera e Microfono. Rileggere CID/UUID/geometria e gli hash
live; aggiornare il trio su p10 con staging e sync, quindi provare un file
Camera e un WAV su p4, hash, riapertura dopo POR e arresto sicuro. Il
remount RW/RO manuale di p4 e gia riuscito: il blocco osservato e nella
verifica d'identita dei servizi, da confermare dopo il fix. Conservare i
contenuti Android p4/p5; nessuna formattazione o cancellazione estesa e
necessaria per questo test. P6 su questa unita non contiene il rescue Linux
della radio precedente, quindi predisporre il recupero seriale prima della
selezione del nuovo boot.

| Area | Risultato necessario | Prossimo controllo discriminante |
| --- | --- | --- |
| microSD U18-U20 | Indice e ascolto WAV/MP3 sulla radio; oggi verificati solo offline | Identificare USB2244 `0424:2240` nel sistema persistente, poi lettura RO e un WAV |
| Camera | V15 installata e avviata da POR; un bind, anteprima, record 27/28 scena e 29 barre salvati/verificati, nuova foto vista; 29 record validi alla scansione dopo POR | Riaprire visivamente un nuovo record dopo POR; audit CSI finale ancora non disponibile |
| Storage p4 | 26 foto originali conservate, v15 attivata; tre nuove foto e nuovo WAV con hash/sidecar, p4/p10 smontate clean dopo la prova | Riapertura nuova foto/WAV dopo POR, quote, fault volume/identita e rollback v15->v14 conservativo |
| Microfoni | WAV precedente riaperto dopo POR e nuovo WAV stereo 10 s salvato/riprodotto su p4, hash coincidente | Riaprire nuovo WAV dopo POR; dopo FM/DAB controllare MIC Bias senza correzione manuale; associare J18/J19 ai lati fisici |
| DAB | POR della release persistente e qualifica degli altri multiplex | Radio1 dopo POR; ascolto EMMEDAB con stato T4B annotato |
| FM/RDS | Nome UI positivo same-tune e filtro di ascoltabilita | Cattura PCM riconoscibile e confronto con solo fruscio; strength/stereo non bastano |
| Bluetooth: bug aperti | Eliminare interruzioni audio regolari riferite su FM/DAB/Web e aggiornare lo stato cuffie nelle Impostazioni | Riprodurre sulla stessa build con log audio/link; confrontare stato UI e connessione reale. [Dettagli](ram-test-6.18/bluetooth-status.md#bug-attuali-segnalati) |
| Bluetooth: copertura | Cambio CD speaker->Beats durante Play e casi di errore UI | Confermare anche routing FM/DAB->BT, non qualificato nelle prove precedenti |
| Arresto U24/U28b | Arresto integrato con Web/CD/BT e servizi attivi | Cleanup, sync, smontaggio p10 e halt dalla UI; poweroff elettrico ancora non dimostrato |
| Ora e batteria | Retention a radio realmente spenta e misure energetiche | Confrontare RTC dopo arresto; INA226 con multimetro, LTC2944 con parametri da schema |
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

LTE resta una candidata RAM non qualificata, con [procedura dedicata](ram-test-6.18/cellular-status.md).
DVD dati/video, masterizzazione, Bluetooth ricevente, autofocus/5 MP, sveglie
e funzioni ulteriori non sono risultati v1 acquisiti. Nessuna modifica hardware
e richiesta per completare i percorsi gia dimostrati.
