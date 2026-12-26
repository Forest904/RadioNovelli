# Amplificatore TPA3116D2 e speaker

## Hardware e percorso live

TPA3116D2 U33 a valle MAX98089 e rele speaker. Golden path antenna/T4B ->
INB1/INB2 -> mixer -> amplificatore -> speaker provato da cold boot ram6b.
Toni e FM, poi CD/Web/DAB hanno gate distinti; potenza e distorsione strumentali
non sono qualificate. [Audio](audio.md) conserva hash, catture e routing.

## Sequenza validata

Sequenza amplificatore:

1. volume 0/0 e route controllate;
2. `amp_power=1`, attesa 2 s;
3. `amp_fault=0`, attesa 1 s;
4. `amp_unmute=1` soltanto nella finestra sorvegliata;
5. cleanup inverso: mute, fault sicuro, power off, volume 0/0 e route Off.

Ogni test deve avere un trap di cleanup.

## Diagnosi e cleanup

In caso di silenzio distinguere segnale mixer, fault, unmute e rele; usare
prima tono noto a raw 16/16 massimo sugli interni senza ulteriore richiesta.
T4B volume 2, non 8 (clipping osservato). Un solo boardctl possiede i GPIO.
Fine prova: `amp_power=0 amp_fault=1 amp_unmute=0`, speaker route sicure,
volume 0/0, nessun processo audio residuo e `tainted=0`.
Non trasformare conferma GPIO in una misura elettrica di potenza.

## Speaker interni ed esterni

**Interni.** Sette toni fra 220 e 1760 Hz uditi separatamente sui due
canali. FM e tono ram10 uditi da entrambi gli speaker.

**Esterni.** `speaker_l=1` commuta RL2 verso J34 e `speaker_r=1` commuta
RL1 verso J33. Scale udite sul solo canale selezionato. Artefatto locale
`firmware/ram-test-6.18/artifacts-ram6g-audio-endpoints/`.

Per la regressione provare un canale alla volta con segnale noto e livelli
documentati, poi T4B analogico e cleanup inverso. La prova della singola
uscita non qualifica tutte le coppie sorgente/uscita.
