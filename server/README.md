# Servizi connessi Radio4G

Pilota lato server in Python 3.12, Django e PostgreSQL. Le prove locali usano Ubuntu 24.04 e uno stato separato dal repository. Il server richiede FFmpeg con muxer Chromaprint. Il controllo degli stream usa curl.

Il [contratto di manutenzione 1.0](../docs/updates/README.md) descrive
la convergenza dalle offerte del pilota alle release universali e i criteri
per 300 radio. Le procedure per coorti sotto descrivono il pilota.
Consultare il [registro](../docs/updates/releases.md) per le installazioni.

## Avvio locale

```bash
cd server
export RADIONOVELLI_BUILD_ROOT="${RADIONOVELLI_BUILD_ROOT:-$HOME/radio4g-server-build}"
mkdir -p "$RADIONOVELLI_BUILD_ROOT"
python3 -m venv "$RADIONOVELLI_BUILD_ROOT/env"
source "$RADIONOVELLI_BUILD_ROOT/env/bin/activate"
pip install -r requirements.txt
export RADIO_SECRET_KEY="$(python -c 'import secrets; print(secrets.token_hex(32))')"
export RADIO_LOCAL_SQLITE=1
python manage.py migrate
python manage.py test radio
python manage.py createsuperuser
python manage.py runserver --insecure
```

Conservare la chiave Django tra avvii. Per PostgreSQL omettere RADIO_LOCAL_SQLITE e configurare PGHOST, PGDATABASE, PGUSER e PGPASSWORD con credenziali specifiche per ambiente. Per servire HTTPS configurare RADIO_HOSTS e terminazione TLS con l'host originale. Eseguire collectstatic e servire STATIC_ROOT.

## Portale web e ruoli

La home pubblica permette di cercare, filtrare e ascoltare le stazioni web
pubblicate. Il browser apre lo stream della stazione su richiesta dell'utente.
La compatibilità dipende dal protocollo e dal formato dello stream.
La navigazione del portale dà accesso a Esplora, Preferiti e Account.
L’Area staff ha un menu dedicato. Assistenza apre le segnalazioni Web.
Report dei dispositivi, aggiornamenti software, FM e Catasto AGCOM
sono nell’Area tecnica. I permessi rimangono distinti per ruolo.
Su desktop e mobile il player compare quando si sceglie una stazione e
mantiene a disposizione Riprendi, Stop e Volume.
La vista Preferiti salva le stazioni sul profilo dopo il login o nel
browser per i visitatori. Le due liste restano distinte.

Esplora e Preferiti mostrano schede con logo o iniziali, pulsante di ascolto
e cuore per i preferiti. In Area staff, Catalogo radio e Aggiungi stazioni condividono la
scelta Griglia/Lista, salvata nel browser. Il nome apre la scheda e il menu
Azioni raccoglie i collegamenti al logo e le eventuali rimozioni da Esplora.
La ricerca Google del logo aggiunge «radio» se la parola manca nel nome,
seguita da «icon jpg». La ricerca si apre solo su richiesta.

| Ruolo | Accesso |
| --- | --- |
| Visitatore | Catalogo e ascolto web |
| User | Funzioni pubbliche, preferiti del profilo, account e cambio password |
| Staff | Funzioni User, aggiunta, modifica e rimozione diretta di stazioni Web e FM, verifica delle fonti, supporto, Catasto FM AGCOM e consultazione di dispositivi e release |
| Admin | Funzioni Staff, distribuzione delle release software, account, ruoli, dispositivi, eliminazione dei report |

Un solo login apre il portale. Staff e Admin trovano le schermate in
`/operazioni/`; i collegamenti equivalenti del vecchio pannello
reindirizzano a queste pagine. Lo Staff sceglie i dispositivi abilitati
per il supporto tramite un identificativo breve. I token dispositivo
continuano ad autorizzare le API radio in modo indipendente.

User usa almeno 8 caratteri. Staff e Admin usano almeno 16 caratteri e
una password diversa da quelle comuni, interamente numeriche o simili
allo username. Al primo accesso operativo dopo questo aggiornamento,
anche da una sessione già aperta, gli operatori esistenti devono
confermare la password corrente e sceglierne una nuova. La promozione
a Staff o Admin richiede lo stesso passaggio se non viene impostata
una password conforme durante la modifica del ruolo.

Per il primo accesso da VPS, creare un Admin con
`docker compose exec web python manage.py createsuperuser`. Per recuperare
un Admin esistente, usare `docker compose exec web python manage.py changepassword NOME_ADMIN`.
Scegliere una password temporanea forte, accedere al portale e cambiarla
al primo accesso operativo. Il rilascio elimina il passaggio OTP e
conserva le tabelle storiche per il rollback. Prima della promozione
verificare in staging il cambio password di Staff e Admin esistenti,
il backup del DB e un upload di prova del Catasto attraverso Caddy.

### Stato dei dispositivi

Da **Area tecnica → Dispositivi** l'Admin può assegnare un nome durante
l'emissione del token o cambiarlo in seguito. Il nome è disponibile anche
nella selezione del supporto. Il token resta associato allo stesso
dispositivo dopo una rinomina.

Con una versione dell'app che supporta lo stato dispositivo, il server
riceve la versione in esecuzione durante il sync e registra l'ultimo
contatto. Dopo un download completato e verificato, l'app comunica anche
la versione scaricata tramite `POST /api/v1/device/status`. La versione
scaricata risulta in esecuzione dopo che la radio l'ha avviata e segnalata.
Se la radio è offline, il pannello mostra l'ultima osservazione ricevuta.
L'offerta di aggiornamento segue lo stesso criterio di compatibilità e
rollout della radio. Le app precedenti mostrano stato sconosciuto.

## Deploy Docker su VPS

Lo stack Compose avvia PostgreSQL 16, esegue migrazioni e `collectstatic`,
poi avvia i pool Gunicorn per l'app e per il riconoscimento audio. Caddy
serve i file statici, termina TLS e instrada le clip al pool dedicato
(quattro worker, limite a 716.800 byte all'ingresso del proxy).
All'esterno sono pubblicate solo le porte TCP 80 e 443. Caddy gestisce
emissione e rinnovo del certificato. I log di accesso del proxy e di Gunicorn
restano disattivati. [HTTPS automatico di Caddy](https://caddyserver.com/docs/automatic-https)

1. Preparare una VPS Ubuntu con Docker Engine e il plugin Compose. Nel
   firewall della VPS aprire TCP 80 e 443 e limitare SSH agli indirizzi di
   amministrazione. Puntare il record DNS A del sottodominio all'IPv4
   pubblico della VPS, in modalità solo DNS. Aggiungere AAAA solo con IPv6
   effettivamente raggiungibile. [Installazione Docker su Ubuntu](https://docs.docker.com/engine/install/ubuntu/)
2. Sul server, dalla directory `server/`, creare il file d'ambiente protetto.
   Compilare `RADIO_DOMAIN` con il solo nome DNS, assegnare alla chiave
   Django e alla password PostgreSQL due valori casuali distinti e
   configurare `RADIO_RELEASE_PUBLIC_KEY` con i 32 byte esadecimali della
   chiave pubblica Ed25519 destinata a questa radio. La chiave privata rimane
   nell'ambiente di firma. `YOUTUBE_API_KEY` è facoltativa.

   ```bash
   install -m 600 .env.example .env
   python3 -c 'import secrets; print(secrets.token_hex(32)); print(secrets.token_hex(32))'
   ```

3. Avviare lo stack e verificare HTTPS, database e asset statici da fuori
   dalla VPS. Sostituire `radio.example.com` con il dominio scelto.

   ```bash
   docker compose config --quiet
   docker compose up --build -d
   docker compose ps -a
   curl -fsS https://radio.example.com/health/sync
   curl -fsS https://radio.example.com/static/portal/portal.css -o /dev/null
   ```

4. Creare l'utente di amministrazione. Importare i
   cataloghi previsti prima della prova sulla radio. Emettere il token del
   dispositivo solo se servono le API che lo richiedono e trasferirlo in
   modo riservato. Su un database appena creato, `health/sync` restituisce
   date nulle finché i cataloghi sono assenti.

   ```bash
   docker compose exec web python manage.py createsuperuser
   docker compose exec web python manage.py issue_device
   ```

5. Dopo i controlli esterni, registrare una volta sulla radio il dominio
   HTTPS e la chiave pubblica corrispondente. Riavviare a freddo con la
   radio su hotspot e la seriale scollegata, verificare sync e cataloghi,
   poi installare dal pannello una release pilota compatibile con la
   versione installata. Confermare il ritorno alla Home e il sync della
   nuova versione. Per le sessioni successive, pubblicare sullo stesso
   endpoint e controllare l'offerta con il rollout per coorte.

Conservare i volumi Compose di PostgreSQL, dello stato applicativo
(artefatti e indice musicale) e dei certificati. `docker compose down`
conserva i volumi nominati. Prima della messa in servizio, predisporre
backup fuori dalla VPS e provare il ripristino di database e stato
applicativo insieme. Conservare il file d'ambiente in un archivio
protetto. In caso di migrazione VPS, ripristinare lo stato e aggiornare
il DNS dello stesso sottodominio. I job periodici descritti sotto
richiedono una configurazione separata sulla VPS.

### VPS con Caddy condiviso

Creare la rete Docker `radio4g-ingress` una sola volta e collegarvi il
Caddy pubblico, sia nel container in esecuzione sia nella configurazione
Compose che lo ricrea. Mantenere anche le sue reti esistenti. Nel file
`.env` di Radio4G impostare
`COMPOSE_FILE=compose.yaml:compose.shared-proxy.yaml`.
L'override rimuove le porte pubblicate dal proxy Radio4G e collega solo
quel servizio alla rete di ingresso. Nel Caddy pubblico instradare il
sottodominio dedicato a `reverse_proxy radio4g-proxy:80`. Il Caddy interno
passa a Django lo schema HTTPS usato dal client. Usare lo stesso file
d'ambiente per il primo avvio e per il deploy automatico.

## Endpoint per le reti con captive portal

L’app usa `http://wifi-check.radionovelli.app/wifi-check` per rilevare
l’intercettazione e `https://radio.radionovelli.app/wifi-check` per
verificare Internet. Il Caddy del repository risponde 204 con
`Cache-Control: no-store`. Il virtual host HTTP espone quel solo percorso.
Configurare il DNS del nome HTTP senza regole di upgrade a HTTPS (inclusi
redirect Cloudflare e HSTS ereditato). La risposta HTTP è pubblica e
anonima.

Sul Caddy pubblico condiviso, mantenere il proxy del dominio HTTPS esistente
verso `radio4g-proxy:80`. Aggiungere il virtual host HTTP esatto al Caddy
pubblico. Sul proxy interno l’override Compose continua a non pubblicare
porte verso Internet.

```caddyfile
http://wifi-check.radionovelli.app {
    handle /wifi-check {
        header Cache-Control "no-store"
        respond 204
    }
    handle {
        respond 404
    }
}
```

Verificare da staging il 204 su entrambi gli URL, il mancato redirect HTTP e
il 404 su ogni altro percorso del nome HTTP prima del collaudo del login.
Questa configurazione non implica un deploy o una modifica DNS.

## Cataloghi, sync e release

In `/operazioni/stazioni/`, Staff e Admin aggiungono, modificano o
rimuovono direttamente le stazioni Web e FM. Esplora e la radio usano lo
stesso catalogo Web. L'app riceve l'aggiornamento alla successiva
sincronizzazione. `import_stations` accetta un file JSON locale con UUID,
tipo, nome, fonte, diritti e gli altri campi della stazione. L'import
aggiorna in transazione le sole stazioni elencate e sostituisce i loro
stream. Gli artefatti restano immutabili per sincronizzazione e cache.
Il caricamento delle miniature prepara immagini PNG entro 192×192.
Eseguire `check_streams` con uscita HTTP/S limitata a destinazioni
Internet pubbliche, anche per i redirect. Il probe indica raggiungibilità
e disponibilità di una playlist, mentre la decodifica sul target richiede
una prova sulla radio.

La migrazione 0017 parte dagli snapshot attivi FM, Web ed Esplora e unisce
le voci Web per UUID, con precedenza al Web precedente sullo stesso UUID.
Prima del deploy fare un backup, sospendere le modifiche editoriali e
provare la migrazione su una copia del database. Confrontare gli UUID Web
dello snapshot servito dalla radio con quelli di Esplora. Le vecchie
pubblicazioni restano nel database per compatibilità con il rollback.
Se il catalogo unito contiene URL principali duplicati con UUID diversi
o supera i limiti dell'app, la migrazione si interrompe senza cambiare
gli snapshot attivi. Risolvere il conflitto sui dati sorgente e riprovare
prima del deploy.

La selezione Web curata per lo staging del 29 novembre è in
`staging/stations-web-curated-20261129.json`: dieci stazioni distinte,
senza la sorgente tecnica «Test riconoscimento». Ogni URL HTTPS ha dato
HTTP 200 e un campione MP3/AAC decodificabile con FFprobe dal PC WSL.
La pubblicazione Web 9 usa uno snapshot completo da 4.364 byte, SHA-256
`1694d296f0380791b452640642097b25136e8dc7186190ddba9d417db0705976`;
la pubblicazione 8 rimane disponibile per recupero. Il probe PC non
qualifica la continuità sul target: verificare separatamente le dieci
emittenti sulla radio. Le URL sono soggette a cambiamenti e richiedono
nuove misure prima di una pubblicazione successiva.
Per il collaudo delle miniature, `staging/stations-web-logos-20261129.json`
registra l'URL ufficiale di ciascun marchio e l'hash/size del PNG ridotto.
I byte delle immagini restano nello stato separato dello staging, fuori Git.
La pubblicazione Web 10 associa dieci PNG (massimo 192×192) alle stesse dieci
stazioni; snapshot SHA-256
`b3546c15ae81f7c08313e718afc07783ba1ebfb907c7671e6576c0947822ada8`.
Il download HTTP degli artefatti ha verificato dimensione e SHA-256 per
ciascun logo. Sono marchi dei rispettivi titolari, usati qui solo per
l'identificazione nello staging; una distribuzione di produzione richiede
la verifica dei diritti d'uso.
La revisione Web 11 sostituisce cinque stream con buffering segnalato sul
target e pubblica otto stazioni: le cinque confermate stabili dall'utente
e Radio Company, Radio Easy Rock e Otto FM, queste ultime verificate sul PC
con HTTP 200 e campione AAC decodificato. La selezione e le fonti degli otto
loghi sono in `staging/stations-web-curated-8-20261129.json` e
`staging/stations-web-logos-8-20261129.json`. Lo snapshot misura 5.286 byte,
SHA-256 `70dbb4fdf8e843839cfee40dbe8fd63027bd431ab7a2529e662383c8d8cde5a6`;
gli otto artefatti PNG hanno superato il controllo HTTP di size e SHA-256.
La revisione 10 è conservata per ripristino. I tre sostituti richiedono
ancora ascolto sul target prima della qualifica live.
Nel collaudo radio Company ed Easy Rock hanno audio pulito e miniature
visibili; Otto FM presenta buffering ed è stata sostituita da Radio Easy
Network. La revisione Web 12 conserva otto stazioni e otto loghi, con
selezione `staging/stations-web-curated-8b-20261129.json` e fonti
`staging/stations-web-logos-8b-20261129.json`. Snapshot 5.302 byte,
SHA-256 `b412c52d33a25f5f197ed6ff54985461c12b312be541ba82b694d5434052062e`;
offerta, ETag e otto artefatti verificati via HTTP. Easy Network ha superato
HTTP 200 e decodifica AAC sul PC; l'utente ha poi confermato logo e audio
pulito senza buffering in una prova di un minuto sulla radio. La revisione
12 è congelata come catalogo Web attivo dello staging, con otto record e
otto loghi verificati nel database; la revisione 11 resta ripristinabile.

Il 2 dicembre 2026 la VPS `radio.radionovelli.app` ha pubblicato
il primo catalogo Web di produzione (pubblicazione 1). Usa le otto
emittenti e gli stream della selezione Web 12, con attribuzione a
Radio Browser e senza miniature. Il sync pubblico HTTPS offre lo
snapshot da 3.378 byte con SHA-256
`d63a42c710c936e153e2431dfb4a3656695500d717664ec865ff9b443801ee2f`.
Verificati da PC download, dimensione, hash, otto record e risposta
304 con ETag. Il primo sync della radio è stato collaudato con la
revisione Web 2.

La pubblicazione Web 2 del 2 dicembre mantiene le otto emittenti e
aggiunge gli otto PNG già verificati in staging, con provenienza e hash
in `staging/stations-web-logos-8b-20261129.json`. Lo snapshot pubblico
misura 5.430 byte e ha SHA-256
`399fcfc53059fbee0d36f332513aab51384bc1cd8293c0dd9936f08070df9f5e`.
Verificati da PC il sync e il download HTTPS dello snapshot e di tutti
gli otto PNG, con controllo di MIME, dimensione e SHA-256. La
pubblicazione 1 rimane disponibile per il ripristino.
Durante il provisioning del dominio definitivo, `connected-9` ha
richiesto entrambi gli snapshot nella stessa offerta. La pubblicazione
FM 3 contiene un elenco vuoto per consentire l'applicazione del Web,
senza introdurre dati editoriali FM. SHA-256 dello snapshot FM
`52bd272dec2af2f289532c866537b3fbca9d9e5f39c8716ef6d537fc3a5fe07b`.

GET /api/v1/sync?model=MODEL&app=VERSION&schema=1&cohort=42 restituisce gli snapshot compatibili, la release ammissibile e un ETag. cohort è un numero stabile casuale 0–99 generato localmente. Il contratto client prevede controllo ad avvio con rete, riconnessione e ogni sei ore, accorpamento, jitter, retry differito, verifica hash e cambio atomico di catalogo. Preferiti e ricezione restano locali. La release richiede scelta utente e verifica della firma con chiave fidata sulla radio.

Il comando publish_release BUNDLE MANIFEST SIGNATURE verifica una firma Ed25519 binaria sui byte esatti del manifest, usando RADIO_RELEASE_PUBLIC_KEY (32 byte esadecimali). Il JSON firmato contiene schema=1, kind=app, model, version, notes, from_versions (lista esplicita di versioni installate compatibili) e bundle con size, sha256 e url=/artifacts/HASH. La chiave privata rimane nell'ambiente di firma. Promuovere gli stessi tre file già verificati in staging. La prima pubblicazione parte allo 0%. Per una radio di sviluppo è possibile impostare una coorte pilota esclusiva (0–99): una percentuale positiva rende la release disponibile solo a quella coorte, zero la sospende. Lasciare il campo vuoto per il rollout percentuale ordinario. La coorte è un filtro distributivo, condiviso da tutti i dispositivi con lo stesso valore. Il curatore abilita progressivamente le coorti nel pannello. Portare la percentuale a zero sospende l'offerta. L'artefatto manifest distribuito contiene payload e signature in base64. Gli artefatti pubblicati sono immutabili e non contengono segreti.

Il 2 dicembre 2026 la VPS ha offerto `connected-10` a partire da
`connected-9` (rollout 1%, coorte 0). Verificati firma, rilettura HTTPS
e installazione dal pannello via hotspot con seriale scollegata.
[Collaudo sulla radio](../docs/research/linux-6.18/application.md#aggiornamento-ota-dal-dominio-definitivo).
Il [primo deploy automatico via SSH](https://github.com/Forest904/RadioNovelli/actions/runs/46920788815)
ha completato i test Django/PostgreSQL, il test Compose e il controllo
HTTPS dopo il deploy.

## Catasto FM AGCOM

Il **Catasto FM AGCOM** in `/operazioni/catasto/` è accessibile a Staff e Admin. La fonte AGCOM rappresenta gli impianti dichiarati. Le revisioni del Catasto, le bozze editoriali e le stazioni osservate dal tuner hanno identità e cicli distinti. La scelta della località e la distribuzione dei candidati alle radio sono lavori successivi. [Avvertenze AGCOM](https://www.agcom.it/node/10552)

### Operazioni

1. In **Nuova acquisizione**, scegliere la data degli export. La scheda guida Staff e Admin da **Acquisisci** a **Verifica** e **Attiva**. Usare **Guida: scarica e carica un export AGCOM** per aprire il Catasto pubblico, filtrare la radio analogica FM, esportare l’XLS per una regione o provincia e riportare in Radio4G il totale della ricerca. Con zero risultati, registrare il totale senza file. [Catasto pubblico](https://catastofrequenze.agcom.it/catasto/pubblico)
2. Controllare le aree mancanti e completare la copertura nazionale. Quando un limite impedisce un export regionale completo, acquisire tutte le province di quella regione. Se il profilo Playwright è configurato, si può avviare o riprendere l’acquisizione automatica. Il worker ricontrolla i file già acquisiti e riparte dalle aree mancanti. Se i totali cambiano tra le acquisizioni, creare un nuovo snapshot coerente.
3. Usare **Verifica il catasto**, controllare i conteggi di aggiunte, modifiche e impianti assenti, quindi scegliere **Attiva catasto**. Copertura, originali, eventi, impianti e report JSON sono consultabili nelle sezioni espandibili. Per ripristinare un catasto precedente, aprirlo dallo storico e attivarlo dopo il confronto.

Compose avvia `agcom`, che elabora solo richieste accodate dal pannello. L’immagine dedicata include Chromium headless e avvia il browser con sandbox. Il profilo seccomp proviene da Playwright v1.64.1 e mantiene la licenza a fianco del file. Su un checkout nativo usare `requirements-agcom.txt` oltre alle dipendenze del server, installare Chromium e le sue dipendenze con `python -m playwright install --with-deps chromium --only-shell`, poi avviare `python manage.py agcom_fm --watch`. Il lock richiede che i worker condividano lo stesso volume di stato su un singolo server. [Profilo seccomp Playwright](https://github.com/microsoft/playwright/blob/v1.64.1/utils/docker/seccomp_profile.json)

Gli originali accettati e gli export browser respinti che rientrano nel limite di dimensione sono archiviati per SHA-256 in `$RADIONOVELLI_BUILD_ROOT/server/agcom/originals`. Il database conserva area, data, nome e provenienza. Il pannello consente di scaricare i file verificati come allegati. I comandi `backup.sh` e `restore.sh` includono l’archivio e i checksum. Il proxy accetta richieste di upload fino a 17 MiB e il pannello accetta un XLS fino a 16 MiB.

### Usare un impianto nel catalogo FM

In **Impianti degli export caricati**, aprire l’area importata e cercare
per frequenza, nome, ID o ubicazione. I risultati si possono usare anche
prima che la copertura nazionale sia completa. **Usa nel catalogo FM**
propone una nuova scheda editoriale. Quando il nome coincide con una
stazione FM già presente, **Verifica frequenza** propone di aggiungerla
alla scheda esistente. Il bouquet è solo un suggerimento per il nome.
Verificare il nome editoriale e compilare PI o alias RDS sulla base di
osservazioni effettive. Il salvataggio esplicito aggiorna il catalogo FM.

Lo snapshot FM dello schema 1 include, per le frequenze associate, il
campo facoltativo `agcom_transmitters`. Contiene ID impianto, frequenza
in kHz, regione ISTAT, provincia, data dell’export e i dati dichiarati
disponibili, inclusi operatore, ubicazione, coordinate e ERP. I campi
editoriali e di identificazione RDS mantengono il comportamento esistente.
Un export provinciale resta consultabile senza attivare una revisione
nazionale.

### Collaudo del portale

Il 3 dicembre 2026 la navigazione Playwright ha ricevuto HTTP 403 prima dei filtri sia dal checkout Ubuntu sia dalla VPS Radio4G. Il replay locale dimostra navigazione, filtro FM, esito vuoto e download dei byte originali con fixture sintetiche. Restano da verificare i selettori reali, il formato reale e se per la copertura nazionale bastino 20 export. Il parser accetta gli XLS BIFF FM, compresa l’intestazione reale **FREQ. CENTRALE/PORTANTE**. L’export originale Lazio / Roma è stato collaudato offline con 323 impianti e 159 frequenze tra 87,6 e 107,9 MHz. La guida pubblica descrive la ricerca regionale con provincia opzionale e l’export delle righe selezionate. [Guida ufficiale AGCOM](https://www.agcom.it/sites/default/files/media/allegato/2024/guida_0.pdf)

Su uno staging autorizzato che raggiunge il portale:

1. Eseguire `docker compose run --rm agcom python manage.py agcom_fm --probe` per ispezionare i controlli del modulo. Ispezionare nel DOM anche lo stato dopo la ricerca, il contatore, la selezione di tutte le pagine e il controllo di export. Salvare un campione originale e confrontare formato, intestazioni e valori con il parser prima di attivare il crawler.
2. Preparare un file JSON con `selectors` (`types`, `fm`, `region`, `province`, `search`, `busy`, `total`, `empty`, `limit`, `error`, `select_all`, `export`), `regions` (codice ISTAT → valore del filtro), `provinces` (codice ISTAT → sigla → valore del filtro), `province_all` (valore dell’opzione senza filtro provinciale), `total_pattern` (regex con il gruppo `count`) e `force_provincial` (elenco di regioni da acquisire per provincia). L’adattatore attuale usa controlli HTML `select` e checkbox. Aggiornare l’adattatore se il DOM effettivo ha controlli differenti. Confrontare l’inventario provinciale del portale con quello ISTAT prima di consentire acquisizioni. [Assetti territoriali ISTAT](https://www.istat.it/classificazione/codici-dei-comuni-delle-province-e-delle-regioni/)
3. Impostare `RADIO_AGCOM_PROFILE` nel solo staging. Eseguire `docker compose run --rm agcom python manage.py agcom_fm --verify-region 12 --output /var/lib/radio4g/server/agcom/prova-lazio` su una regione con più province e pagine, cambiando se necessario il codice e scegliendo una directory nuova. Gli originali e i conteggi della prova permettono di confrontare l’export regionale con l’unione provinciale. Qualificare uno snapshot nazionale completo nello staging prima di abilitare la configurazione in produzione.

## Esplora Web e Radio Browser

La Home ordina per popolarità dello snapshot Radio Browser (voti, click,
nome e ID). Senza `sort` l'API conserva l'ordine alfabetico. Gli altri ordini
sono `name`, `name_desc`, `country`, `region`, `city`, `language`, `genre`,
`decade`, `bitrate_desc` e `bitrate_asc`. Il bitrate è quello dichiarato
per il primo stream pubblicato. I dati mancanti vanno in fondo, i voti e
click assenti valgono zero.

La ricerca `q` comprende nome e alias. Su `/api/v1/web/stations` e
`/api/v1/web/facets` ripetere una chiave per accettare più alternative.
Chiavi diverse devono essere soddisfatte insieme. Per esempio
`?decade=1980&decade=1990&genre=rock`. Ogni conteggio considera gli altri
filtri. Ai filtri geografici, lingua, genere e codec si aggiungono
`program_type`, `decade`, `coverage`, `mood`, `activity` e `bitrate_band`
(low fino a 64, medium 65–127, standard 128–191, high 192–255, very_high
da 256 kbps). Restano disponibili `bitrate_min` e `bitrate_max`.
I [vocabolari](radio/editorial_v1.py) sono condivisi con il modulo staff.
Gli URL conservano i filtri. La vista griglia o lista viene salvata nel browser.

In **Area staff → Panoramica** le segnalazioni e i problemi di stabilità
vengono raggruppati per stazione. **Manutenzione → Qualità degli stream**
ordina le criticità prima degli esiti positivi.

**Lavora in sequenza** include tutte le pagine della selezione iniziale in
Catalogo, Fonti Web, Modifiche multiple, Qualità, Duplicati e Assistenza. Dalla
Panoramica usare anche **Completa in sequenza** per dati mancanti, loghi o
generi. **Salva e continua** applica la modifica e passa alla scheda seguente.
**Verificato** registra il progresso, **Salta** lascia la voce da controllare.
Nessuno dei due pulsanti pubblica dati o chiude segnalazioni.
**Interrompi** permette di riprendere dalla Panoramica anche su un altro
dispositivo con lo stesso account. La ripresa e gli spostamenti ricontrollano
la selezione e saltano gli elementi usciti dal filtro. La migrazione 0034
aggiunge i percorsi personali, eliminati da `catalog_services` dopo 30 giorni
di inattività. Il progresso non conserva bozze dei campi modificati.

La **completezza** assegna lo stesso peso a nome, logo, Paese, lingua,
genere e presenza di uno stream. La percentuale è indicativa, indipendente
dallo Speed Test e dalle regole di pubblicazione. Regione, città, decennio,
programmazione, atmosfera e attività sono facoltativi. Lasciare vuoti i dati
incerti. La scheda aggiorna l'anteprima locale e segnala le modifiche prima
del salvataggio. Nella scheda Web logo e metadati si salvano insieme.
**Visualizza sul sito** apre la versione pubblicata in Esplora tramite
`?station=<UUID>`. In caso di conflitto confrontare i dati e copiare i valori
da conservare prima di ricaricare.

La migrazione 0035 aggiunge le preferenze per operatore e sezione.
**Tabella** offre ordinamento su tutti i risultati, colonne configurabili,
densità compatta e pagine da 25, 50 o 100 voci. La selezione esplicita dura
nella scheda del browser per gli stessi filtri. **Tutti i risultati** applica
i filtri al momento della richiesta. Su entrambe le tabelle sono disponibili
Speed Test e revisione sequenziale. **Modifica pubblicate** apre l'editor
multiplo limitato alle stazioni pubblicate della selezione.

**Modifica rapida** apre il pannello laterale. Le frecce seguono i risultati
anche oltre la pagina corrente. La chiusura interrompe l'audio, mentre i
test proseguono. Da Fonti Web si può preparare una bozza. Pubblicazione,
ritiro e cambio del principale richiedono le procedure complete.
Ctrl+S o Cmd+S salva le modifiche della scheda esistente. Esc chiude il pannello.

**Logo** accetta immagini locali anche tramite trascinamento o incolla.
Il recupero remoto usa solo la favicon registrata per la fonte e i controlli
di rete dello Speed Test. Il limite remoto è 4 MiB e 12 megapixel.
Controllare l'anteprima e i diritti, scegliere **Usa questo logo** e salvare.
Il server normalizza il PNG entro 192 × 192 pixel. La cronologia editoriale
continua a coprire solo i metadati.

I suggerimenti usano i dati della fonte, il vocabolario dello staff e le
[anagrafiche locali](radio/data/README.md). Le proposte compilano soltanto
campi vuoti. La Panoramica raggruppa le anomalie del catalogo pubblicato.
Il controllo del bitrate confronta le ultime due misure complete valutabili
nei 30 giorni del profilo corrente. Entrambe devono discostarsi di oltre il
25% dal dato dichiarato. I loghi con la stessa impronta sono segnalati come
informazione. Gli avvisi non modificano le stazioni. Ignora e Mantieni
ricordano fino a 2.000 decisioni per operatore legate ai dati esaminati.

La scheda Web gestisce identità, contenuti e streaming. Alias storici,
copertura, provenienza e diritti vengono conservati internamente. La
copertura resta disponibile per compatibilità API. Le nuove stazioni
manuali sono Web e indicano diritti da verificare. Per creare una stazione
FM usare **Area tecnica → Stazioni FM** oppure il percorso AGCOM.
La migrazione 0032 identifica i ritiri documentati dalla 0023 ancora
assenti dal catalogo. Le altre schede mai pubblicate o senza prove di
ritiro sono elencate fra le bozze. Il ritiro conserva la scheda Web.
Salvare una scheda fuori catalogo non la pubblica. Usare **Pubblica nel
catalogo** per confermare separatamente la pubblicazione dei dati salvati.

Al deploy la migrazione 0023 ritira una volta sola i 14 UUID indicati
[nella migrazione](radio/migrations/0023_retire_web_stations.py), anche
in caso di cambio di stream. È una scelta editoriale dopo due verifiche
HTTP HEAD, senza misura della continuità audio. Restano disponibili
fonti, schede, preferiti e artefatti storici. La 0024 aggiunge i campi e
la 0025 normalizza i dati espliciti del catalogo Web attivo senza pubblicare
bozze. La regressione locale sullo snapshot del 29 dicembre 2026 ha
conservato 62 stazioni su 76 e tutti i relativi stream. I conteggi sul
server dipenderanno dalle modifiche intervenute. Verificare il nuovo
digest dopo il deploy. Tornare indietro nelle migrazioni non ripubblica
le voci ritirate. Per ripristinarle usare la revisione staff.

Il servizio Compose `directory` accoda l'Italia al primo avvio. Il worker
importa pagine Radio Browser in PostgreSQL, conserva le correzioni del
curatore e rinnova le aree coperte ogni giorno. Le richieste circoscritte a
una nuova nazione la accodano una sola volta. Le ricerche regionali usano
la copertura della nazione. Per uno staging senza Compose usare
`python manage.py sync_directory --seed-italy` per elaborare la coda
corrente, oppure aggiungere `--watch` per lasciare il worker attivo.

In **Directory stations**, verificare i metadati e gli eventuali duplicati.
Per una prova server su un singolo candidato usare
`python manage.py check_directory_stream STATIONUUID`. Il probe
registra raggiungibilità e presenza di PCM decodificabile in un estratto.
Un HLS cifrato o con segmento di inizializzazione richiede una verifica
separata. La prova server non valuta la fluidità sulla radio.

### Manutenzione Web e player

Le migrazioni 0026–0030 introducono scansioni del catalogo, vocabolario
dei generi, cronologia, titoli in diretta, coppie escluse e segnalazioni.
Prima del deploy salvare PostgreSQL e verificare la configurazione dei
worker. Installare il codice web, gli statici e i worker della stessa
revisione. Il servizio Compose `catalog-services` esegue
`python manage.py catalog_services --watch` per le scadenze giornaliere e,
se abilitati, i titoli. Non richiede il profilo `stability`.

**Panoramica** usa il primo stream pubblicato. I contatori aprono la
selezione corrispondente. Copertura e percentuale di stazioni stabili
sono distinte. Una fonte senza un test valido resta da verificare.
Con il worker di stabilità attivo, `RADIO_DAILY_SCAN=1` pianifica la
scansione alle 04:00 Europe/Rome, recuperandola se il worker riparte più
tardi nella stessa giornata. Per mantenere solo le verifiche manuali,
impostare `RADIO_DAILY_SCAN=0`. Usare un solo worker con due slot.
Le richieste manuali hanno precedenza sui lavori automatici in attesa.
Gli errori transitori della scansione prevedono un nuovo tentativo dopo
15 minuti. Controllare il segnale di attività in Panoramica e la data
dell'ultima scansione completa. Nessun esito cambia il catalogo.

**Modifiche multiple** modifica uno o più metadati con un'operazione per
campo. Selezionare le singole righe anche su più pagine oppure tutti
i risultati filtrati. Verificare l'anteprima, valida 15 minuti. Per i
campi multipli si possono aggiungere, sostituire o rimuovere valori.
La conferma produce un unico snapshot. Le bozze divergenti e le modifiche
concorrenti sugli stessi campi bloccano il salvataggio. **Cronologia**
raggruppa le operazioni per giorno e permette di ripristinare per 30 giorni
i campi editoriali Web ancora compatibili. Il ripristino non annulla
cambi di indirizzi, vocabolari, loghi o ritiri. In **Generi musicali**
lo staff gestisce famiglie, nomi, sinonimi e accorpamenti.

La migrazione 0031 porta il vocabolario iniziale a 93 generi in 17 famiglie
e conserva nomi e sinonimi personalizzati. In **Scheda** e **Modifiche multiple**
cercare un nome, una famiglia o un sinonimo, poi selezionare le caselle.
Le etichette si rimuovono con ×. Il catalogo conserva il formato testuale
separato da virgole, con un massimo di 100 caratteri per stazione Web.
In gestione rapida l'anteprima controlla anche la lunghezza dopo le aggiunte.
Il filtro **Generi da rivedere** individua i termini preesistenti sconosciuti.
Si possono mantenere sulla stazione originale, sostituire o registrare
nel vocabolario. La scheda FM continua ad accettare testo libero.

Alla creazione da Radio Browser vengono assegnati solo i generi attivi
riconosciuti che rientrano nel limite. I tag originali restano consultabili
in **Aggiungi stazioni**. Svuotare i generi mantiene la selezione vuota anche alle
pubblicazioni successive. Per gli import JSON Web usare nomi o sinonimi
registrati. Un nuovo genere sconosciuto interrompe l'importazione.

**Confronta stream** mostra le priorità e le verifiche per ogni indirizzo.
Aggiungere un nuovo stream con priorità successiva nella scheda della
stazione. Ascoltarlo nel confronto e confermare la promozione, prendendo
visione dell'avviso se necessario. Lo stream precedente resta disponibile.
**Possibili duplicati** confronta indirizzi, nomi, alias, sito e località.
Copiare un'alternativa non ritira la stazione sorgente. Un ritiro va
confermato separatamente. Le esclusioni decadono al cambio dei dati
confrontati. I preferiti non vengono trasferiti.

**Ultime ascoltate** salva nel browser al massimo 12 ID dopo 10 secondi
di riproduzione, con rimozione singola o completa. La lista è condivisa
tra chi usa lo stesso profilo del browser. **Scopri una radio** sceglie
su tutti i risultati filtrati. Il click avvia la riproduzione.
Gli utenti autenticati possono segnalare un problema dalla scheda o
dal player. La pagina **Assistenza → Segnalazioni Web** raggruppa le
richieste per stazione, categoria e impronta dello stream. Limiti per
account in 24 ore: 10 segnalazioni e una per stazione e categoria.
I dettagli delle segnalazioni chiuse vengono rimossi dopo 90 giorni.

**Metadati in diretta** richiede le stesse restrizioni di uscita del
worker di stabilità, applicate a `catalog-services`. Abilitare
`RADIO_LIVE_METADATA=1` per web e servizio. Nella scheda staff inserire
un endpoint ufficiale JSON o di testo semplice e usare “Salva e verifica”.
Per Icecast con più sorgenti scegliere l'indice esatto, per esempio
`icestats.source.0.title`. Per SHOUTcast JSON usare `songtitle` se
disponibile. Il worker limita dimensione a 64 KiB e attesa a 6 s.
La cache è condivisa per stazione, aggiornata su richiesta circa ogni
20 secondi e scade dopo 60 secondi. Nessuno storico dei brani.
L'assenza del titolo non interrompe la riproduzione.

### Stabilità streaming per lo staff

La migrazione 0022 crea analisi e conferme separate dal catalogo. La funzione
è spenta di default. Prima dell'attivazione applicare al worker un filtro
di uscita sul firewall dell'host, anche per IPv6. Consentire DNS al resolver,
PostgreSQL al solo database e TCP pubblico su 80, 443, 8000, 8080 e 8443.
Negare reti locali, metadata, host e altre destinazioni. Compose da solo
non imposta questo filtro. Verificare in staging il blocco anche dopo un
redirect. Ogni richiesta valida tutti gli indirizzi DNS e fissa quello
usato per la connessione. FFmpeg riceve solo byte via pipe. HLS e playlist
non vengono seguiti e restano inconcludenti.

Dopo migrazione e raccolta degli statici, impostare
`RADIO_STREAM_STABILITY=1` per web e worker. In Compose includere il profilo
`stability` all'avvio dello stack. In alternativa dalla directory server
eseguire `python manage.py analyze_streams --watch` con PostgreSQL e FFmpeg.
Senza `--watch` il comando preleva al massimo un lavoro. Per tornare al
flusso precedente disabilitare il flag sul web e fermare il worker.

La scheda **Aggiungi stazioni** avvia una prova server anche senza riproduzione
nel browser. Il cambio di indirizzo seleziona la relativa misura. L'elenco
mostra l'indirizzo già pubblicato dalla fonte se ancora disponibile, altrimenti quello
risolto o originale. Le prove in corso sono condivise, quelle concluse
valgono 24 ore per impronta dell'URL e versione del simulatore.
Una misura inconcludente viene riprovata alla riapertura. La prova continua
alla chiusura della pagina e con Stop. Durata di ascolto simulato 60 s,
oppure 300 s su richiesta. Fino a due prove concorrenti per worker.
La coda ha un limite separato di 24 ore. Un lavoro in esecuzione scaduto
50 secondi oltre la durata prevista viene riaccodato una volta. I risultati
diagnostici scadono dopo 30 giorni. I log `stream_analysis` riportano ID, esito e durata.
Verificare coda e distribuzione dei risultati in `StreamAnalysis`, deroghe
in `StreamAcknowledgment`. Il servizio non archivia audio.

La migrazione 0033 collega l'indirizzo pubblicato alle fonti ancora
corrispondenti e assegna **Sistema** alle prove automatiche riconoscibili.
Per le altre misure preesistenti l'origine appare come **Non disponibile**.
Le nuove prove distinguono **Apertura scheda**, **Staff** (ripetizione,
analisi estesa e verifiche multiple) e **Sistema** (scansione e ritentativi).
La priorità può cambiare senza modificare l'origine. Un test condiviso
compare una sola volta. Un nuovo tentativo dopo un'interruzione mantiene
visibile il tentativo precedente.

In Fonti Web, nella scheda della stazione pubblicata e nel confronto,
**Storico Speed Test** mostra i tentativi avviati e conclusi entro la finestra
di 30 giorni per indirizzo e profilo corrente. Staff e Admin possono espandere
i cinque più recenti, caricare i dettagli tecnici e vedere gli altri esiti.
Il grafico omette i risultati senza punteggio. La durata effettiva comprende
la connessione e la chiusura del processo di misura.

**Qualità degli stream** filtra anche per andamento, ricorrenza, scadenza,
assenza di prove ed esito incerto. L'andamento usa gli ultimi cinque risultati
con punteggio da 1 (Instabile) a 4 (Eccellente), passando per A rischio e Buona.
La media degli ultimi due indica miglioramento o peggioramento se si discosta
di almeno mezzo punto da quella dei tre precedenti. Tre o più risultati
Instabile o A rischio su cinque indicano problemi ricorrenti. Il confronto
suggerisce alternative con esito verde valido superiore. Il cambio resta manuale.
Durante una nuova prova l'esito precedente è solo informativo.

Il tachimetro **Speed Test Radio** indica la riserva audio ordinaria da 0
a 6 secondi. Il worker invia circa un campione al secondo, anche durante il
caricamento. La ricezione è calcolata sui byte ricevuti negli ultimi tre
secondi (finestra più breve in avvio). In buffering il quadrante indica
zero fino alla ripresa. Dopo quattro secondi senza dati recenti torna neutro.
Al termine mostra l'ultimo campione. I colori della scala indicano solo la
riserva istantanea. Per la pubblicazione vale il giudizio delle due
simulazioni sull'intera prova. Riavviare il worker insieme al web quando si
aggiorna il formato della telemetria.

La stima sperimentale `web-1` riproduce le soglie del buffer Web Radio
sui frame PCM a 48 kHz decodificati dal server. Confronta la consegna
ordinaria con ritardi fino a 150 ms, pause di 500 ms ogni 15 s e 750 ms
al secondo 40, recupero fino a velocità doppia. Senza interruzioni su
entrambi i percorsi il verde richiede riserve minime di 500/200 ms
(ordinaria/con ritardi), 750/400 ms per quattro barre. Due interruzioni
ordinarie, almeno 3 s di buffering o arresto dello stream danno rosso.
Margine scarso o fallimento della sola simulazione degradata danno arancio.
Cambiare la versione in caso di modifica delle soglie. Il confronto
degli stream alternativi continua a richiedere l'ascolto prima della
sostituzione, anche con una misura verde.

Per il collaudo del portale con PostgreSQL di prova, Playwright e Chromium locali
usare `RADIO_PORTAL_BROWSER_TESTS=1 python manage.py test radio.test_portal_journeys`.
La prova percorre pubblicazione, modifica e ripristino, ascolto e segnalazione,
sostituzione dello stream e chiusura in Assistenza. Usa sessioni separate per
staff e ascoltatore, simula la riproduzione e il risultato della misura e
blocca nel browser le richieste esterne. Nel confronto la conferma riguarda
solo lo stream scelto. Gli altri indirizzi pubblicati restano disponibili,
le alternative in bozza restano escluse e se cambiano gli indirizzi o i dati
tecnici occorre riaprire il confronto.

Prove offline con `python manage.py test radio.test_stability` e suite
completa PostgreSQL. Restano da confrontare almeno 30 stream con ascolti
di almeno 5 minuti sull'apparecchio, includendo sorgenti critiche e stabili,
MP3, AAC e HLS. Registrare condizioni di rete, avvio e pause. Obiettivo
zero falsi verdi anche su un secondo campione indipendente dopo taratura.
Il percorso di rete, il decoder e la temporizzazione della radio possono
differire da quelli del server.

### Collaudo dei percorsi staff

Il collaudo locale del 30 dicembre 2026 con PostgreSQL e Chromium
ha superato 122 test, inclusi storico e andamento degli Speed Test,
accessi e scadenze, pubblicazione con misura positiva,
conferma dopo Stop, cambio di stream, ritiro e ripubblicazione, modifiche
concorrenti, anteprima, ritorno ai risultati e gestione di una segnalazione.
Verificati anche isolamento e scadenza dei percorsi personali, ripresa dopo
logout, selezioni su più pagine e annullamento della conferma in Chromium.
La riproduzione e i risultati del test nel browser sono simulati. Verificate
le larghezze 375, 768, 1024 e 1280 px sulle viste principali e 1920 px
sulla tabella. Verificati in Chromium il passaggio fra pagine dal pannello,
la selezione persistente e il salvataggio coordinato di località e logo.
Il recupero remoto delle immagini è stato simulato. Su SQLite isolato
superati i sette test di `radio.test_workspace` e la sequenza di migrazione
0034 → 0035 → 0034 → 0035. Tornare a 0034 elimina le preferenze e gli avvisi ignorati.

In una prova separata su PostgreSQL con 1.000 e 10.000 stazioni sintetiche
e snapshot simulato in memoria, la seconda pagina da 100 risultati ha
richiesto 11–12 query per vista. Provati nome, completezza e stabilità del
catalogo, nome, bitrate e presenza in catalogo delle fonti. Le misure
escludono la lettura dello snapshot reale e i tempi di rete. Restano da osservare
il primo utilizzo da parte di un operatore nuovo e il confronto tra
scheda pubblicata e catalogo ricevuto dalla radio dopo la sincronizzazione.

### Revisione della fonte

In **Aggiungi stazioni** una misura valida Buona o Eccellente permette
di pubblicare senza ascolto e senza registrare un ascolto manuale.
Altrimenti avviare l'audio e confermare il rischio, anche a test spento.
Stop conserva l'ascolto nella scheda. Cambiare indirizzo lo azzera.
Il browser attesta l'avvio della riproduzione, senza prova dell'ascolto
umano. Il server ricontrolla la sessione, la fonte, l'indirizzo e la revisione
della misura prima della pubblicazione. Un nuovo esito richiede una nuova
verifica. **Ritira dal catalogo** richiede conferma e conserva l'identità
della stazione. Gli esiti manuali preesistenti restano nel database.
Il portale ha dismesso la registrazione manuale e la pubblicazione
salva separatamente l'indirizzo scelto. La scheda fonte permette di cercare il logo su Google e
caricarlo prima o dopo la pubblicazione. Staff e Admin possono anche
aprire il caricamento dalla scheda della stazione in Esplora.

`GET /api/v1/web/stations` restituisce fino a 25 stazioni pubblicate,
il conteggio e un cursore vincolato a filtri e revisione. Filtri disponibili
`q`, `country`, `region`, `city`, `genre`, `language`, `codec`,
`bitrate_min`, `bitrate_max` e `sort=popular`. Usare
`GET /api/v1/web/facets` oppure `include_facets=1` per i conteggi.
Un cursore di una revisione superata restituisce HTTP 409 e il client può
ricaricare la prima pagina. I dati sorgente provengono da
[Radio Browser](https://www.radio-browser.info/).

## Identificazione musicale

Ottenere i cinque file giornalieri fingerprint, meta, track_fingerprint, track_meta e track_mbid in formato JSONL.GZ e importarli da una directory locale. Il primo giorno scelto definisce il punto di partenza del pilota. Per ricostruire i riferimenti storici occorre partire dal primo incremento disponibile. Le impronte AcoustID e i metadati contribuiti provengono dal progetto AcoustID e dai suoi contributori (CC BY-SA 3.0). Il collegamento MusicBrainz–AcoustID è CC0. L'indice derivato seleziona parole Chromaprint e le associa a posizioni e ID. Conservare questa attribuzione e la licenza quando si distribuiscono i dati derivati. [Dataset e licenza](https://acoustid.org/database) · [Incrementi pubblici](https://data.acoustid.org/) · [CC BY-SA 3.0](https://creativecommons.org/licenses/by-sa/3.0/)

```bash
python manage.py import_acoustid /percorso/incrementi 2026-10-01
python manage.py issue_device
```

Il comando sync_acoustid scarica e applica il giorno successivo al checkpoint. Al primo avvio richiede --first-day YYYY-MM-DD. Pianificarlo giornalmente sul server. L'importatore applica ogni giorno intero in transazione, verifica la sequenza dei giorni successivi e pubblica una copia SQLite di sola lettura tramite rename atomico. Il file music.previous.sqlite3 conserva la precedente pubblicazione. Un giorno isolato può contenere collegamenti a impronte o metadati di giorni precedenti. Il matcher del pilota usa il titolo e il credito artista contribuiti in AcoustID e aggiunge il MusicBrainz recording ID quando univoco. Con import_musicbrainz FILE si caricano le entità recording dal dump JSONL MusicBrainz estratto. Quando il recording ID identifica una di queste entità, il server usa il credito completo per la card e il primo artista per la ricerca YouTube. In assenza di quel collegamento usa il credito AcoustID disponibile. Per il catalogo integrale occorre misurare spazio, tempi di ricostruzione e selettività dell'indice.

POST /api/v1/music/recognize con Authorization: Bearer TOKEN, Content-Type: audio/wav e corpo WAV PCM 16 kHz mono signed 16 bit, da 8 a 20 secondi (12 consigliati). Il token del dispositivo viene mostrato una volta e può essere revocato dal pannello.

Il servizio usa AudD come primo tentativo quando configurato. La clip WAV
validata viene inviata via HTTPS a [AudD Standard Recognition](https://docs.audd.io/).
Timeout, errori, risultato assente e budget esaurito usano la pipeline
locale. Il server non invia clip non valide.

Impostare `AUDD_API_TOKEN` nel file d'ambiente protetto e ricreare il solo
servizio `music` per applicare la modifica. `AUDD_MAX_ATTEMPTS` vale 300 di
default. Impostarlo in base al credito disponibile, tenendo conto delle
richieste effettuate fuori da Radio4G e della scadenza della prova.
Il contatore nel database è cumulativo, condiviso tra i worker e aumenta
prima dell'invio, anche se la richiesta va in timeout. Per disattivare
AudD, svuotare il token o impostare il tetto a zero e ricreare `music`.
Dopo il ripristino di un backup, verificare il credito prima di riattivare
AudD perché il contatore salvato potrebbe essere precedente ai consumi
effettivi.

Se AudD risponde senza corrispondenze e manca l'indice SQLite locale,
il servizio restituisce 204 senza corpo. Verificare separatamente il
fallback con indice presente. Per la prova CD dal pannello consultare il
[collaudo audio](../docs/research/linux-6.18/application.md#collaudo-audio-di-consolidation-3).

Il matcher cerca allineamenti a offset libero con voti sulle parole e distanza binaria. Un risultato 200 contiene title, artist, album/year/musicbrainz_id se univoci e action di tipo youtube_search. Il mancato match o un risultato ambiguo produce 204 vuoto. Errori di formato/dimensione producono 400/415/413. Saturazione o indisponibilità producono 429/503. La radio deve scartare risposte a sessioni di ascolto superate. Il server non archivia clip o impronte delle richieste. Il rilevamento editoriale di spot e conduttori è sperimentazione futura. Una canzone in uno spot può ancora produrre un match.

## YouTube e diagnostica

Con YOUTUBE_API_KEY sul server, POST /api/v1/youtube/search accetta un bearer e JSON con query e restituisce url del player incorporabile, 204 per zero risultati, 503 per indisponibilità. Per l'interfaccia web aprire /youtube/ con bearer sulla prima richiesta. Il server crea una sessione per il modulo con CSRF, player e Indietro. Il pulsante artista usa lo stesso risolutore. Ogni servizio dispone di 24 richieste al minuto per dispositivo. RADIO_YOUTUBE_SEARCHES_PER_UTC_DAY imposta il tetto globale di tentativi al giorno UTC (100 di default). La chiave Google va limitata all'API e al server.

La ricerca nativa della radio usa lo stesso endpoint autenticato e apre
`GET /youtube/player/` in Chromium durante la digitazione. Distribuire
questa pagina HTTPS prima della candidata app. La pagina pubblica non
crea una sessione e riceve l'ID del video solo quando la radio ha un
risultato. Il log `youtube_upstream` riporta la durata della ricerca Google.

POST /api/v1/diagnostics accetta un oggetto JSON di soli contatori crash, error, slow_ui, update_failed e catalog_failed, ciascuno fra 1 e 100. Il server aggrega per giorno. Pianificare purge_diagnostics giornalmente per la retention di 30 giorni anche senza nuovi invii. Salvare PostgreSQL e gli incrementi sorgente con checkpoint e attribuzioni, provare il ripristino in staging e mantenere separati i segreti di firma. GitHub Actions esegue migrazioni e test su PostgreSQL.

## Evidenze e prossima prova

Importato in WSL il lotto del 1 ottobre 2026 con 13.494 impronte e 2.930.818 ancore, indice pubblicato di circa 185 MiB. Su 100 riferimenti dotati di metadati, cercando 76 parole contigue estratte a metà della stessa impronta, 95 titoli/artisti corretti, 5 esiti vuoti e zero identificazioni errate; p95 del solo matcher circa 76 ms in sequenza. Il dato misura il recupero dall'indice in condizioni ideali. Il test HTTP sintetico esercita anche WAV, FFmpeg, esiti ambigui e negativi.

La prova HTTP estesa, i risultati per categoria e i limiti della simulazione FM sono riportati nella sezione Corpus e risultati. La qualifica hardware rimane nella roadmap.

Il workflow manuale di promozione usa lo stesso artifact ID di GitHub Actions in staging e produzione. Configurare i runner dedicati con RADIO_PYTHON, RADIO_MANAGE, connessione al DB, chiave pubblica e ambiente Django. Configurare la protezione dell'ambiente radio-production per consentire la promozione dopo la verifica in staging. L'archivio firmato contiene bundle, manifest.json e manifest.sig. La promozione inserisce l'offerta al rollout iniziale zero.

## Pubblicazione e staging

Per una sessione di assistenza, la radio abilita per 30 minuti **Consenti
assistenza** in Impostazioni → Aggiornamenti. In **Dispositivi** cercare
l'ID breve mostrato sul pannello, selezionare la radio e usare **Richiedi
report tecnico**. La richiesta è valida per 15 minuti. Il report compare in
**Report tecnici** in `/operazioni/supporto/`, per Staff e Admin. Contiene eventi tecnici numerici
selezionati dai log in RAM e un sommario del kernel. Il comando
`purge_diagnostics` rimuove i report sette giorni dopo la scadenza.

Durante l'assistenza, la radio interroga circa ogni 20 secondi
`/api/v1/support/report` sul proprio server HTTPS con il bearer del
dispositivo. La richiesta identifica un report e il POST riceve al massimo
48 KiB. Un reinvio identico è idempotente. Il client raccoglie soltanto
fonti predefinite, senza esecuzione di comandi o percorsi scelti dal server.

Le modifiche alle stazioni pubblicate aggiornano il catalogo comune.
La cronologia Web permette di ripristinare i dati editoriali compatibili.
Per FM usare il percorso dedicato nell’Area tecnica.
Per il primo caricamento italiano usare `python manage.py import_stations staging/stations-it.json`. Il file riporta le fonti delle emittenti per nomi, frequenze e link. I casi di omonimia, PI e loghi nei test sono sintetici.

La migrazione 0005 segnala eventuali duplicati modello/versione da risolvere prima del vincolo di unicità. In sync, una release fuori rollout lascia disponibile quella precedente compatibile. La ripubblicazione dello stesso manifesto mantiene il rollout corrente. I nuovi bundle risiedono in `$RADIONOVELLI_BUILD_ROOT/server/bundles/`. Per spostare anche un bundle storico usare gli stessi tre file firmati con publish_release. Gli artefatti storici in PostgreSQL restano leggibili nel frattempo.

Per il proxy includere [la location interna Nginx](staging/bundles.nginx.conf) e impostare RADIO_ACCEL_BUNDLES=1. Allineare alias e build root, assegnare al processo web accesso in lettura alla directory e ai file 0640 tramite gruppo condiviso. Senza accelerazione Django serve i file in streaming. I log applicativi registrano nome dell'endpoint, stato e durata in millisecondi. Aggregare il percentile 95 per endpoint e intervallo. I log dei job registrano esito, durata e picco RSS del processo. Gli eventi audio_pool=saturated e youtube_budget=exhausted distinguono le rispettive cause. /health/sync verifica PostgreSQL e mostra le date delle ultime pubblicazioni disponibili, /health/music mostra giorno dell'indice e dimensione. Configurare il monitor del proxy per interrogarli separatamente.

I [timer](staging/radio-job@.timer) e il relativo [servizio](staging/radio-job@.service) assumono il checkout in /srv/radio4g, il venv in /srv/radio4g/venv e le variabili in /etc/radio4g/staging.env. Dopo il primo import, installare le due unità e abilitare le istanze radio-job@sync_acoustid.timer, radio-job@check_streams.timer e radio-job@purge_diagnostics.timer. Il job degli stream richiede la restrizione di rete indicata sopra.

[Backup](staging/backup.sh) e [ripristino](staging/restore.sh) usano PGDATABASE, i normali parametri di connessione PostgreSQL e RADIONOVELLI_BUILD_ROOT. Eseguire con bash e una directory di backup come argomento. Il restore richiede un DB già creato e vuoto e un nuovo percorso di stato. Verifica i checksum prima di caricare dump, bundle e indice musicale. Proteggere il backup come il DB, che contiene anche credenziali amministrative e dati storici del vecchio pannello. Custodire separatamente segreti e chiave pubblica fidata. Nel venv **di collaudo** con pgserver installato, `python staging/verify_restore.py /path/app-update.tar.gz --nginx /usr/sbin/nginx` verifica pubblicazione, promozione e restore in tre ambienti temporanei. Usa una chiave di prova, verifica firme, cataloghi e riconoscimento, effettua quattro download concorrenti e sospende la release ripristinata.

### Corpus e risultati del banco audio

`python staging/pilot_corpus.py /percorso/nuovo` genera clip WAV autorizzate, attribuzioni, manifest e indice di riferimento dedicato. Usare questo indice solo in uno staging separato. Il pilota usa *Vibe Ace* e *Dance of the Sugar Plum Fairy* di Kevin MacLeod, *Let's Go Fishin'* di Karissa Hobbs (CC BY 3.0), *Hungarian Dance no. 5* della US Army Strings (pubblico dominio), un loop di tromba di Mihai Sorohan (CC BY 3.0) e una lettura di Garth Comira da LibriSpeech (CC BY 4.0). Gli estratti, il filtraggio, la transcodifica e il mix parlato/musica sono trasformazioni locali. [Crediti musica](https://librosa.org/data/audio/Kevin_MacLeod_-_Vibe_Ace.txt) · [Crediti parlato](https://librosa.org/data/audio/5703-47212-0000.txt)

Con quattro worker e RADIO_BENCH_TOKEN impostato su un token di prova, eseguire `python staging/benchmark_music.py /percorso/manifest.json http://localhost:8000`. Ogni riga del manifest include file, rights, recording_group, split (tune/evaluation), category ed expected. Il campo facoltativo covered registra la presenza verificata di una registrazione nel repertorio e permette di misurare la copertura separatamente dagli esiti. Un positivo richiede ID MusicBrainz oppure titolo e artista. Un negativo richiede null. Per clip indipendenti etichettare fm e web separatamente dalle simulazioni. Il comando rifiuta duplicati e gruppi condivisi tra taratura e valutazione e restituisce codice 1 con gate aperto.

**Qualifica HTTP in WSL.** Il banco combina tre incrementi AcoustID reali e quattro riferimenti musicali controllati (40.031 impronte totali). Le clip WAV sono decodificate a partire dall'audio. La ricerca parte da offset diversi. In un DB PostgreSQL temporaneo 48 dispositivi simulati condividono quattro worker e rispettano i normali limiti di richiesta.

| Campione indipendente dalla taratura | Esito |
|---|---|
| 12 estratti puliti, 4 registrazioni note | 12 identificazioni corrette |
| 1 transcodifica Web simulata | Identificata |
| 1 estratto con filtro FM simulato | 204, brano mancato |
| 1.005 negativi, inclusi 1.001 campioni di parlato, un brano fuori indice, silenzio, jingle e uno spot simulato | 1.005 risposte vuote |
| Intero endpoint, quattro richieste concorrenti | p95 166 ms |

I tre gate quantitativi sono superati su questo corpus. I riferimenti aggiunti verificano il matcher con identità certa. La prevalenza di parlato inglese e il singolo spot simulato limitano la generalizzazione. Per una prova indipendente del repertorio, sulla playlist ufficiale di Virgin Radio Italia consultata il 26 novembre 2026 il confronto esatto titolo/artista ha verificato 0 collegamenti a impronte su 30 crediti distinti nel solo indice dei tre giorni. Un credito non confermato può dipendere da metadati incompleti, varianti o copertura dei dump. [Playlist dell'emittente](https://www.virginradio.it/playlist/)

Per ripetere la prova, usare il venv di collaudo con pgserver==0.1.4, FFmpeg, curl e il build root WSL. INDEX, ARCHIVE e le cartelle vanno forniti come percorsi assoluti. Il generatore verifica il checksum ufficiale dell'archivio OpenSLR, produce estratti di parlato consecutivi senza sovrapposizione e conserva il capitolo di provenienza. Il banco crea una copia temporanea dell'indice, aggiunge le quattro registrazioni con ID riservati al test e verifica i risultati per HTTP. I file audio rimangono nel build root. [LibriSpeech test-clean e attribuzione](https://www.openslr.org/12/)

```bash
python staging/pilot_corpus.py "$PILOT"
python staging/speech_corpus.py "$ARCHIVE" "$SPEECH"
python staging/verify_audio.py "$INDEX" "$PILOT" "$SPEECH"
python staging/repertoire.py "$INDEX" "$PLAYLIST_CSV"
```

La verifica del repertorio usa un CSV con colonne artist e title. Le operazioni giornaliere si possono verificare attraverso il riepilogo percentili, saturazione e fallimenti con `journalctl --since today -o cat | python staging/summarize_operations.py`. I tre timer sono stati caricati e i servizi eseguiti con successo in uno staging WSL temporaneo. La procedura di promozione è stata provata su due DB locali distinti con lo stesso bundle, manifesto e firma. Il secondo ambiente pubblica allo 0% e verifica tramite verify_release il contenuto esposto. Il workflow GitHub comprende lo stesso controllo in entrambi gli ambienti.

Su una copia dell'indice dei due giorni precedenti, il lotto AcoustID del 3 ottobre 2026 ha portato l'indice da 392.318.976 a 582.635.520 byte. Il job ha impiegato 33 s, con picco RSS di 52.228 KiB e circa 1,56 GB di file campionati nella directory di stato (esclusi gli scaricamenti in sottodirectory). Durante l'import sono state completate 75 ricerche dello stesso estratto di impronta, p95 65 ms. Sul bundle app reale da 2.436.590 byte, quattro download HTTP via Nginx locale dopo il ripristino hanno completato la verifica SHA-256 in 32 ms complessivi. Sono misure host con cache e filesystem locali.
