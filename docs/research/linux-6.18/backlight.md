# Retroilluminazione

Quattro livelli percepiti. Verificare lo spegnimento fisico e il primo tocco al risveglio.

## Adattatore L01 offline del 6 novembre 2026

Estratto `platform/backlight.*` da `linux_main.c`: discovery univoca,
validazione massimo/percentuale e rilettura brightness dopo scrittura.
Il runner asincrono esistente resta proprietario dell'operazione.
La rilettura conferma il livello programmato, non luce assente o consumo.
Test host/sanitizer/ARM coprono input invalidi, dispositivo assente e readback.


## Hardware e prove live

PWM1/GPIO_9, PWM 20 kHz. ram10 dimostra minimo -> livello 8 -> minimo;
U23 livelli 0/8/9/10 percepibili. `brightness=0`, PWM disabilitato e GPIO1_IO09
forzato basso lasciano luce al minimo. Spegnimento completo osservato solo
togliendo alimentazione. Cablaggio/popolazione PWMD da verificare prima di
ipotizzare una soluzione software; L01 riapre questo limite del prototipo.

## Luminosità manuale e standby · prova al banco del 7 dicembre 2026

Il livello manuale **0/4** è il minimo di lettura: è corretto che lo schermo
resti appena visibile. In **standby** la retroilluminazione deve spegnersi
completamente. Al banco il pannello è rimasto appena visibile in entrambi gli
stati. Il minimo manuale rispetta il comportamento atteso. In standby la luce
residua è un difetto aperto.

Con alimentazione via cavo, il multimetro in tensione continua su R656 ha dato:

| Stato | R656 (V DC) | Osservazione visiva |
|---|---:|---|
| Luminosità 4/4 | 3,25 | — |
| Luminosità 3/4 | 1,8 | — |
| Luminosità 0/4 | 0 | Schermo appena visibile, come previsto |
| Standby | 0 | Schermo appena visibile, atteso spento |
| Dopo arresto | 0 | — |

Il capo di R656 usato per la misura non è stato confermato. La lettura DC
del PWM è un valore medio. La prova non misura la corrente nei LED o lo
stato delle alimentazioni dopo l’arresto.

## Implicazioni offline della misura su R656

Lo standby applicativo richiede `backlight_request(..., 0)` in
`app/src/platform/linux_main.c`. La misura di 0 V su R656 nello
standby e la luce residua mostrano che la sola richiesta di livello zero non
soddisfa il requisito fisico. Il livello manuale 0/4 deve invece continuare
a lasciare lo schermo appena visibile. L'adattatore attuale scrive soltanto
`brightness` e ne verifica la rilettura; non dispone di una conferma di
corrente LED nulla.

Il lavoro offline consiste nel tenere distinti livello minimo manuale e
spegnimento fisico richiesto dallo standby, identificare da schema/netlist
un eventuale enable della corrente LED o del ramo di alimentazione e
verificare ownership e ordine di wake. I possibili controlli di LCD_BIAS_EN,
VCOM_EN e PWMD non sono intercambiabili: lo spegnimento del bias del pannello
non dimostra la disattivazione della stringa LED. Qualsiasi nuova azione su
rail condivise richiede prova del circuito montato prima del live.

## Baseline e diagnosi

Usare [ram10](display.md#artefatto-ram10), confrontando prima barre stabili
LVDS e poi livelli PWM, senza confondere pannello nero e backlight spento.
U23: timeout conserva FM; primo touch sveglia senza azionare il controllo.
Verificare stato precedente e ripristinarlo; nessuna qualifica di consumo
minimo o standby profondo. Sorgenti `tools/ram-test-6.18/display-touch-controls/`;
catture ram10 e `u23-*` in `firmware/evidence/serial/`.
[Stato energetico](power.md), [prove applicative](application.md#display-standby-ora-e-arresto).
