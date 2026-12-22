# Bandiere Web Radio

`country-flags.bin` contiene le bandiere a due lettere di
[svg-country-flags 1.2.10](https://www.npmjs.com/package/svg-country-flags/v/1.2.10).
Il progetto [country-flags](https://github.com/hampusborgos/country-flags)
riporta la provenienza da Wikimedia Commons e il pubblico dominio delle bandiere.

Derivato da `package/png100px/[a-z][a-z].png`. Ogni PNG è ridimensionato
in proporzione con Lanczos e centrato su 26×18 pixel trasparenti. Il file
concatena per codice ASCII maiuscolo due byte di codice, due byte little
endian di lunghezza e il PNG. La build legge la copia inclusa nel repository.
