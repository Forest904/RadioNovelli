# Retroilluminazione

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

## Baseline e diagnosi

Usare [ram10](display.md#artefatto-ram10), confrontando prima barre stabili
LVDS e poi livelli PWM, senza confondere pannello nero e backlight spento.
U23: timeout conserva FM; primo touch sveglia senza azionare il controllo.
Verificare stato precedente e ripristinarlo; nessuna qualifica di consumo
minimo o standby profondo. Sorgenti `tools/ram-test-6.18/display-touch-controls/`;
catture ram10 e `u23-*` in `firmware/evidence/serial/`.
[Stato energetico](power.md), [prove applicative](application.md#display-standby-ora-e-arresto).
