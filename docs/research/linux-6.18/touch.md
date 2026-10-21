# Touch

Fase corrente offline. Le prove sotto appartengono alle unita e agli artefatti
indicati, non qualificano automaticamente il refactoring. Prima di una riprova
seguire il [contratto comune](README.md#contratto-comune), identificare target,
artefatto e recupero; nessuna operazione live e autorizzata da questo documento.

## Touch

- FocalTech su I2C3 `0x38`, driver `edt_ft5x06`;
- IRQ GPIO2_IO19, reset GPIO1_IO29;
- assi dichiarati X `0..1023`, Y `0..599`;
- estremi osservati in ram10: X `64..954`, Y `43..532`;
- 125 report, cinque contatti simultanei, `five_point=PASS`.

L'orientamento semantico e stato poi verificato nel gate applicativo U05
descritto sotto; resta distinto dal collaudo raw ram10.

### Integrazione UI U05

Il 1 ottobre 2026 la [UI LVGL](application.md) e stata avviata da POR
su una copia ram13q con aggiunta dell'applicazione; kernel e DTB invariati.
Verificati quattro bersagli touch agli angoli, lista di dodici righe con
scorrimento, Home e navigazione. L'utente ha confermato resa e risposta.
Due avvii/uscite nello stesso boot, nessun errore input, framebuffer e
luminosita ripristinati, GPIO sicuri, eMMC non montata e `tainted=0`.
L'audio era simulato; nessuna nuova qualifica audio o encoder applicativi.
Cattura: `firmware/evidence/serial/2026-10-01T-ui-u05-live/`, con
`SHA256SUMS.txt`. Artefatto e procedura sono nel documento UI.


## Baseline e diagnosi

In caso di regressione ripartire dai cinque contatti raw ram10, poi bersagli
agli angoli e scroll U05: distinguere coordinate input da hit-test LVGL.
Hash, boot, cattura e cleanup condivisi: [ram10](display.md#artefatto-ram10).
Sorgenti: `tools/ram-test-6.18/display-touch-controls/`.
