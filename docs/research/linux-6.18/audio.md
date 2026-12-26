# Audio: MAX98089 e percorso condiviso

## Stato del pilota

L’utente conferma il funzionamento dell’equalizzatore. Mancano misure
per uscita e verifica del bypass Browser. La [curva unica](../../product.md#equalizzatore-globale)
è un requisito successivo, ancora da implementare.

## Sessioni audio di stabilization-1

CD, microSD, Web e tuner usano una sessione per worker con filtro e
uscita Bluetooth. Il test di stress usa il player reale e un adattatore
simulato. Copre 1.000 cambi sorgente, eventi tardivi e Stop, con controllo
dei descrittori e dei figli a ogni ciclo. Non misura continuità del PCM
né durata dell'amplificatore. Restano da provare le transizioni fisiche.

## Equalizzatore del pilota

### equalizer-1

Il calo di volume e il poco contrasto sono stati riferiti su Web con speaker
interni. Il confronto del filtro senza attenuazione a monte con `aa22fc9` comprende 1188 misure
(9 curve, 2 frequenze di campionamento, 66 toni per curva e frequenza).
Scarto massimo dal modello indipendente 0,0143 dB, dalla versione precedente
0,0051 dB. Il margine statico riduce anche le frequenze non enfatizzate.
Non è emerso un errore di livello stazionario del filtro che spieghi da solo
il sintomo. Restano da misurare decoder, mixer e resa acustica insieme.
Il CD mantiene la riduzione di due bit prima del filtro e il ricampionamento
Bluetooth. Lo speaker esterno condivide il profilo interno.

Il decoder Web applica già un fattore 0,5 e CD e microSD audio 0,25.
Per evitare di sommare interamente le attenuazioni, il calcolo del
pre-guadagno recupera fino a 3 dB sul Web e 6 dB su CD e file audio.
Restano circa 3 e 6 dB rispettivamente per picchi e ricampionamento.
Video locale, DVD e tuner conservano tutto il margine, Browser escluso.
Il test locale MP3 a 80 Hz con decoder e worker Web reali e uscita simulata
ha misurato 0, +2,987, −5,175 e 0 dB alternando Naturale, Bassi profondi,
Voce e parlato e Naturale. Le scritture corte verificano anche il riuso
del blocco già elaborato. Queste misure precedono il mixer.

Le tre scale di ingresso sono state confrontate su host con ASan/UBSan
e su ARM/QEMU. Tutte le 3564 risposte coincidono a cinque decimali in dB.
Scarto massimo dal modello sotto 0,015 dB. Prova di 1000 cambi per frequenza
e transizioni fra preset con conferma di fine dissolvenza. Il simulatore ha
verificato il richiamo e la rimozione confermata dei vecchi preset.
Confronto interattivo locale in `$RADIONOVELLI_BUILD_ROOT/eq1/equalizer-1.html`.

Il DSP usa biquad stereo a doppia precisione e transizioni di 30 ms.
Il test con rumore rosa, multitono e impulso a livello ridotto controlla
i limiti S16. Con onde quadre a fondo scala alcune curve raggiungono
gli estremi S16 anche con il margine statico. Il test conta i campioni
agli estremi, inclusi quelli già a fondo scala in ingresso. Nessun limiter.
Sul dispositivo confrontare Web sullo stesso estratto a volume invariato,
Naturale e Bassi profondi, poi voce, jack, Bluetooth e transizioni FM/DAB.
Verificare pressione sonora, distorsione, interruzioni e costo CPU sul target.

### Versioni precedenti

Su `consolidation-3` l'utente percepisce un effetto lieve. La candidata
`stabilization-1` mantiene temporaneamente ±6 dB su tutte le uscite,
in UI, DSP e scritture v1. Curve e preset sperimentali con valori
±7 o ±8 vengono limitati in memoria e normalizzati al successivo
salvataggio esplicito del record. Valori oltre ±8 restano invalidi.
Prima del rollback a un lettore limitato a ±6 verificare anche i record
sperimentali ancora su disco. Confrontare bypass, livelli e distorsione
agli estremi sulla stessa sorgente. Verificare anche la rilettura dei
preset esistenti. [Prove CD ed EQ](application.md#collaudo-audio-di-consolidation-3).

## Ricollaudo PCM, 1 dicembre 2026

L'app `8cbedb59...` usa un buffer microSD audio di 2 s con avvio dopo 1 s
e tenta `pcm_prepare` sugli `EPIPE`. R07 PASS offline. Sulla radio il CBR
44,1 kHz arriva alla fine ma resta intermittente, con ripetuti
`WEB_PCM_UNDERRUN_RECOVER`; il VBR 48 kHz e Stop funzionano. La causa del
primo underrun va misurata sul sink ALSA prima di dichiarare la correzione.
La build precedente `8a2e84b7...` ha superato FM 98,7 MHz verso Beats Fit
Pro, mute e Stop, con `INB-ADC-BT` e `BT_AUDIO_CLOSE safe=1`.

## Transizioni sulla nuova radio, 30 novembre 2026

Con FM 98,7 MHz udibile, speaker verso cuffie cablate, mute/ripristino e
Stop sono riusciti secondo l'osservazione dell'utente; il log registra
reinizializzazione codec e Stop. FM verso Beats Fit Pro con jack scollegato
non trasferisce l'audio: rimane sugli speaker nonostante BlueZ e BlueALSA
connessi. La prova sulla build successiva `8a2e84b7...` e riportata sopra.
Per microSD il WAV 48 kHz e MP3 48 kHz funzionano, mentre due MP3 44,1 kHz
terminano con errore file; il decoder isolato produce tutti i frame del
controllo CBR. Prossimo discriminante: log mirato del write PCM e riprova
CBR/VBR dopo update app. Cattura COM8:
`firmware/evidence/serial/media-audio-20261130-raw.log`.
Sul WAV microSD, cambio EQ percepito lievemente senza interruzione,
mute completo, ripristino e Stop riusciti secondo l'utente.

## Contesto delle prove precedenti

FM/speaker e WAV hanno percorsi live qualificati; sulla nuova radio scroll7 il WAV
stereo e stato salvato e riascoltato dopo POR. Restano bias dopo FM/DAB, lati
fisici dei microfoni e uscite aggiuntive: roadmap L02/F02/F03/F09.

La [roadmap](../../roadmap.md) e la
[matrice periferiche](../../qualification.md) distinguono obiettivi e prove.
Le procedure e gli artefatti sotto conservano il proprio perimetro storico;
non autorizzano nuove connessioni o promozioni hardware.

## Percorso qualificato

```text
antenna -> Keystone T4B -> LOUT/ROUT -> MAX98089 INB1/INB2
        -> mixer speaker -> TPA3116D2 -> rele -> speaker L/R
```

Sono verificati da cold boot RAM:

- reset, Ready e versione T4B su UART5 PIO;
- ricerca FM con 78 risultati unici fra 87,6 e 107,4 MHz;
- RDS same-tune a 87,6 MHz: PI `0x5201`, PS `R1`, radiotext coerente;
- segnale T4B separato su INB1/INB2;
- speaker interni ed esterni L/R separati;
- cuffie L/R e percorso analogico T4B verso il jack;
- cleanup completo con `tainted=0`.

Quella baseline FM non qualificava prestazioni RF/audio assolute, DAB o
microfoni; le prove successive dei microfoni sono documentate sotto.

## Artefatto ram6b

Directory locale: `firmware/ram-test-6.18/artifacts-ram6b-time32-pio-capture/`.

| File | Byte | SHA-256 | CRC32 U-Boot |
| --- | ---: | --- | --- |
| `zImage` | 3.499.472 | `75903c4349490c027c40a47c35095f830868f6e0387ce176a4d28b3306cdc011` | `d1a63470` |
| `initramfs.cpio.gz` | 2.939.548 | `c121cee8fb706aa861a615b33149be1ff1a8b31f171f7df33ff869b401de29cc` | `8a539637` |
| `board.dtb` | 33.762 | `8206e24cb5cecdbfa97038be67d1aa87f8b05a219be83059a28998928a77e237` | `7894ba43` |
| `kernel.config` | 69.543 | `ae37d979bd610b1a14e940ed8cece243bf0e8a1a04cf0d7f6a5a3f5b084365af` | `c2f8cd8e` |

Kernel: `6.18.52-radionovelli-ram6-time32`.

## Invarianti obbligatorie

- `CONFIG_COMPAT_32BIT_TIME=y`: rende reali le attese BusyBox/musl;
- UART5 `/dev/ttymxc4`, 115200 8N1, in PIO senza `dmas` e `dma-names`;
- patch TinyALSA `SYNC_PTR` con `SNDRV_PCM_SYNC_PTR_APPL | SNDRV_PCM_SYNC_PTR_AVAIL_MIN`;
- un solo `boardctl` proprietario dei GPIO;
- DAI1/MAX98089 sulla porta fisica S2 e routing AUDMUX/SSI1 verificato.

Rimuovere una di queste condizioni invalida la baseline.

## Avvio T4B e controllo FM

Protocollo, sequenza e prove in [FM](fm.md).

## Routing e livelli audio

```text
T4B LOUT -> MAX98089 INB1 -> Left SPK Mixer
T4B ROUT -> MAX98089 INB2 -> Right SPK Mixer
```

Livelli per nuove prove:

- T4B volume 2;
- speaker interni raw 16/16;
- speaker esterni raw 12/31;
- cuffie raw 15/31;
- rele speaker L/R a 0 selezionano gli interni.

Non superare raw 16 sugli speaker interni senza richiesta esplicita. T4B volume 8 clippa gia all'ADC.

Sequenza e vincoli in [amplificatore](amplifier.md).

## Endpoint

### Manopola, muto e livello relativo delle uscite

Nel candidato app, il clic conserva la percentuale e commuta il muto. La
rotazione durante il muto prepara il livello di ripresa. A zero, togliere
il muto lascia l'uscita silenziosa. Entrambi gli stati chiudono lo switch
stereo MAX98089 della via locale o inviano campioni nulli al PCM Bluetooth.
Il worker configura la route locale con switch chiuso, poi imposta il
guadagno prima di aprire i due canali e verifica entrambi i readback.

Il mixer chiude e rilegge anche lo switch dell'altra via locale (jack o
speaker). I due gruppi di speaker usano lo stesso gate stereo a monte dei
rele di selezione. Il riascolto microfonico usa la curva degli speaker
interni. FM/DAB offrono le tre vie locali. Web, CD, microSD e Browser
offrono anche il PCM Bluetooth. Dopo il clic, i nuovi campioni Bluetooth
sono nulli; la coda nel trasporto e nel ricevitore determina la latenza
prima del silenzio fisico.

Con EQ piatta, il riferimento software è il massimo della singola uscita.
La curva obiettivo vale `20 log10(percentuale / 100)` dB. Il controllo
Bluetooth scala i campioni S16 prima del trasporto. Il codec seleziona il
passo più vicino dalle TLV del driver Linux 6.18.52. La tabella riporta
i guadagni nominali relativi, in dB, prima del ricevitore o trasduttore.

| Uscita | 25% | 50% | 75% | 100% |
| --- | ---: | ---: | ---: | ---: |
| Speaker interni (max raw 16) | -13 | -7 | -2 | 0 |
| Speaker esterni (max raw 12) | -12 | -6 | -3 | 0 |
| Jack (max raw 15) | -11 | -5 | -2 | 0 |
| PCM Bluetooth | -12,04 | -6,02 | -2,50 | 0 |

Il minimo raw disponibile corrisponde rispettivamente a -52, -42 e -50 dB
sotto il massimo locale. Tutti coprono il target dell'1% (-40 dB), con
arrotondamento ai passi disponibili. Il CD e la microSD ora seguono la
stessa scala delle altre sorgenti. Il limite T4B resta 2.

**Verifica offline.** Suite host 101/101, build ARM e avvio in QEMU
Cortex-A9 riusciti. Il test mixer con registri simulati passa anche in
QEMU per l'intera scala, il muto stereo e il guasto sul secondo canale.
Il test Bluetooth confronta i campioni S16 a 44,1 e 48 kHz.

**Verifica fisica aperta.** Per ciascuna uscita riprodurre lo stesso segnale
stabile a EQ piatta, mantenere fissi carico e guadagno del ricevitore e
misurare il rapporto RMS fra 50% e 100%. Confrontare clic e 0% con il
rumore di fondo, su entrambi i canali, anche dopo un cambio uscita.
Verificare l'assenza di brevi aperture udibili durante Play e commutazione.

### Equalizzazione statica dell'app

La pagina **Equalizzatore** del candidato con i preferiti conserva cinque
guadagni per profilo (speaker, cablato, Bluetooth), da −8 a +8 dB, a 80, 250,
1000, 4000 e 10000 Hz. I preset salvano le tre curve insieme. L'uscita
resta selezionabile dalla pagina **Uscite audio**.
[Preferiti ed Equalizzatore](application.md#preferiti-ed-equalizzatore). FFmpeg 8.0.3 applica i filtri stereo a un'ottava nel worker.
La curva piatta lascia intatti i campioni. Per una curva con boost il
pre-guadagno fisso sottrae la somma dei guadagni positivi prima dei filtri.
Le preferenze EQ usano un record separato dal record U27 storico.

EQ2 instrada Web, CD, microSD e Browser verso gli speaker
memorizzati (interni o esterni), le cuffie o il Bluetooth con PCM disponibile.
Le cuffie hanno precedenza sul Bluetooth; rimuovendo un accessorio si riprende
sull'uscita disponibile precedente. Il Browser conserva il bypass EQ. Gli
speaker condividono la curva EQ. FM/DAB possono commutare fra le tre uscite
locali; il Bluetooth del T4B resta subordinato alla verifica del programma nel
PCM. Il 25 novembre 2026 l'utente ha confermato il collaudo dei percorsi
della nuova feature sulla radio da 2 GiB.

FM e DAB iniziano sul ramo analogico storico con profilo speaker piatto.
Una curva speaker diversa da zero prima di Play seleziona il candidato a
48 kHz stereo S16. Il worker acquisisce INB1/INB2 tramite gli ADC, disabilita
le due vie dirette agli speaker con readback e riproduce dal DAC. Le modifiche
successive al profilo sono applicate ai blocchi PCM. Stop rilascia cattura,
playback e filtri. Il log `TUNER_PCM` registra la configurazione richiesta.

Nella candidata successiva a `consolidation-2`, una curva non piatta
seleziona PCM anche durante l'ascolto. Tornare alla curva piatta mantiene
il percorso PCM fino alla fine della sessione o al cambio di uscita,
consentendo il confronto fra curve sullo stesso percorso. Il margine
digitale dipende dalla risposta combinata delle bande. Il riconoscimento
dal ramo analogico apre temporaneamente solo gli ADC INB1/INB2. Queste
transizioni restano da qualificare sull'unità.

**Prova RAM discriminante.** Su ciascuna sorgente, confrontare un programma
riconoscibile prima sul ramo storico e poi sul candidato, sullo stesso
servizio, a T4B 2 e speaker al massimo raw 16. Sul candidato alternare
0 e −6 dB a 1 kHz, controllare entrambi i canali, assenza di doppio ascolto
e dropout, quindi Stop e readback di ADC, DAC, bias, amplificatore e tuner.
Per DAB serve un servizio identificato nella sessione. Un flusso non vuoto o
il log di routing da soli non qualificano il contenuto. [Diagnostica DAB](dab.md)

### Speaker interni

[Prove dei canali interni ed esterni](amplifier.md#speaker-interni-ed-esterni).

### Cuffie

Dettagli in [Cuffie cablate](headphones.md).

### Microfono

Configurazione, prove WAV, artefatti e diagnosi sono in [Microfono](microphone.md).

## Stato sicuro

Verificare a fine prova:

```text
un solo boardctl e FIFO /run/board.fifo
amp_power=0 amp_fault=1 amp_unmute=0
speaker_l=0 speaker_r=0
dab_enable=0 dab_power=0 dab_reset_n=1
Speaker Volume=0/0 e route non usate Off
nessun lettore UART o processo audio residuo
nessuna eMMC montata
tainted=0
```

## Riprese FM e controllo volume

Prove e artefatti in [FM](fm.md#riprese-fm-e-controllo-volume).

## Evidenze

- `firmware/evidence/serial/2026-09-29-video180-coldboot/`: CRC/boot, FM
  98,7/87,6 silenziose, stazione 87,9 udibile, riprese e manopola; include
  `MANIFEST.sha256` e le clip CD verificate.
- `firmware/evidence/serial/2026-09-16-lr-scale-audiofix2/`
- `firmware/evidence/serial/2026-09-17T-ram6-time32-capture/`
- `firmware/evidence/serial/2026-09-17T15-16-00-coldboot-final-radio/`
- `firmware/evidence/serial/2026-09-22T10-42-16-headphone-jack-reconnect/`
- `firmware/evidence/serial/2026-09-22T-microphone-bringup/`
- `firmware/evidence/serial/2026-09-22T-microphone-pc-playback-reconnect/`
- schema `hardware/10. Board/10.4 rn_board.pdf`, pp. 16-18 e 24
- strumenti in `tools/ram-test-6.18/audio-fm/`, con infrastruttura condivisa in `tools/ram-test-6.18/common/`

La [candidata integrata v1](application.md#candidata-integrata-v1-per-la-nuova-radio)
aggiunge `MIC Bias Switch=0` con readback nel routing e cleanup FM/DAB,
senza cambiare T4B/INB1-INB2, livelli o sequenza amplificatore. Test mixer
con guasto e cleanup passati offline; bias reale e passaggio al Microfono
sulla nuova radio ancora da collaudare. Identita p4 del Microfono corretta
nella stessa build; nessun nuovo WAV live attribuito alla candidata.

La candidata UI offline aggiunge letture periodiche RDS e strength native,
con identita di sintonia verificata; RadioText opzionale non blocca il PS.
SNR non identificato nel protocollo disponibile: strength non va convertito
in SNR. Il jack automatico resta disabilitato: la netlist RN_BOARD V4 separa
J26-9/TP154-1 (`JACK_SENSE_OLD`) da R647-1/U32-45 (`JACK_SENSE`). Verificare
la revisione e una transizione del sensore sulla nuova unita prima di
progettare una commutazione attiva. Dettagli e gate in [UI](application.md#fm-e-rds).

## Hardware e diagnosi del codec

MAX98089 U32 a `0x10`, MCLK 12,288 MHz; SoM sulla porta fisica S2/AUD4,
DAI1 e AUDMUX/SSI1. ALSA playback/capture 48 kHz e mixer speaker/cuffie
hanno prove live; non tutte le route sono qualificate. In caso di regressione
ripartire dal tono PCM ram6b con TinyALSA SYNC_PTR e controllo del routing,
poi ingresso analogico T4B; separare guasto codec, amplificatore e decoder.
I percorsi di microfono, speaker e cuffie non sono intercambiabili. Cleanup MIC Bias dopo FM/DAB resta un gate live aperto.
