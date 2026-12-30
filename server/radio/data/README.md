# Anagrafiche del portale staff

Il server usa copie locali. L'apertura della scheda non contatta servizi geografici.

- [ISTAT, codici statistici delle unità amministrative territoriali](https://www.istat.it/classificazione/codici-dei-comuni-delle-province-e-delle-regioni/), [foglio dei comuni](https://www.istat.it/storage/codici-unita-amministrative/Elenco-comuni-italiani.xlsx). Il file usato riporta una modifica del 26 febbraio 2026 nelle proprietà. SHA-256 `83842076860450f7e482daecea6b7a769f5f93d0bf5b0d48802b44896d7a26d5`. La trasformazione conserva 7.894 denominazioni italiane, sigle di provincia e nomi di regione normalizzati con i codici ISTAT già presenti nel progetto.
- Codici Paese e lingua da `iso-codes` di Ubuntu (ISO 3166-1 e ISO 639-2 con codice a due lettere). I nomi italiani delle lingue provengono da `Intl.DisplayNames` di Node e quelli dei Paesi da `Intl.DisplayNames` del browser.

Per aggiornare le copie, scaricare il foglio in una cartella temporanea e usare dalla cartella `server/` i comandi seguenti.

```sh
PYTHONPATH=. python3 radio/data/build_places.py /tmp/Elenco-comuni-italiani.xlsx
node radio/data/build_codes.js
```

Controllare le variazioni di righe, gli omonimi e i nomi bilingui prima del rilascio. Aggiornare data, hash e conteggio in questo documento. La ricerca usa la denominazione italiana e accetta accenti omessi. Una località assente può essere inserita manualmente.
