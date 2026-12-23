# Radio4G · struttura dell’applicazione

La candidata `stabilization-1` mantiene gli eseguibili, i protocolli, il
layout installato e i record v1. Le [istruzioni di sviluppo](README.md)
coprono dipendenze, build e packaging. Il [registro di sistema](../docs/research/linux-6.18/application.md)
identifica installato e recupero.

## Dipendenze e responsabilità

- `src/core` definisce modello, risorse, controlli, player e validazione.
- `src/application` coordina le richieste. Le porte in `ports/features.h`
  legano funzioni e contesto. Gli adattatori forniscono le implementazioni.
  Il runtime smista comandi e snapshot. Trasporto, cattura, scansione, media,
  preferenze e connettività hanno unità di compilazione proprie.
- `src/services` contiene protocolli, cataloghi, decoder e client.
  Il coordinamento può importare i contratti puri. LVGL, pthread e accessi
  Linux sono esclusi dal dominio e dal coordinamento.
- `src/platform` ospita gli adattatori. `linux_main.c` compone i servizi ed
  esegue il ciclo principale. Controlli, accesso alle risorse e arresto sono
  in `linux/`. L’ingresso SDL e gli scenari del simulatore sono separati.
- `src/ui` trasforma gli snapshot in schermate e invia intenzioni.
  I callback non attendono i worker. Gli header `internal.h` appartengono
  esclusivamente al sottosistema indicato nel percorso.
- `components` raccoglie browser, camera, microfono e Wi-Fi. I processi
  mantengono le API e i percorsi runtime correnti. `packaging` contiene gli
  strumenti host e i servizi persistenti per il dispositivo.

## Durata delle operazioni

Il player mantiene la proprietà della risorsa fino alla conferma del
rilascio. Stop invalida gli avvii accodati. Le osservazioni tardive possono
finire la pulizia del proprietario, senza aggiornare una richiesta nuova.
Il supervisore distingue terminazione, rilascio e commit. Un timeout lascia
viva la struttura del worker. La chiusura di app runner e audio asincrono
può essere ritentata sullo stesso thread. Gli errori conservano componente,
codice specifico e, quando disponibile, errore nativo.

Ogni worker PCM possiede una sessione con filtro e handle Bluetooth.
La sessione seleziona la curva per uscita. Il filtro si azzera alla
discontinuità. Un blocco parzialmente scritto conserva l’elaborazione
già applicata. Il mixer locale gestisce il volume, Bluetooth applica
l’attenuazione software. CD mantiene il ricampionamento, FM/DAB la sequenza
T4B, Web e microSD condividono apertura e scrittura del dispositivo locale.

La sessione mantiene due banchi di biquad stereo. Il worker prepara i
coefficienti al cambio curva, completa la dissolvenza lineare di 30 ms e
preleva l'ultima richiesta disponibile. Un token di revisione impedisce a
un blocco precedente di confermare la nuova curva. La conferma riguarda
il PCM elaborato. Lo stato di salvataggio e l'uscita fisica sono separati.
Il confronto pubblica solo la curva temporanea, senza alterare i record v1.
Il parametro `pcm_level_t` identifica la scala applicata a monte. Usare
`PCM_UNSCALED` per ogni percorso senza attenuazione nota. Se cambia la
scala di un decoder, aggiornare anche il chiamante e le prove di livello.

Il repository di preferenze usa il codec v1 e la pubblicazione atomica dei
record in `platform/storage`. La transazione di volume mantiene identità,
lock, spazio, sync e ritorno in sola lettura. I dati p4 e p10 restano
separati. Il journal OTA rimane nel gestore abbinato all’initramfs.

## Migrazione dei comandi

Eseguire dalla radice con una build root esterna. Per la prima configurazione
dopo lo spostamento usare una directory di build nuova per ciascun target.
Una cache CMake conserva il percorso assoluto del vecchio sorgente.
I comandi storici inoltrano argomenti ed esito senza richiedere symlink.
Gli script da confezionare per il dispositivo si prelevano da `app/`.

| Ingresso sotto `tools/prototype-ui/` | Ingresso canonico |
| --- | --- |
| `build.sh`, `build-linux.sh` | `app/scripts/build/` |
| `run.sh`, `simulator.ps1`, `prepare-editor.py` | `app/scripts/development/` |
| `test-host-contracts.sh` | `app/scripts/development/test-host-contracts.sh` |
| `r01/check-boundaries.py` | `app/verification/boundaries/check-boundaries.py` |
| `r06/verify.py`, `r07/verify.py` | `app/verification/r06/`, `app/verification/r07/` |
| `package-*.py` | `app/packaging/` |

La [mappa completa](verification/legacy-commands.json) è la fonte per
rigenerare i wrapper. I tre file della ricetta FFmpeg restano insieme in
`app/scripts` perché la verifica confronta gli hash degli script originali.

## Verifiche offline

1. Eseguire `python3 app/verification/check-layout.py` e
   `bash app/scripts/development/test-host-contracts.sh`. Il secondo comando
   richiede soltanto l’albero dell’app e strumenti host. Comprende lo stress
   da 1.000 transizioni con player simulato.
2. Eseguire gli [scenari R07](README.md) con dipendenze locali. R01 controlla
   include ricorsivi e target. R07 confronta gli inventari di compilazione
   host e ARM, gli ELF e i payload delle due build. Include sanitizer e R06.
3. Per la compatibilità v1 eseguire
   `bash app/verification/persistence-compat.sh "$GATE/host/generated"`,
   dove `GATE` è la directory R07. Servono gli oggetti Git di
   `c60f4fa` e `bf2bf31`. Il test usa solo directory temporanee private.
4. Distinguere le prove con fixture dai collaudi della [matrice](../docs/research/peripheral-status.md).
   La ripetibilità dei payload riguarda due build della stessa revisione.

## Sessioni video

`core/video/session` definisce sorgente, motore, capacità, identificativo,
stato, osservazioni, esito ed evidenze di rilascio. Una generazione vecchia
non può riattivare una sessione in arresto. Il primo errore conserva la fase
in cui è avvenuto. Il ritorno a idle richiede tutti i rilasci previsti.

| Sorgente | Apertura e motore | Confine di responsabilità |
|---|---|---|
| File e titoli DVD | Worker locale, mpv | Il catalogo o il lettore conserva il supporto. Il worker gestisce figlio, PCM e ripristino KMS. |
| Link multimediale diretto | Broker del browser, mpv | Chiudere il video può lasciare aperto il browser. |
| YouTube | Flusso di ricerca, Chromium | Il tentativo identifica il player. Il launcher gestisce la superficie Wayland opzionale. |
| Camera | Runner di cattura | La sessione copre solo la superficie di anteprima. |

`application/video/coordinator` espone lo snapshot e instrada i comandi
tramite `video_backend_port_t`. Le aperture restano specifiche della sorgente.
Per cambiare motore aggiornare la selezione e le capacità in `video_begin`,
il binding applicativo e l'adattatore delle osservazioni. La UI non sceglie
il motore. Stop e Back passano direttamente al proprietario anche con coda
piena. Il browser mantiene i controlli nativi. Per mpv locale il protocollo
JSON correla le risposte ai comandi e distingue configurazione, avvio
e progresso. Un ACK o un evento di riproduzione non dimostrano che il
pannello abbia mostrato un frame.

`platform/media/local_pcm` condivide avvio decoder e percorso PCM con la
musica. `platform/video` isola IPC mpv, worker video e scanout Linux.
`config/mpv-output.json` centralizza le opzioni comuni e `ui/video/layout.h`
alimenta i controlli C e Lua. Il rilascio incerto del display impedisce
il riuso ottimistico della superficie. Un timeout da solo non libera risorse.
