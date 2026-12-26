# Manutenzione remota

[Registro installazioni](releases.md) · [Disco e recovery](../system/storage.md) · [Runtime](../system/runtime.md)

## Contratto di prodotto

Oggi il pilota distribuisce l'app firmata con selettori current e previous.
Per la 1.0 pubblicare un artefatto comune per componente e versione.
L'offerta pubblica dipende solo dalle versioni installate. Nessun filtro
per CID, seriale, coorte o identificativo di assistenza. A parità di
versioni verificare la stessa risposta e lo stesso hash anche senza identità.

- Far convergere i due rami video e coprire il passaggio mancante da
  `favorites-eq-1` a `openssl-pthread-1` con percorsi firmati compatibili.
  Provare i verificatori installati e il ritorno alla versione precedente.
- Il server calcola un passo compatibile alla volta dalle dipendenze fra
  app, Browser Runtime, Media Runtime, OS e firmware. Se manca un prerequisito
  offrire prima quello. Provare anche client precedenti, risposte vuote e
  combinazioni senza percorso. Collaudare in staging prima della pubblicazione
  generale. Consentire la sospensione globale di una release problematica.
- La radio verifica firma, integrità, compatibilità, alimentazione, spazio,
  identità locale dello storage e lock prima del commit. Un vincolo locale
  fallito deve produrre una diagnosi senza scritture. Preservare dati,
  sync, ritorno RO e rollback manuale. I cataloghi seguono un canale separato.
- Aggiornare kernel, DTB, initramfs, servizi e librerie di sistema come
  insieme coerente. Inventariare firmware e dipendenze, aggiornare solo
  quelli recuperabili e supportati. Escludere il bootloader dal flusso ordinario.
  Dopo ripetuti avvii falliti recuperare automaticamente anche senza rete.

## Assistenza su 300 radio

Usare il pannello Django con accessi autorizzati e tracciabilità delle
pubblicazioni. Per identità tecnica minima mostrare versioni, ultimo contatto,
esiti, errori, crash e necessità di intervento. Distinguere offerta, download,
installazione e conferma al riavvio. Aggregare per versione e provare
sincronizzazioni e riconnessioni di 300 client simulati. Definire limiti
di coda, retry, conservazione e invio prima della raccolta. Escludere
credenziali, registrazioni, immagini e cronologie di ascolto o navigazione.
