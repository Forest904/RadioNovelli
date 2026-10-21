# LED PCA9685

Fase corrente offline. Le prove sotto appartengono alle unita e agli artefatti
indicati, non qualificano automaticamente il refactoring. Prima di una riprova
seguire il [contratto comune](README.md#contratto-comune), identificare target,
artefatto e recupero; nessuna operazione live e autorizzata da questo documento.

## PCA9685 e LED

- PCA9685 identificato all'indirizzo individuale `0x60`;
- `0x70` confermato alias ALLCALL, non indirizzo individuale;
- fingerprint: `MODE1=0x01`, `MODE2=0x04`, `SUBADR1..3=0xe2/0xe4/0xe8`, `ALLCALLADR=0xe0`;
- OE GPIO5_IO05 parte alto;
- canale 0 a `32/4096` per 10 s accende entrambi gli anelli delle manopole;
- cleanup verificato: registri ripristinati, anelli spenti, OE alto.

Gli altri canali/colori non sono necessari al gate e saranno mappati con la futura UI.


## Baseline e diagnosi

Ripartire da fingerprint, OE alto e impulso limitato canale 0. Non estendere
il risultato agli altri canali; ripristinare registri e OE anche su errore.
Hash, boot, cattura e cleanup condivisi: [ram10](display.md#artefatto-ram10).
Sorgenti: `tools/ram-test-6.18/display-touch-controls/`.
