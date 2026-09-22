# Stato DAB e gate di ripresa

## Decisione

Il controllo seriale e la procedura di scansione DAB sono verificati, ma nessun ensemble live e stato ricevuto. Ricezione, decodifica e audio DAB non sono collaudati. Il risultato non mette in discussione FM, codec, amplificatore o speaker, gia verificati end-to-end.

Non ripetere una AutoSearch generica senza una nuova condizione di prova.

## Evidenze confermate

- Modulo Keystone `T4B-6D60CDB-1.2`, MCU `0.0.8.10`.
- Coassiale seguito visivamente dall'antenna fino a `CON2`, ingresso combinato FM/Band III.
- UART5 PIO 115200 8N1, Reset, Ready, versione e comandi STREAM funzionanti.
- `ClearDBandReboot=1` ha eliminato 75 record storici; `GetTotalProgram` e passato a 0.
- Sonda diretta e Oceanus originale usano `DABAutoSearch(0,40)`, corrispondente all'intera Band III europea 174,928-239,2 MHz.
- Scansioni con sonda, Oceanus, radio verticale, vicino alla finestra e all'esterno hanno ricevuto ACK, attraversato gli indici fino a 40 e concluso normalmente in Stop con zero servizi freschi.
- `SetStereoMode(1)` dopo AutoSearch e stato accettato e riletto correttamente.
- FM a 99,6 MHz nella stessa sessione entro in Playing con strength 92-98, confermando controllo T4B e percorso FM.
- Gli speaker non furono abilitati senza un servizio DAB in Playing.

## Protocollo preservato

`DABAutoSearch` e specifico DAB, cancella e ricostruisce il database e usa start/end `uint8`. Il range europeo verificato e 0..40. Durante la scansione:

1. inviare AutoSearch e richiedere ACK;
2. interrogare `GetPlayStatus` senza timeout arbitrario;
3. durante `Searching` interrogare `GetSearchProgram`;
4. accettare Sorting e Reconfiguring come stati intermedi;
5. a Stop leggere `GetTotalProgram` fresco;
6. solo con totale positivo enumerare, selezionare e portare un servizio a Playing;
7. aprire prima il gate ADC INB1/INB2 e soltanto dopo una breve finestra speaker.

La sonda `tools/ram-test-6.18/dab/t4b-dab-probe.c` esegue `ClearDBandReboot`, modifica il database interno del tuner e deve essere lanciata soltanto manualmente. Non scrive eMMC e non abilita gli speaker.

## Candidati esclusi o indeboliti

- Range o comando errato: smentito da API, demo, Oceanus e sonda.
- I 75 nomi come ricezione corrente: smentito dal ClearDB; erano record legacy.
- `DAB_EN`: scansioni equivalenti a 0 e 1.
- `ANT_V`: R666 e non montata; il riferimento Keystone lascia il pin aperto. Non alimentare TP212.
- J63: forza il ramo `PWR15_EN -> Q74 -> 3V3_DAB`; non seleziona RF o modalita. Lasciarlo invariato.
- Percorso audio a valle: verificato con FM e incapace di spiegare zero ensemble.
- Solo posizione indoor sfavorevole: non esclusa, ma indebolita da prove esterne e in piu assetti.

L'estensione, retrazione e riestensione dell'asta non produssero una variazione FM coerente e reversibile; questo non qualifica l'efficienza in Band III.

## Difetto Oceanus da non replicare

Oceanus puo associare un frame asincrono alla richiesta sincrona sbagliata quando il contatore seriale ricicla. La nuova implementazione deve correlare seriale, famiglia e messaggio, separare le notifiche asincrone e usare timeout e retry espliciti.

## Incognite residue

1. Campo DAB disponibile nel luogo e nell'istante della prova.
2. Efficienza e terminazione RF asta-cavo-`CON2` in Band III.
3. Guasto specifico del front-end o decoder DAB del T4B, compatibile con FM funzionante.

La sola radio non separa questi casi. Non sono giustificate patch persistenti o modifiche hardware.

## Gate minimo per riprendere

Serve almeno uno fra:

- ricevitore DAB noto funzionante nello stesso punto e momento;
- antenna Band III nota collegabile senza modifica permanente;
- generatore o sorgente RF DAB nota;
- multiplex ricevibile confermato nello stesso punto, seguito da scansione mirata.

Se il riferimento riceve e il T4B resta a zero, investigare antenna, terminazione e front-end. Se entrambi restano a zero, cambiare posizione prima di modificare la radio.

## Artefatto e cleanup

Confronto Oceanus e sonda: `firmware/ram-test-6.18/artifacts-ram6d-oceanus-original/`.

- zImage 3.499.472 byte, CRC `d1a63470`;
- initramfs 4.875.690 byte, CRC `71041d5e`;
- DTB 33.762 byte, CRC `7894ba43`.

Ultimo cleanup: Stop ACK, tuner `0/0/1`, amplificatore `0/1/0`, rele `0/0`, volume 0/0, nessun Oceanus o processo sonda residuo e `tainted=0`.

Evidenze: `firmware/evidence/serial/2026-09-17T-dab-clear-db-recheck/` e `firmware/evidence/serial/2026-09-17T-outdoor-dab-final-2/`.
