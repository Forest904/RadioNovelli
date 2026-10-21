# Ethernet

## Hardware e limite fisico

MAC/FEC i.MX6, segnali e test point sono presenti; manca il connettore/MagJack
utilizzabile sulla carrier corrente. La revisione storica non prova la porta
sull'unita osservata. Fonte: [hardware](../hardware-baseline.md#accesso-sicuro).

## Stato live e futuro test

Non esiste un percorso Ethernet live qualificato sotto Linux 6.18. Un
adattatore USB-Ethernet e una possibilita non collaudata, non una funzione
attuale. Non modificare hardware o abilitare una UI Ethernet per sola presenza
MAC/DT. Se richiesto, identificare adattatore/driver, poi link, DHCP/IP/DNS,
traffico e cleanup con regressione degli altri client [USB](usb.md).
