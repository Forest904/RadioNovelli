# Manopole e pulsanti

Encoder, Power e Mute provati in sessioni precedenti. Ripetere con cambi sorgente e standby.

Collaudo storico R07: l'utente ha confermato manopola volume, timeout e
standby reattivi, oltre ai due Stop FM dopo il primo fix app. Gli altri
controlli e le altre sorgenti restano da riprovare. Le prove sotto appartengono alle unita e agli artefatti
indicati, non qualificano automaticamente il refactoring. Prima di una riprova
seguire il [contratto comune](README.md#contratto-comune), identificare target,
artefatto e recupero; nessuna operazione live e autorizzata da questo documento.

## Manopole e pulsanti

- encoder sinistro: `REL_DIAL`, 12 conteggi per verso;
- encoder destro: `REL_DIAL`, 9 positivi e 11 negativi;
- push sinistro: un solo `KEY_POWER` 116 attivo basso, press/release;
- push destro: `KEY_MUTE` 113 attivo basso, press/release;
- nessun duplicato o evento a riposo osservato.

Nel candidato app, a display oscurato dal timeout e radio sveglia, il
primo clic destro riaccende il display e inserisce il muto. Se il muto
era attivo lo conserva. Un clic successivo a display acceso commuta il
muto normalmente. Prova offline del comportamento in
`application-runtime-contract`. [Uscite e livelli](audio.md#manopola-muto-e-livello-relativo-delle-uscite).

### Integrazione input U06

Il 1 ottobre 2026, nello stesso boot RAM U05, verificati i due encoder,
volume visuale, mute e pressioni sinistre breve/lunga (soglia 2 s), con
backend simulato. Il verso dell'encoder sinistro e invertito nel solo
adattatore applicativo Linux dopo osservazione dell'utente; riprova e
approvazione completate. Destra invariata. Nessuna doppia azione al rilascio
della pressione lunga. Cleanup senza errori, GPIO sicuri e `tainted=0`.
Cattura: `firmware/evidence/serial/2026-10-01T-ui-u06-live/`, con
`SHA256SUMS.txt`. Standby e arresto restano simulati in questo gate.


## Baseline e diagnosi

Distinguere eventi raw ram10, verso applicativo U06 e azione sul servizio.
U06 simulava audio/standby; U24 ha poi verificato arresto durante FM.
Hash, boot, cattura e cleanup condivisi: [ram10](display.md#artefatto-ram10).
Sorgenti: `tools/ram-test-6.18/display-touch-controls/`.
