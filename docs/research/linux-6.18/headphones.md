# Cuffie cablate

Fase corrente offline. Le prove sotto appartengono alle unita e agli artefatti
indicati, non qualificano automaticamente il refactoring. Prima di una riprova
seguire il [contratto comune](README.md#contratto-comune), identificare target,
artefatto e recupero; nessuna operazione live e autorizzata da questo documento.

### Cuffie

Scale L/R e T4B analogico sono udibili. Sull'unita osservata i percorsi diretti risultano invertiti al jack: il comando fisico `left` usa PCM/right e il mixer cuffia destro; `right` usa PCM/left e il mixer sinistro. Per T4B servono anche `Left/Right HP Output Mixer Switch`.

Il contatto RN_CB termina su `JACK_SENSE_OLD`, non su `JACKSNS`; il jack detect non e qualificabile con il percorso attuale. Artefatto: `firmware/ram-test-6.18/artifacts-ram6e3-headphone-jack-final/`.


## Baseline e diagnosi

Usare [audio ram6b e sequenza amplificatore](audio.md) per distinguere PCM,
mixer e uscita fisica. Gli artefatti endpoint sotto qualificano solo le route
provate; non abilitare automaticamente tutte le coppie sorgente/uscita UI.
Riprovare un canale alla volta con segnale noto e livelli documentati, poi
T4B analogico, con cleanup inverso e `tainted=0`.
