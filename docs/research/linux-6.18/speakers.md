# Speaker interni ed esterni

Fase corrente offline. Le prove sotto appartengono alle unita e agli artefatti
indicati, non qualificano automaticamente il refactoring. Prima di una riprova
seguire il [contratto comune](README.md#contratto-comune), identificare target,
artefatto e recupero; nessuna operazione live e autorizzata da questo documento.

### Speaker interni

Sette toni fra 220 e 1760 Hz sono stati uditi separatamente a sinistra e destra. FM e tono ram10 sono stati uditi da entrambi gli speaker.

### Speaker esterni

`speaker_l=1` commuta RL2 verso J34; `speaker_r=1` commuta RL1 verso J33. Le scale separate sono state udite sul solo canale selezionato. Artefatto: `firmware/ram-test-6.18/artifacts-ram6g-audio-endpoints/`.


## Baseline e diagnosi

Usare [audio ram6b e sequenza amplificatore](audio.md) per distinguere PCM,
mixer e uscita fisica. Gli artefatti endpoint sotto qualificano solo le route
provate; non abilitare automaticamente tutte le coppie sorgente/uscita UI.
Riprovare un canale alla volta con segnale noto e livelli documentati, poi
T4B analogico, con cleanup inverso e `tainted=0`.
