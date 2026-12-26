# Radio4G · Requisiti della versione 1.0

L'utente deve poter ascoltare e usare i contenuti locali sull'hardware originale
senza account, rete o server. La manutenzione ordinaria deve essere possibile
dopo la consegna senza riportare la radio in laboratorio. La [roadmap](roadmap.md)
traduce questi requisiti in prove di accettazione. Lo [stato delle prove](qualification.md)
determina quali funzioni possiamo dichiarare disponibili.

| Esperienza richiesta | Copertura 1.0 |
|---|---|
| Uso quotidiano | Home silenziosa, touch e comandi fisici, focus separato dall'ascolto, Stop prioritario, standby e wake senza autoplay, ora, batteria e arresto sicuro |
| Sintonizzazione | FM/RDS e DAB, scansione annullabile, cataloghi persistenti, ricezione verificata prima di Play, preferiti FM/DAB/Web |
| Ascolto | Web Radio, CD, microSD, coda modificabile, editor Web, riconoscimento brani, speaker, cuffie, Bluetooth in ricezione e uscita inclusi FM/DAB, volume ed EQ globale |
| Immagini e video | Camera con preview, foto anche oltre VGA, galleria avanzata, registrazione e riascolto microfono, microSD, DVD dati/video, browser e YouTube |
| Connessioni | Wi-Fi, captive portal, LTE, ora di rete, recupero disconnessioni e cataloghi aggiornati durante l'uso senza perdere dati locali |
| Manutenzione | Aggiornamenti universali scelti dall'utente, recupero autonomo, diagnostica e assistenza per 300 radio, ripristino di fabbrica |
| Presentazione | UI definitiva 1024×600, configurazione iniziale, indicazioni di errore e avanzamento, versioni e aggiornamenti accessibili dal pannello |

Solo sveglie, multilingua e temi sono rinviati oltre la 1.0. Un limite fisico
emerso durante le prove richiede una decisione esplicita sul requisito.
Nessuna modifica hardware prevista. La lettura DVD non implica masterizzazione.

## Equalizzatore globale

Un solo profilo per tutte le uscite. Mantenere i preset di fabbrica.
Muovere una banda attiva Personalizzato e memorizza la curva senza azioni
aggiuntive. Mantenerla cambiando pagina, sorgente, uscita e dopo riavvio.
La selezione di un preset sostituisce la curva attiva. Eliminare selettore
di uscita, nomi, salvataggio, elenco e cancellazione dei preset personali.
Migrare la curva attiva sull'uscita in uso preservando i dati necessari al
rollback. Provare anche i percorsi oggi in bypass, incluso il browser.
