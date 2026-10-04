# Display, touch e controlli validati

## Stato

Modulo 3 collaudato nel profilo di prototipo concordato. I POR ram9 e ram10 dimostrano l'avvio senza dipendere da Android; ram10 qualifica l'artefatto integrato corretto.

Percorsi verificati:

```text
IPUv3 -> LDB -> LVDS -> pannello 1024x600 RGB565
PWM1/GPIO_9 -> backlight, regolabile dal minimo al livello utile
I2C3 0x38 -> edt_ft5x06 -> input multitouch a cinque punti
GPIO -> rotary-encoder/gpio-keys -> REL_DIAL, KEY_POWER, KEY_MUTE
I2C3 0x60 -> PCA9685 -> canale 0 -> anelli LED delle due manopole
```

## Artefatto ram10

Directory locale: `firmware/ram-test-6.18/artifacts-ram10-module3-candidate/`. Il nome della directory e storico; l'artefatto e qualificato ed e risultato bit-identico alla build di riproduzione.

| File | Byte | SHA-256 | CRC32 U-Boot |
| --- | ---: | --- | --- |
| `zImage` | 3.877.064 | `57d07c520ec376705e8ca73f676bd568332714c710108bf81b8c6c3e564d98f4` | `f199f36e` |
| `initramfs.cpio.gz` | 5.055.258 | `44992728ba83a0f1e9c29f5521963a7544cb4f4baf0c7d58cc275fc8bf0fb912` | `770dfaf1` |
| `board.dtb` | 36.148 | `a29bccec00d78d4978b7ea0be35a085d2f6bd1b16d7d7168b3d210492dfd10fb` | `f38846c2` |
| `kernel.config` | 80.563 | `2aebc137efea5bd8ebab5f63c12b6d4055acbd99259ac43c85a38e4336c42fa5` | non richiesto |

Comando verificato:

```text
bootz 0x12000000 0x12c00000:0x004d231a 0x18000000
```

`/init` parte automaticamente e `boardctl` imposta amplificatore, speaker, T4B e PCA OE negli stati sicuri.

## Display e backlight

- DRM/LDB connesso e abilitato;
- framebuffer `1024x600`, RGB565, stride 2048;
- otto barre verticali complete e stabili da vero POR;
- PWM1 a 20 kHz: variazione dal minimo al livello 8 e ritorno confermati visivamente.

Limite accettato: `brightness=0` lascia la retroilluminazione al minimo mentre la radio e alimentata. Anche PWM disabilitato e GPIO1_IO09 forzato basso non la spengono. Lo spegnimento avviene togliendo alimentazione alla radio; una futura soluzione software richiede verifica elettrica di PWMD e della popolazione reale. Il vecchio progetto e le sue BOM sono soltanto indizi storici.

## Touch

- FocalTech su I2C3 `0x38`, driver `edt_ft5x06`;
- IRQ GPIO2_IO19, reset GPIO1_IO29;
- assi dichiarati X `0..1023`, Y `0..599`;
- estremi osservati in ram10: X `64..954`, Y `43..532`;
- 125 report, cinque contatti simultanei, `five_point=PASS`.

L'orientamento semantico e stato poi verificato nel gate applicativo U05
descritto sotto; resta distinto dal collaudo raw ram10.

## Manopole e pulsanti

- encoder sinistro: `REL_DIAL`, 12 conteggi per verso;
- encoder destro: `REL_DIAL`, 9 positivi e 11 negativi;
- push sinistro: un solo `KEY_POWER` 116 attivo basso, press/release;
- push destro: `KEY_MUTE` 113 attivo basso, press/release;
- nessun duplicato o evento a riposo osservato.

## PCA9685 e LED

- PCA9685 identificato all'indirizzo individuale `0x60`;
- `0x70` confermato alias ALLCALL, non indirizzo individuale;
- fingerprint: `MODE1=0x01`, `MODE2=0x04`, `SUBADR1..3=0xe2/0xe4/0xe8`, `ALLCALLADR=0xe0`;
- OE GPIO5_IO05 parte alto;
- canale 0 a `32/4096` per 10 s accende entrambi gli anelli delle manopole;
- cleanup verificato: registri ripristinati, anelli spenti, OE alto.

Gli altri canali/colori non sono necessari al gate e saranno mappati con la futura UI.

## Regressioni e cleanup

Nello stesso POR ram10:

- tono di 148.800 frame in 3,092 s udito da entrambi gli speaker interni;
- Wi-Fi WL183x, WPA2/CCMP, DHCP, DNS, ping e HTTP verificati;
- credenziali, route, moduli e processi Wi-Fi rimossi;
- backlight software 0, PCA OE alto, amplificatore e T4B sicuri;
- nessuna eMMC montata, nessun processo di test residuo, `tainted=0`.

## Ripetibilita e limiti

Su decisione dell'utente del 2026-09-22, i POR ram9 e ram10 e il collaudo end-to-end ram10 sono evidenza sufficiente; non e richiesto un secondo trasferimento identico di ram10. Questa e un'accettazione esplicita del prototipo, non l'affermazione di due POR dello stesso artefatto.

Fuori gate:

- spegnimento software completo del backlight;
- uso UI sotto carico audio/rete (input applicativi verificati separatamente in U06);
- canali/colori LED diversi dal gruppo canale 0.

## Evidenze e strumenti

### Integrazione UI U05

Il 1 ottobre 2026 la [UI LVGL](prototype_ui.md) e stata avviata da POR
su una copia ram13q con aggiunta dell'applicazione; kernel e DTB invariati.
Verificati quattro bersagli touch agli angoli, lista di dodici righe con
scorrimento, Home e navigazione. L'utente ha confermato resa e risposta.
Due avvii/uscite nello stesso boot, nessun errore input, framebuffer e
luminosita ripristinati, GPIO sicuri, eMMC non montata e `tainted=0`.
L'audio era simulato; nessuna nuova qualifica audio o encoder applicativi.
Cattura: `firmware/evidence/serial/2026-10-01T-ui-u05-live/`, con
`SHA256SUMS.txt`. Artefatto e procedura sono nel documento UI.

### Integrazione input U06

Il 1 ottobre 2026, nello stesso boot RAM U05, verificati i due encoder,
volume visuale, mute e pressioni sinistre breve/lunga (soglia 2 s), con
backend simulato. Il verso dell'encoder sinistro e invertito nel solo
adattatore applicativo Linux dopo osservazione dell'utente; riprova e
approvazione completate. Destra invariata. Nessuna doppia azione al rilascio
della pressione lunga. Cleanup senza errori, GPIO sicuri e `tainted=0`.
Cattura: `firmware/evidence/serial/2026-10-01T-ui-u06-live/`, con
`SHA256SUMS.txt`. Standby e arresto restano simulati in questo gate.

### Baseline ram10

- cattura: `firmware/evidence/serial/2026-09-22T-module3-ram10-resume/`
- manifesto: `firmware/evidence/serial/2026-09-22T-module3-ram10-resume/SHA256SUMS.txt`
- sorgenti riproducibili: `tools/ram-test-6.18/display-touch-controls/`, con infrastruttura condivisa in `tools/ram-test-6.18/common/`

La cattura non contiene la password dell'hotspot.
