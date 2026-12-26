# Wi-Fi e rete

WPA2, DHCP, DNS e NTP provati. Verificare captive portal, reconnect e passaggio a LTE.

## Riassociazione e trasferimento LAN del 4 dicembre 2026

Dopo una perdita di collegamento con l'hotspot di banco, `wlan0`
risultava down e WPA in scansione con il precedente indirizzo ancora
assegnato. Durante la riassociazione richiesta dalla seriale,
`wlcore` ha registrato un watchdog, una WARNING e il recupero
dell'hardware con firmware `8.9.1.0.3`. L'associazione si è completata
e WPA ha riportato `COMPLETED`. Dallo stesso hotspot la radio ha
scaricato via HTTP l'ELF diagnostico in RAM e ne ha verificato lo SHA-256.
Alla verifica successiva `tainted=512`. La causa del watchdog e
l'origine dell'abort della UI restano aperte.
[Diagnostica app e cattura seriale](application.md#trasferimento-lan-della-diagnostica-prima-del-por).

## Accesso alle reti con captive portal

La candidata `camera-portal-1` distingue connessione Wi-Fi locale e accesso a
Internet. Dopo il DHCP controlla due endpoint Radio4G con richieste anonime
vincolate a `wlan0`. Redirect, pagina HTML o risposta 511 sul controllo HTTP
segnalano un possibile portale. HTTPS verificato con risposta 204 conferma
Internet. Un errore di rete o TLS senza risposta di portale lascia l’accesso
da verificare.

Da Impostazioni → Wi-Fi, **Accedi alla rete** apre il Browser temporaneo sul
controllo HTTP. Completare il login del luogo e premere **Verifica accesso**.
Indietro chiude il Browser e ripete il controllo. Il cambio Wi-Fi o il
passaggio a LTE chiudono la sessione del portale.

Il controllo HTTPS richiede ora e CA attendibili. Login sintetico in Chromium
e risposte HTTP/HTTPS del proxy sono verificati offline. Pubblicare entrambi
gli endpoint nella finestra del prossimo bundle cumulativo e usare un AP con
portale controllato per verificare login, annullamento e un ascolto Web seguito
da Stop dopo l’accesso.
[Configurazione del proxy](../../../server/README.md#endpoint-per-le-reti-con-captive-portal).


## Prototype 1 R07 live, 29 ottobre 2026

Il primo tentativo automatico ha fallito in associazione; reconnect manuale
riuscito con IP `10.232.84.28`, gateway/DNS, NTP e `https_trusted=1`.
Utente conferma perdita rete, Stop e reconnect con Web; rete salvata riletta
dopo stop/start e POR. Nessuna credenziale registrata nel dossier. Alcune
stazioni Web hanno audio, altre `errno=11` o scatti: associare formato e
risultato in una prova controllata prima di attribuire il difetto a HTTP,
HTTPS, HLS, app o sorgente remota.

## Contesto delle prove precedenti

WPA2/DHCP/DNS e NTP hanno prove live; i metodi Wi-Fi estesi restano verificati
solo offline. L03/F04 governano uplink, reconnect e coesistenza; il server futuro
non deve condizionare le funzioni locali o la connettivita della radio.

Sul boot salvato corrente, `openssl-pthread-2` ha ristabilito Wi-Fi con
IP `10.0.0.8`, NTP e attestazione HTTPS dopo POR. La prova non estende la
qualifica a tutte le reti, al reconnect sotto fault o ai metodi Wi-Fi estesi.
[Roadmap](../../roadmap.md) e la
[matrice periferiche](../../qualification.md) distinguono obiettivi e prove.
Le procedure e gli artefatti sotto conservano il proprio perimetro storico;
non autorizzano nuove connessioni o promozioni hardware.

## Percorso qualificato

```text
USDHC1/SDIO -> TI WL1837 -> wlcore/wl18xx -> wlan0
             -> WPA2-PSK/CCMP -> DHCP -> DNS/IP -> HTTP
```

Il percorso e stato verificato da cold boot RAM in due POR e riconfermato nell'artefatto ram10 senza regressioni.

## Risultato live

- SDIO vendor/device `0097:4076`;
- WL18xx PG 2.2, IRQ GPIO6_IO11;
- firmware `8.9.1.0.3` e interfaccia `wlan0`;
- scansione 2,4 e 5 GHz;
- associazione WPA2-PSK/CCMP;
- lease DHCP, route, DNS e ping Internet;
- download HTTP verificato;
- cleanup con moduli, processi, route e credenziali a zero; `tainted=0`.

La richiesta fallita di `wl1271-nvs.bin` non blocca il percorso WL18xx: il driver usa `wl18xx-conf.bin`, legge il MAC hardware e avvia correttamente il firmware.

## Artefatto ram7

Directory locale: `firmware/ram-test-6.18/artifacts-ram7-wifi-final/`.

| File | Byte | SHA-256 | CRC32 U-Boot |
| --- | ---: | --- | --- |
| `zImage` | 3.518.808 | `01d157b5f6b08d7871592fd0ca87ada37b0a1cfe49fb4b35805a09159cece0ce` | `eda91637` |
| `initramfs.cpio.gz` | 4.256.803 | `7b5b29bf70aba7e615329bba155cfb926aa22ce8c4d159287cfcd31de7df873b` | `54893735` |
| `board.dtb` | 33.762 | `353208b9c0914f4db6e90c26d8417487a46c39de40318068693a4373f387b82d` | `fbbad7e4` |
| `kernel.config` | 69.564 | `51c542a6cb86161f3069f8b313fd1176ac7cc70fc81372a70885455e5d954764` | non richiesto |

Comando verificato:

```text
bootz 0x12000000 0x12c00000:0x40f423 0x18000000
```

## Configurazione necessaria

- DT: USDHC1 non rimovibile a 25 MHz e `WLAN_EN` GPIO2_IO20 tramite `mmc-pwrseq-simple`;
- IRQ level-high GPIO6_IO11; l'OE attivo basso di U47 appartiene al banco di
  traslatori pilotato dal segnale SoM separato `TRASLATOR BT_3V3`, non da
  GPIO6_IO31;
- moduli `wlcore`, `wl18xx`, `wlcore_sdio`; `CONFIG_PACKET=y`;
- `wl18xx-fw-4.bin` versione `8.9.1.0.3` e `wl18xx-conf.bin` per WL1837;
- `wpa_supplicant`, `wpa_cli` e DHCP nell'initramfs.

## Procedura breve

1. `/usr/bin/wifi-probe.sh enumerate`
2. `/usr/bin/wifi-probe.sh driver`
3. facoltativo: `/usr/bin/wifi-probe.sh scan`
4. creare `/run/wpa.conf` con permessi `0600`, senza eco seriale;
5. `/usr/bin/wifi-probe.sh connect`
6. `/usr/bin/wifi-cleanup.sh`

Il successo end-to-end richiede `wpa_state=COMPLETED`, DHCP, route, ping e DNS. Le credenziali devono esistere soltanto in `/run` ed essere eliminate dal cleanup.

## Limiti fuori gate

- nessuna qualifica RF o throughput;
- rete enterprise non provata;
- `regulatory.db` non incluso: non ampliare i canali operativi senza aggiungerlo;
- un captive portal puo bloccare Internet pur lasciando valido il link locale.

## Integrazione UI U13

La [UI U13](application.md#media-rete-e-bluetooth) ha
verificato live ricerca e scorrimento delle reti, connessione WPA2 dal touch,
DHCP, route, DNS e cleanup. Dopo un POR l'app U13 e tornata in Home senza
autoconnettersi; credenziali e autoconnect dopo POR sono poi stati qualificati in U27. Password errata,
rete assente ed errore DNS alla connessione sono coperti dai test PC, non da
prove indotte sulla radio. La qualifica Linux RAM sopra resta distinta.

## Evidenze

- `firmware/evidence/serial/2026-09-18T15-34-00-wifi-bringup/`
- `firmware/evidence/serial/2026-09-18T15-34-00-wifi-bringup-reconnect/`
- `firmware/evidence/serial/2026-09-18T16-29-00-wifi-cleanup-check/`
- regressione ram10 in `firmware/evidence/serial/2026-09-22T-module3-ram10-resume/`
- strumenti in `tools/ram-test-6.18/wifi-network/`

## Candidata r6: leggibilita e ora automatica

Solo offline: SSID salvati UTF-8 ripristinati senza filtro ASCII; reti nascoste
oppure non decodificabili hanno etichetta esplicita e BSSID distinto, senza
connessione implicita. Nessun nome dedotto dal MAC. Il parser precedente
mostrava gia SSID: la segnalazione di alcune reti mostrate come MAC richiede
confronto live scan/UI, non e una causa dimostrata dal codice.
Con IP disponibile viene tentato NTP asincrono anche dalla Home; link e DNS
non sono prova di Internet. Retry e gate nel [documento UI](application.md#candidata-integrata-v1-per-la-nuova-radio).
Prima prova: rete dal nome noto/accentato, rete nascosta, reconnect dopo POR,
ora automatica e perdita/ripristino Internet. Nessuna nuova qualifica live.

## Progetto del bundle con sicurezza Wi-Fi estesa

Specifica di riferimento implementata nella candidata r7 descritta sotto.
Base funzionale: r6, conservando identita coerente UI/Camera/Microfono,
fix precedenti e NTP. R6 resta conservata; nessuna nuova qualifica live.
Obiettivo: coprire i comuni accessi domestici e aziendali sulle bande della
WL1837. Esclusi browser, login web e gestione captive portal. Una rete aperta
senza portale e invece nel perimetro. La scansione non consente di distinguere
con certezza una rete con portale da una senza: IP/DNS non attestano Internet.

### Copertura richiesta e limiti

| Tipo | Progetto di supporto | Condizione di accettazione |
| --- | --- | --- |
| WPA2-Personal AES/CCMP | Baseline obbligatoria; passphrase 8-63 ASCII e PSK esadecimale di 64 cifre | Nessuna regressione U13/U27; PSK raw provata separatamente |
| WPA/WPA2 misto e WPA-Personal | Negoziazione dei protocolli/cifrari annunciati; TKIP come compatibilita legacy esplicita | Prova AP WPA/TKIP e AP misto; non forzare TKIP su profili moderni |
| WPA3-Personal | SAE, PMF obbligatorio; password SAE distinta dalla PSK raw | SAE-only e PMF reali sulla WL1837, inclusi rekey e reconnect |
| WPA2/WPA3 transition | Preferire SAE quando disponibile; WPA2 consentito dalla policy del profilo misto | Mostrare il metodo negoziato; non dichiarare WPA3 una connessione PSK |
| Aperta | Nessuna password; connessione scelta dall'utente | Associazione e traffico su AP senza portale; niente autoconnect a reti mai salvate |
| Enhanced Open / OWE | Profilo senza password ma cifrato, distinto da aperta | OWE-only e transition; nessun fallback aperto silenzioso |
| WPA2-Enterprise | PEAP/MSCHAPv2, TTLS/PAP e TTLS/MSCHAPv2, EAP-TLS | Server RADIUS di prova, CA e nome server verificati; credenziali/certificati errati rifiutati |
| WPA3-Enterprise standard | Metodi EAP previsti sopra con PMF e requisiti del profilo | Qualifica distinta da WPA2-EAP e da SAE; capacita effettive da verificare |
| WEP 40/104 bit | Compatibilita legacy avanzata, Open System/Shared Key e indice chiave espliciti | Verificare build/driver e chiavi ASCII 5/13 byte o hex 10/26 cifre; mai fallback automatico |

WPA/WEP sono inclusi per compatibilita con impianti vecchi e devono essere
indicati come obsoleti. WPA1-Enterprise non e incluso e viene rifiutato. WPA3-Enterprise 192 bit/Suite-B, EAP-SIM/AKA, metodi
EAP proprietari, Passpoint/provisioning automatico, WPS e DPP non sono impegni
di questa release. WPS/DPP sono anche flussi di provisioning, non alternative
alla sicurezza del collegamento. Reti solo 6 GHz non sono raggiungibili con
la WL1837; una promessa di connessione a qualsiasi Wi-Fi sarebbe impropria.
SSID nascosto: aggiunta manuale con sicurezza esplicita; non e una sicurezza
ulteriore. Nessuna estensione dei canali/regione implicita.

### Vincoli osservati nei sorgenti r6, prima dell'estensione

R6 aveva profili WPA2-PSK/RSN/CCMP, un solo flag `supported` e nessun
profilo EAP/certificati. R7 estende parser, persistenza, supplicant e
packager: il solo aggiornamento UI non aggiunge lo stack mancante.
Versione firmware o PMF compilato non provano WPA3/OWE end-to-end.
Le capacita implementate e i gate correnti sono nella sezione r7 sotto.

### Requisiti dell'implementazione

1. **Capacita e build.** Inventariare versione/hash e `get_capability` del
   supplicant reale, AKM/cifrari del driver e PMF. Preparare un builder Wi-Fi
   dedicato alla nuova candidata, lasciando congelato il builder RAM validato.
   Abilitare SAE/OWE ed EAP selezionati, con backend TLS mantenuto e verificato
   (proposta: OpenSSL); fissare versione, hash, dipendenze e licenze. Valutare
   gli aggiornamenti di sicurezza prima di fissare la versione finale.
   Non sostituire le librerie condivise LTE senza verifica ABI/regressione.
2. **Modello e scansione.** Separare capacita annunciate, capacita locali,
   policy salvata e metodo negoziato. Parser strutturato dei flag, tollerante
   all'ordine ma conservativo verso valori sconosciuti. Non fondere BSS con
   stesso SSID ma sicurezza incompatibile. Consentire SSID manuale nascosto;
   conservare identita SSID in byte/hex e nome leggibile separato.
3. **UI e connessione.** Rilevamento automatico per reti visibili; nessun
   campo password per Open/OWE, password per Personal, form dedicato per EAP.
   EAP richiede metodo, identita, eventuale identita anonima, autenticazione
   interna, CA e dominio del server; TLS aggiunge certificato client e chiave.
   Errori distinti per metodo indisponibile, autenticazione, certificato/ora,
   DHCP e DNS; stato reale PSK/SAE/EAP/OWE. Conservare annullamento, ownership,
   cleanup e mutua esclusione LTE. I segreti non passano per shell o log.
4. **Certificati e ora.** Importazione iniziale da PC via seriale in archivio
   privato p10, con transazione e verifica; nessun percorso arbitrario fornito
   al supplicant. Validare formati, dimensioni, catena e corrispondenza
   chiave/certificato. CA e nome del server obbligatori: niente opzione
   "non verificare". Se RTC non attendibile, chiedere regolazione dell'ora
   prima di EAP-TLS/PEAP/TTLS: NTP raggiungibile solo dopo EAP non risolve
   il primo accesso. Certificati scaduti devono essere rifiutati.
5. **Profili persistenti.** Schema versionato con tipo di sicurezza, policy
   minima, segreti specifici e riferimenti ai certificati; validazione per
   metodo, evitando di riusare i limiti WPA2 per SAE/EAP. Importare U27 come
   WPA2-PSK/CCMP senza allargarne la policy. Nuovo file separato, commit
   atomico/sync/RO; vecchio file leggibile dalla release di rollback.
   Dopo la migrazione il nuovo schema e autorevole: nessuna reimportazione
   automatica che resusciti reti dimenticate. Dimentica deve rimuovere anche
   l'eventuale copia legacy e certificati non piu referenziati; nuove reti
   avanzate non saranno disponibili alla vecchia app. Testare interruzioni
   fra i commit dei due formati. File 0600, directory 0700, temporanei in
   `/run`; non presentare questi permessi come cifratura della eMMC.
6. **Packaging.** Estendere il packager con input Wi-Fi esplicito e verificato,
   includendo supplicant/cli, TLS e importatore/profili. Manifesto di capacita
   e confronto completo degli entry rispetto a r6; kernel/DTB/firmware radio
   inizialmente invariati. Conservare r6 e v15, controlli CID/UUID dei tre
   programmi e recupero seriale. Nuovo ID solo alla costruzione effettiva;
   nessun bundle dichiarato pronto da questo progetto.

### Sequenza di verifica e rilascio

Prima implementare modello/parser/configurazione e migrazione; poi UI,
supplicant e packaging. Test offline con AP/RADIUS simulati o `mac80211_hwsim`
verificano il protocollo software, non qualificano WL1837.

- Parser: flag riordinati, reti miste, PMF, sconosciuti, stesso SSID con
  sicurezze diverse, nomi UTF-8/nascosti e input malformati.
- Configurazione: limiti e quoting di ogni credenziale, nessuna injection,
  PSK raw separata da SAE, niente downgrade implicito o CA omessa.
- Persistenza: importazione U27, POR simulato, file corrotto, interruzione,
  Dimentica, certificati condivisi, rollback e ritorno alla nuova release.
- Integrazione offline: autenticazione positiva/negativa per ciascun metodo,
  CA/dominio errati, certificati scaduti, ora non valida, cancellazione e
  timeout; tutti i test host esistenti e build ARM/identita/manifesti.

**Primo test discriminante live:** boot RAM della candidata Wi-Fi con seriale
attiva e eMMC non montata; controllare capacita e connettere prima WPA2-CCMP,
poi un AP controllato WPA3-SAE-only con PMF obbligatorio. Rilevare AKM/cifrario
negoziati, DHCP e traffico, rekey, disconnessione e cleanup `tainted=0`.
Se fallisce, distinguere build supplicant, driver e firmware prima di
considerare modifiche a kernel/firmware. Nessuna modifica hardware implicita.

Proseguire con ogni riga della matrice: almeno tre cicli connect/disconnect,
password errata, AP perso/ritrovato, rinnovo chiavi e cleanup. Collaudare OWE
senza ricaduta Open ed EAP contro RADIUS con certificati validi/invalidi.
Solo dopo, staging persistente p10 e boot temporaneo secondo la procedura UI:
profili dopo POR, rollback, spazio disponibile, arresto sicuro e regressioni
Web HTTPS/NTP, Bluetooth simultaneo, LTE, FM e fix Camera/Microfono p4.
Una modalita non provata resta non qualificata anche se inclusa nel bundle.

Fonti esterne: [funzioni e metodi del supplicant](https://w1.fi/wpa_supplicant/),
[WL1837 e bande hardware](https://www.ti.com/product/WL1837MOD),
[revisioni firmware TI](https://git.ti.com/cgit/wilink8-wlan/wl18xx_fw/log/).
Descrivono componenti e possibilita, non una prova sulla nostra unita.

## Candidata r7 costruita offline

Il [browser r8](application.md#r8-browser-confezionato-offline) usa una
connessione gia disponibile e conserva questa pipeline Wi-Fi. Non aggiunge
captive portal, login Wi-Fi o nuovi metodi di autenticazione. Le sue CA HTTPS
sono distinte dai certificati Enterprise importati dal supplicant; il nuovo
kernel deve ancora superare la regressione Wi-Fi sulla radio.

Bundle `p4-f18f3d3cd80c5b95`, in
`firmware/ui-prototype/v1-wifi-r7/`. Non installato. R6 conservata in
`v1-names-time-r6-ready/`; il rollback generato resta verso la v15 installata.
`wifi-capabilities.json` distingue configurazione inclusa e qualifica live.

Implementati parser di sicurezza, configurazioni per le modalita della
matrice, form Enterprise/WEP/reti nascoste, stato AKM negoziato, controllo
runtime dei nuovi metodi e importatore certificati. WPA2/WPA3 transition
consente PSK per policy; SAE-only e OWE non ricadono in rete aperta. Formato
PSK raw di 64 cifre separato dalla password SAE. Sono gestiti anche
PSK/EAP-SHA256 e cifrari misti CCMP/TKIP; metodi sconosciuti restano esclusi.

`wpa_supplicant`/`wpa_cli` 2.12 e OpenSSL 3.5.8 sono statici; nessuna
sostituzione delle librerie LTE. La 2.12 include i fix upstream
[SAE H2E](https://w1.fi/security/2026-3/unexpected-sae-commit-message-contents-terminating-wpa_suppliant.txt)
e [contesto PMKSA](https://w1.fi/security/2026-2/missing-network-context-validation-for-pmksa-caching.txt).
Il builder RAM qualificato e invariato. Il confronto completo dell'initramfs
con r6 ammette solo UI, boot path, supplicant/cli, importatore e metadati/licenze
Wi-Fi: Camera, Microfono, kernel, DTB, firmware WL1837 e librerie coincidono.

`wifi.v2` e autorevole dopo il primo commit; U27 e importato solo quando v2
non esiste. Un file corrotto non provoca fallback v1. Nuove reti/password r7
non sono visibili alla vecchia app; Dimentica aggiorna prima la copia v1 e
poi v2. Non viene mai salvato il nuovo profilo se l'annullamento e gia
osservato prima del commit. DNS assente non impedisce di salvare una rete
locale con IP. Limite otto profili; formati e permessi privati verificati.

Certificati: preparazione PC con `app/components/wifi/prepare-certificates.py`,
trasferimento seriale privato e importazione su p10 tramite
`radio4g-wifi-certificates`. CA e dominio server obbligatori; EAP-TLS usa
certificato client e chiave PEM non cifrata. Archivio 0700/0600, senza
promessa di cifratura a riposo. ID immutabili, rinnovo tramite nuovo ID.
La radio verifica anche RTC/Linux concordi e stato RTC prima di EAP;
se fallisce, regolare Data e ora senza dipendere dal futuro accesso NTP.
Dimentica conserva i certificati condivisi. Un POR durante la rimozione
puo lasciare certificati orfani: il profilo non ricompare, ma la cancellazione
fisica delle chiavi va ricontrollata. Nessuna qualifica di fault eMMC live.

La revisione della pipeline ha corretto la classificazione WPA1-EAP (mai
rete aperta), il decode SSID parziale, il checksum dei metadati v2 e i campi
non terminati nei profili. PSK derivata con PBKDF2-HMAC-SHA1 della libreria
mbedTLS gia inclusa; stringhe con virgolette/backslash serializzate in hex
per preservare i byte nel parser supplicant. Verificati vettore PSK e
rilettura dell'identita Enterprise con caratteri speciali. Cambio sicurezza
nel form azzera TKIP; importazione certificati subordinata al checksum.

Verifiche completate:

- build host e ARM; 52/52 CTest, inclusi migrazione/rollback/corruzione,
  parser/configurazioni e worker con metodo indisponibile, SAE e Open simulati;
- schermate Enterprise, WEP e rete nascosta esercitate nel simulatore e
  ispezionate a 1024x600; 129 sorgenti verificati nei profili editor host/ARM;
- 14 configurazioni accettate dal supplicant ARM via QEMU, driver `none`
  in namespace di rete isolato; EAP TLS/PEAP/TTLS/MSCHAPv2 presenti;
- importatore ARM: certificato valido accettato, scaduto/chiave errata/CA
  malformata/symlink rifiutati. Nessuna credenziale reale nei fixture;
- seconda confezione byte-identica, SHA-256, identita/API ARM dei tre
  programmi, runtime PPP e sintassi shell target verificati; 4/4 test staging.

Log locali `firmware/ui-prototype/v1-r7-*.log`, rapporti
`v1-r7-verification/wifi-runtime.json` e
`v1-r7-release-verification/verification.json`. I test del supplicant verificano
parser/control socket/crypto, **non handshake con AP/RADIUS**, RF o driver
WL1837. Le capacita del driver `none` non sono quelle della radio. Confidenza
alta sull'integrazione offline; compatibilita end-to-end da provare.
Primo test live resta WPA2-CCMP seguito da SAE-only/PMF in RAM, poi matrice
completa e persistenza/POR/regressioni secondo la sequenza sopra.

## Percorso di regressione

Ripartire da ram7/WPA2-PSK-CCMP: SDIO/firmware, scan, associazione,
lease/route, DNS e HTTP in quest'ordine. Distinguere link radio, IP, DNS e
ora attendibile per HTTPS. Non passare ai metodi estesi r7 per mascherare
un guasto della baseline WPA2. Conservare segreti fuori dalla cattura e
ripetere cleanup processi/route/credenziali e regressione audio.
