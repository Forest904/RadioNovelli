# Display LVDS e backlight

LVDS 1024×600 RGB565 provato. RT-01 deve verificare il ritorno da Weston al pannello LVGL.

## Contesto delle prove precedenti

Display, touch ed encoder hanno baseline RAM e app. Backlight a zero non
significa spento; L01 riapre il completamento energetico oltre il vecchio gate
di prototipo. U30 verifica UI reale, RGB565, touch e stati di interazione.

Collaudo storico R07: la Home 1024x600 e stata confermata visibile e
silenziosa al primo POR; timeout e standby sono risultati reattivi. Le altre
transizioni e il wake senza autoplay per ciascuna sorgente restano aperti.
[Roadmap](../../roadmap.md) e la
[matrice periferiche](../../qualification.md) distinguono obiettivi e prove.
Le procedure e gli artefatti sotto conservano il proprio perimetro storico;
non autorizzano nuove connessioni o promozioni hardware.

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

Limite accettato nel vecchio gate di prototipo, aperto per L01: `brightness=0` lascia la retroilluminazione al minimo mentre la radio e alimentata. Anche PWM disabilitato e GPIO1_IO09 forzato basso non la spengono. Lo spegnimento avviene togliendo alimentazione alla radio; una futura soluzione software richiede verifica elettrica di PWMD e della popolazione reale. Il vecchio progetto e le sue BOM sono soltanto indizi storici.

## Touch

Dettagli e prove in [Touch](touch.md).

## Manopole e pulsanti

Dettagli e prove in [Manopole e pulsanti](controls.md).

## PCA9685 e LED

Dettagli e prove in [LED PCA9685](led.md).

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

### Baseline ram10

- cattura: `firmware/evidence/serial/2026-09-22T-module3-ram10-resume/`
- manifesto: `firmware/evidence/serial/2026-09-22T-module3-ram10-resume/SHA256SUMS.txt`
- sorgenti riproducibili: `tools/ram-test-6.18/display-touch-controls/`, con infrastruttura condivisa in `tools/ram-test-6.18/common/`

La cattura non contiene la password dell'hotspot.

## Percorso di regressione

Per display assente/distorto ripartire dalle barre ram10 da POR, DRM/LDB,
1024x600 RGB565 e stride 2048; solo dopo provare LVGL. Pannello su LVDS
channel 0 J38, famiglia di progetto T070102600; codice esatto non identificato
fotograficamente. Non sostituire timings con quelli di un DTB vendor diverso.
Separare [backlight](backlight.md), [touch](touch.md), [controlli](controls.md)
e [LED](led.md); il loro successo non certifica il framebuffer e viceversa.
