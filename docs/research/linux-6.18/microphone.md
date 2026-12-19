# Microfono

Nel candidato app, il riascolto di una registrazione usa il controllo
comune degli speaker interni. Il test host verifica il passaggio
0%-50%-0% durante il playback su entrambi i canali, con il jack chiuso.
[Scala e verifica hardware aperta](audio.md#manopola-muto-e-livello-relativo-delle-uscite).

## Consolidamento offline del 19 dicembre

Intenzioni di registrazione e ascolto con parametri immutabili e generazione
nel runtime comune Camera/Microfono. Letture dell'archivio con lease p4
condiviso, rilasciato prima dell'acquisizione o playback; il writer conserva
il proprio lock e conferma commit e RO. Il test writer/Stop e la verifica
R06 delle scritture sono passati offline. La scansione dei WAV conserva la
verifica degli hash; latenza con archivio popolato e concorrenza reale
con p10 sono ancora da misurare.
[Gate e prossimo test](application.md#consolidamento-offline-del-19-dicembre-2026).

## Regressione L01-L04, 21 novembre 2026

Dopo FM udibile e Stop sul boot temporaneo `p4-fac40b728d90e0a2`,
registrazione, Stop, riproduzione udibile e ritorno alla Home riusciti.
Il nuovo `m000006-s2-g0-f0.wav` e RIFF/WAVE PCM stereo 48 kHz 16 bit,
1.920.044 byte, SHA-256
`51de1f5c2c5a90927989dc29114751a1cb4863f1ff2f037c40cc7bd69881a1bd`.
Dopo playback p4/p10 RO e `tainted=0`. Writer pendente e interruzione
alimentazione restano prove separate.

## Live 4 novembre: writer e ritorno R07

Sul candidato `p4-6588a40f203526c6`, cancel in acquisizione phase 3
senza promozione WAV; registrazione normale con commit/directory-sync e
playback udibile. Con `RADIO_MIC_WRITER_OBSERVE_MS=3000`, generation 3:
`writer-observation-window phase=4`, `shutdown-accepted phase=4`, commit,
sync, rilascio e reaping prima degli umount. Dopo halt/POR R07, quattro WAV
con sidecar SHA concordi; record 4 riaperto e udibile secondo l'utente.
PASS mirato; nessuna perdita alimentazione durante writer provata.
[Evidenze](application.md#collaudo-live-del-4-novembre-2026-candidato-p4-6588a40f203526c6).

## Writer pendente: osservabilita e prova offline

Consegna 4 novembre **`p4-6588a40f203526c6`**, gate offline PASS
([risultati e hash](application.md#successore-bluetooth-writer-e-dab-consegna-offline-del-4-novembre-2026)).
La fixture ARM registra `shutdown-accepted phase=4`, poi commit/sync con
cancel attivo e reaping; archivio riaperto con SHA valido. Tracciamento
scritture: 11.523.186 byte esatti delle fixture, nessuna scrittura extra.
La qualifica live writer/ACK e rilettura dopo POR e quella del 4 novembre sopra; la fixture da sola non la dimostra.

La prova precedente con Arresta durante i 10 s di acquisizione non
dimostrava writer pendente: acquisizione RAM e scrittura p4 sono fasi
distinte. L'arresto lungo ora entra nel cleanup supervisionato con job
posseduto; standby corto conserva il comportamento differito.

`MIC_JOB` registra tempo monotono/generazione e richiesta, accettazione,
job attivo, cattura, writer, cancel, commit/sync e reaping. Fasi numeriche
0 idle, 1 accepted, 2 active, 3 hardware, 4 writer, 5 sync, 6 done.
`shutdown-request` e `shutdown-accepted` osservano la fase atomica, senza
join o accesso storage dalla UI. `done-awaiting-reap` non autorizza rilascio;
serve `reaped`, seguito dalla conferma dei lease/RO/shutdown.

Fixture con WAV temporaneo reale scritto e fsync: barriera prima del commit,
richiesta di chiusura mentre busy, completamento del commit e raccolta,
riapertura archivio con SHA valido. Cancel prima del writer scarta la cattura;
cancel dopo ingresso transazione completa commit e rilascio prima di chiudere.
Fault rename/sync e residui conservati hanno controlli separati. Il riavvio
del servizio host non equivale a POR o durabilita eMMC.

Procedura usata per il live discriminante: `RADIO_MIC_WRITER_OBSERVE_MS=3000` nell'ambiente
di un restart app controllato mantiene per massimo 3 s il WAV temporaneo
gia sincronizzato prima del commit. Disabilitato normalmente; non simula
ioctl bloccate. Richiedere Arresta su `writer-observation-window` e verificare
la stessa generation con `shutdown-accepted phase=4/5`; altrimenti NON
CONCLUSIVO. Dopo commit/reaping, sync/smontaggi/halt e POR concordato,
verificare inventario e SHA/sidecar e playback su R07. Nessun taglio di
alimentazione durante scrittura autorizzato da questo piano.
[Procedura completa](../../../tools/ram-test-6.18/corrective-r07/pending-live.txt).


## Prototype 1 R07 live, 29 ottobre 2026

Dopo FM/DAB, l'utente conferma voce registrata, playback, riapertura e Cancel.
Nuovo `m000002-s2-g0-f0.wav` su p4, 1920044 byte, SHA-256
`96da16b303f03edcf38d67abdb668670e6559ba2832e5f5749be8f99d2980c4c`
coincidente con sidecar; `MIC_SAVE_RESULT stage=directory-sync ok=1`,
`MIC_CLEANUP safe=1`, p4 RO. File riletto dopo stop/start e POR. Il WAV
`m000001...` precedente e conservato.

Fase corrente offline. Le prove sotto appartengono alle unita e agli artefatti
indicati, non qualificano automaticamente il refactoring. Prima di una riprova
seguire il [contratto comune](README.md#contratto-comune), identificare target,
artefatto e recupero; nessuna operazione live e autorizzata da questo documento.

### Microfono

Sulla nuova radio scroll7 il duale J18/J19 ha registrato un WAV stereo 48 kHz
di 10 s su p4, con SHA concorde e playback udibile anche dopo POR. Il blocco
iniziale v15 dell'identita p4 e superato. Restano bias dopo FM/DAB e associazione
dei lati fisici; [prove e limiti](application.md#youtube6-con-barra-laterale-scroll7-offline).
Le registrazioni r4/v14/v15 sotto documentano le sessioni della radio precedente.

In R06 offline la suite del servizio ha rivelato una race nella fixture: lo
snapshot `busy=false` poteva precedere il join del worker e il successivo
comando veniva respinto. La prova ora attende esplicitamente il comando
recuperabile ed e passata 20 ripetizioni consecutive. Non e una modifica al
servizio o una nuova prova hardware. Nel gate R06 offline il worker reale
registra in una sequenza SD/Web/Camera/Browser con lease condivisi e viene
chiuso prima del ritorno a SD; fault e reaping restano verificati nei contratti
transazionali separati. Non e una misura di durabilita p4.

J18/EXTMIC, J19/MIC2 e duale sono verificati per voce, registrazione e
playback dalla UI RAM r4. L'utente riconosce la voce e distingue singolo/duale;
lati fisici delle capsule non ancora associati. La prova r4 era in RAM;
la persistenza successiva e descritta sopra. J18 usa EXTMIC, non il MIC1 ordinario del jack.

#### Schema e unita osservata

Riesaminati visivamente [RN_BOARD](<../../../hardware/10. Board/10.4 rn_board.pdf>)
rev. 04_00_04 del 17/09/2018, pp. 16 e 23, e
[RN_CB](<../../../hardware/10. Board/10.6 rn_cb.pdf>) p. 1:

| Sorgente fisica | Collegamento documentato verso U32 MAX98089 | Selezione del candidato |
| --- | --- | --- |
| J18, pin 2 segnale/bias, pin 1 massa | L45/C251 -> EXTMICP pin 39; L80/C388 -> EXTMICN pin 38; R275 2,2 kohm da MICBIAS | External MIC Mux = 1, preamplificatore MIC1 |
| J19, pin 2 segnale/bias, pin 1 massa | L47/C254 -> MIC2P pin 42; L81/C390 -> MIC2N pin 43; R277 2,2 kohm da MICBIAS | External MIC Mux = 0, preamplificatore MIC2 |
| Jack J8 pin 1 | R13 -> J3 pin 2 -> J26 pin 2, rete MIC -> L42/C239 -> MIC1P pin 40; bias R644 2,2 kohm | MIC1 ordinario, solo diagnostica CLI |

J18/J19 hanno accoppiamento da 1 uF e filtri RF: **J18 e EXTMIC, non il
MIC1 ordinario del jack**. EXTMIC puo riutilizzare il preamplificatore MIC1;
questo spiega perche i nomi delle sorgenti fisiche e dei controlli ALSA non
coincidono. Il [datasheet MAX98089](https://www.analog.com/media/en/technical-documentation/data-sheets/max98089.pdf),
tabella 3, descrive EXTMIC[1:0], richiede INAEN disabilitato e distingue i
microfoni analogici dai digitali. MICBIAS nominale e 2,2 V: non e una misura
sulla radio. Non dedurre bias effettivo o integrita del cablaggio da un ACK I2C.

L'utente riferisce revisione 4 e ha osservato **J18 e J19 entrambi popolati,
con due microfoni distinti ai lati della radio**. Modello, orientamento e
associazione lato/connettore restano ignoti. Non sono disponibili multimetro,
capsula nota o accessorio jack; il prossimo test usa le capsule esistenti.
Una capsula analogica non si enumera come una periferica USB: ALSA enumera
il codec. L'identificazione delle due capsule richiede una risposta acustica
selettiva, non solo probe, registri o PCM non vuoto. Il comando Android vendor
`SetMic` non e un prerequisito dimostrato del percorso Linux ALSA.


#### Configurazione e artefatto qualificato

R4 aggiunge il kcontrol regmap `External MIC Route` (None/MIC1/MIC2);
il mux DAPM del kernel precedente era orfano. J18 usa il preamplificatore
MIC1, J19 MIC2; duale WAV L=J18/R=J19, non lati fisici certificati.
48 kHz stereo S16_LE, 10 s dopo 1 s di assestamento sullo stesso PCM,
PGA raw 20 (+9 dB), boost 0/+20 dB. Filtro opzionale AVFLT=5 Music:
non chiamarlo 200 Hz. INAEN, bypass, mux e AGC vanno controllati.

Bundle `firmware/ui-prototype/microphone-bundle-r4/bundle/` con manifesti
e `boot-ram.txt`; CRC kernel `ffde9e30`, initramfs `598634bf`, DTB `aa56399d`.
Kernel SHA-256 `eb11745e6b52d87773d2589e029b608a4ad1c133dd9f6ba0a34200facb8773bb`.
Sorgenti `tools/prototype-ui/microphone/`, `patch-codec.py`,
`build-codec-kernel.sh`, `build-bundle.sh`, pagina `ui/microphone_view.c`.

Archivio RAM `/tmp/radio4g-microphone`, massimo 24 WAV, circa 46 MB;
hash verificato prima dell'ascolto, nessuna sovrascrittura automatica.
Il percorso `/persist/radio4g-data/microphone-v1` esiste nel codice ma non
e collaudato. Camera/scansione FM/microfono mutuamente esclusivi; nessun
autoplay. Playback con offset medio rimosso, guadagno 1 e raw massimo 16;
originale invariato. Amplificatore spento durante cattura.

La candidata p4 offline sposta l'archivio a `/data/radio4g/v1/microphone/`,
con tetto di 256 MiB e 64 WAV, transazione separata da U27/p10 e rifiuto se
il volume non e identificato e montato. I WAV r4 provati erano temporanei
RAM: l'inventario p10 in sola lettura non ha trovato un archivio Microfono
persistente. Sul bundle p4 v14 la UI ha salvato un WAV stereo di 10 s
(1.920.044 byte) in `/data/radio4g/v1/microphone/`, con SHA-256
`1c7e238e65737a6431443d0a9ac52e5d4655c5f216e5d362e322a7879db719a3`
coincidente con il sidecar; l'utente ha confermato registrazione e playback
udibili. Il file era ancora presente prima dell'arresto sicuro, ma la
riapertura dopo POR, i limiti di quota e i fault di volume/identita non
sono stati provati. Non estendere il risultato ai due bug Bluetooth noti.

Con v15, il WAV v14 e stato riaperto e ascoltato dopo POR. Un nuovo WAV
stereo di 10 s, `m000002-s2-g0-f0.wav`, 1.920.044 byte, SHA-256
`885119654f188b06151c6b13cc784ed50ba473d87e2397f8f8ed6cdb06f57084`
coincidente col sidecar, e stato registrato e ascoltato; l'utente ha
confermato entrambi. Cleanup Microfono sicuro. Riapertura del nuovo WAV
dopo POR, quote limite e fault di volume/identita restano aperti.

#### Prove e limite di cleanup

J19 +20 dB: voce chiara su PC e speaker, hash
`e54b0a516a6627bd7e177f4951f111a8c575969f15e6ebd32a1db7d43e39034b`.
J18 +20 dB: zero saturazioni, mux `01` durante cattura e `00` dopo;
hash `1df1cfec4eab70763e66223eafb90cdc10dfaec4029979869b72ad072f78277e`.
Duale: canali differenti, hash
`21cfcfe7d72f883e7492c814e694ba97636493abfd611893da725a4e5a2a7c7c`.
Hash target/host concordi, originali e derivati per canale conservati.
Per J18 una riga kernel interposta e stata rimossa solo dalla copia di
decodifica: il log grezzo resta intatto, SHA finale verificato.

Tre WAV UI r4 J18/J19/duale a boost 0 sono stati registrati e riprodotti,
voce fedele confermata; quei WAV erano ancora in RAM, non esportati.
FM e DAB ascoltati nella stessa UI, Wi-Fi con IP/DNS; nessun ascolto Web
concluso prima della finestra 600 s, camera non riprovata.

Cleanup microfono passato dopo cattura/playback. **Dopo FM/DAB MIC Bias
Switch era ancora On**, pur con UI_AUDIO_CLEANUP e GPIO sicuri. Solo dopo
spegnimento manuale di bias, Speaker Volume e Speaker Switch il check
finale e passato con `tainted=0`: correggere il cleanup automatico.
Il fix successivo di etichetta sorgente in `service.c` non era nel binario live.

Evidenze: `firmware/evidence/serial/2026-10-11-microphone-r2-live/` e
`2026-10-11-microphone-r2-live-transfer/`; includono anche r3/r4,
manifesti e WAV esportati. Non eliminarle in base al nome r2.

#### Prossimo controllo ripetibile

Dopo POR RAM e CRC del bundle, `radio4g-microphone-lab 600`.
Registrare frasi distinte vicino alle due capsule, duale e ingressi isolati;
ascoltare separatamente i canali per associare connettori e lati.
Esportare prima di spegnere:

```sh
radio4g-microphone list
radio4g-microphone-export NOME.wav
radio4g-microphone-check final
python tools/prototype-ui/microphone/analyze.py RX_CAPTURE NUOVA_CARTELLA --serial-name NOME.wav
```

Usare il nome reale. Il parser verifica lunghezza/hash e conserva originali
e derivati; per un WAV gia trasferito richiede `--sha256 HASH_TARGET`.
Ripetere il check finale dopo FM/DAB senza correzioni manuali; bias, ADC,
preamplificatori, speaker e tuner devono risultare spenti. Il PCM non vuoto
o due canali correlati non identificano da soli due capsule.


## Riferimento per regressioni

Ripartire dal bundle e dalla configurazione qualificati sotto, con acquisizione
duale e ingressi isolati, export WAV e SHA prima dello spegnimento. Per un
problema p4 distinguere cattura, commit e rilettura dopo POR; per rumore/silenzio
controllare routing e bias prima dei decoder. [Codec e cleanup](audio.md)
sono condivisi. I fix offline non chiudono il bias dopo FM/DAB.
