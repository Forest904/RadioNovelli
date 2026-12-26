# Alimentazione, standby e arresto

Halt e smontaggio osservati. Misurare corrente residua e verificare cicli di spegnimento e risveglio.

## Preparazione L01 offline del 6 novembre 2026

Il contratto `core/system_contract.*` distingue dimming, standby, suspend,
halt e poweroff. La policy batteria richiede calibrazione identificata,
campione valido/fresco, soglie esplicite e permanenza; dati assenti o stale
azzerano l'attesa. L'intento usa `app_runtime_control(INPUT_POWER_LONG)`
e il percorso supervisionato esistente. Nessuna soglia reale o monitor
batteria automatico attivato. Poweroff e suspend restano non qualificati.


## Stato corrente e prove di shutdown

Al banco il 7 dicembre 2026, con alimentazione via cavo, tutte e tre le
linee misurate erano ancora alimentate dopo l’arresto dal pannello.

| Punto (lato TOP) | Radio accesa | Dopo arresto |
|---|---:|---:|
| C29, terminale positivo (linea 24 V) | 23,62 V | 23,62 V |
| R71, uscita 5 V | 5 V | 5 V |
| R80, uscita 3,3 V | 3,28 V | 3,3 V |

Per le tre letture sul TOP non sono annotati stato della batteria e intervallo
dall’arresto. Nella misura successiva sul BOT, dopo arresto con alimentatore
e batteria collegati, source e drain di Q14 misuravano entrambi 24,2 V
rispetto a massa. Il gate misurava 24,0 V rispetto alla stessa massa. Dalle letture separate
si ricava VGS ≈ −0,2 V, coerente con Q14 comandato spento (foglio 3).
La tensione sul drain resta presente. La via che la sostiene e la corrente
attraverso Q14 restano da determinare. Dopo aver scollegato il solo alimentatore,
con batteria collegata, il source misurava 14,2 V, il gate 0 V e il drain
14,3 V rispetto a massa. VGS ≈ −14,2 V indica Q14 comandato acceso.
Nello stesso stato, il capo di R55 opposto al gate di Q14 misurava 0 V
rispetto a massa. Il nodo è comune a EN di U4 (pin 3) e al drain di Q15.
Il gate di Q15 misurava 0 V rispetto a massa. Con il source a massa da
schema, la lettura è coerente con Q15 comandato spento.
Al distacco del cavo, con la batteria ancora collegata, non è stato osservato alcun riavvio.
Circa 10 minuti dopo il distacco, R19 misurava −2 mV, equivalenti a circa
200 mA di scarica con lo shunt nominale da 10 mΩ. [Misura batteria](battery.md).
Questa sequenza è distinta da un arresto avviato già a sola batteria.

Il 6 dicembre, dopo l'OTA di `openssl-pthread-2`, l'arresto dal pannello
ha confermato cleanup audio, controlli e Bluetooth, GPIO sicuri,
`U24_STORAGE_UNMOUNTED` e `System halted` con `tainted=0`. Il POR successivo
ha avviato la stessa app con p4/p10 RO. Il messaggio kernel continua a essere
`Power off not available: System halted instead`: poweroff elettrico non
qualificato. [Cattura e versione](application.md#ota-app-only-openssl-pthread-2-installazione-e-por).

Sul boot temporaneo L01-L04 del 21 novembre 2026, Power breve ha portato
`brightness` e `actual_brightness` da 10 a 0; l'utente vedeva ancora il
display attenuato ma acceso. Il wake ha riportato entrambi a 10, con Home
leggibile e silenziosa. Standby/wake applicativo riuscito, spegnimento fisico
del backlight non qualificato. `tainted=0` dopo la prova.
Power lungo dopo FM, Microfono, Browser, CD e DAB ha confermato cleanup UI,
GPIO, p4 unmounted, sync e p10 unmounted prima di `System halted`.
L'utente ha visto schermo e luci spente, ma il kernel ha riportato
`Power off not available: System halted instead`: nessuna prova di rail
spente o consumo minimo.

Il candidato temporaneo del 4 novembre ha verificato shutdown con reconnect
Bluetooth pendente e writer Microfono attivo: commit/sync, rilascio e reaping
prima degli umount, dati riletti dopo POR. DAB Searching ha verificato
Stop/cleanup prima dello storage, senza qualificare ricezione. DAB ora sospesa.
Camera con acquisizione pendente resta un caso distinto. Il boot R07 salvato
conserva il vecchio helper reconnect: attende la sua fine naturale prima di
smontare p10. Nessun force/lazy umount. [Prove e hash](application.md#collaudo-live-del-4-novembre-2026-candidato-p4-6588a40f203526c6).

<a id="collaudo-del-3-novembre-e-prossimo-contratto"></a>
<a id="app-cd-buffer-live-30-ottobre-2026"></a>
<a id="live-correttivo-del-30-ottobre-2026"></a>
**Prove precedenti conservate:** il 3 novembre, dopo CD/Browser/Camera/DAB,
cleanup, GPIO sicuri, sync, p4/p10 smontate, `tainted=0` e `System halted`;
nessun writer pendente in quella prova. Il 30 ottobre, app `62d79ae7...`,
stop da Home RC0 e Arresta durante FM udibile: `UI_SHUTDOWN_TOTAL confirmed=1`,
`U24_SHUTDOWN UI cleanup and GPIO confirmed`,
`UI_SHUTDOWN_REQUEST cleanup=confirmed`, `RADIO4G_MEDIA_P4_UNMOUNTED`,
`U24_SYNC_COMPLETE`, `U24_STORAGE_UNMOUNTED`, quindi halt. Runtime Browser
assente in quel boot. Nel precedente rollback dopo FAIL CD erano stati
verificati anche `radio4g-app.clean`, `UI_AUDIO_CLEANUP release_confirmed=1`,
assenza figli e `BROWSER_RUNTIME_RELEASE confirmed=1` con backing loop assente.
POR sul boot R07 salvato, senza `saveenv`. Queste prove non qualificavano
writer/operazioni pendenti o poweroff elettrico.
[Collaudi per candidato](application.md#app-cd-buffer-live-30-ottobre-2026).

## Correttivo teardown R07, offline

Difetto dimostrato live: squashfs Browser globale tratteneva il backing file
su p10 dopo uscita dei figli. Il gestore porta cwd a `/`, ferma app/Camera e
runtime Browser, poi sync/smontaggio p4/p10. Verifica idle, umount ordinario
e assenza backing loop prima della ricevuta; busy o timeout non provano
rilascio. Il successore ripristina il controllo Browser idle perso dal gestore
correttivo. Console esterna in `/data` e un errore di prova: usare `/tmp`.
PASS offline: 15 test gestore, fault busy/umount/loop residuo e squashfs
reale in namespace WSL; live nei perimetri sopra. Il fix richiede initramfs,
non sola app. [Bundle](application.md#bundle-correttivo-successivo-al-live-del-29-ottobre-solo-offline).

## Percorso qualificato

Pulsante KEY_POWER -> input app -> stop servizi/audio -> sync -> smontaggio
-> halt. U24 ha verificato pressione lunga durante FM; scroll7 termina con
audio sicuro, p4/p10 smontate e `tainted=0`. Il kernel non dimostra poweroff
elettrico. Un POR ha fallito l'inizializzazione PMIC, il successivo e riuscito;
causa e ripetibilita non determinate.

U23: timeout conserva FM; primo touch consumato per wake. Standby ferma
T4B/audio/amplificatore, wake in Home senza autoplay. Non equivale a suspend
profondo o consumo minimo. Il minimo manuale 0/4 resta appena visibile come previsto. In standby è richiesto lo spegnimento completo della retroilluminazione, ma al banco resta luce residua. [Misure su R656](backlight.md).

## Diagnosi e lavoro aperto

La revisione app-only Prototype 1 del 28 ottobre espone su stderr
`UI_SHUTDOWN_PROGRESS`: risultato delle fasi appena concluse e fase pendente
ogni 5 s. I budget massimi di fault restano conservativi, non obiettivi di
tempo sano. La mancata creazione dello scanner ora conserva il rilascio del
tuner; Stop annulla anche refresh accodati. Test di worker/lease trattenuti
non autorizzano un marker di successo. [Matrice e sequenza per sorgente](application.md#candidato-app-only-prototype-1-del-28-ottobre-solo-offline).
Restano da misurare tutti gli arresti target non coperti dalle prove FM/Home;
il gate offline non dimostra <=30 s, halt o spegnimento elettrico.

Individuata anche un'attesa spuria nel launcher: il lock trattenuto dopo
uscita fallita dell'app faceva attendere 360 s. Il gestore corretto rileva
la scomparsa/cambio dell'ELF e, dopo circa 2 s di margine per la ricevuta del
parent, restituisce errore senza rimuovere lock o dichiarare cleanup. Test
con processo reale terminato e ricevuta positiva ritardata: 13/13 gestore.
Nel candidato e uno strumento RAM per il collaudo; initramfs e launcher
installato non vengono sostituiti. Il comando installato conserva quel
difetto in caso di errore: usare il gestore RAM verificato nella sessione
autorizzata e registrare quale dei due comandi e stato usato.

Ripartire dal gate U24 durante FM prima di allargare a Web/CD/BT. Osservare
lease, processi, GPIO/mixer, sync e mount prima di considerare l'arresto riuscito.
R03 ha un runner ordinato offline: un errore non impedisce cleanup indipendente
ma impedisce conferma finale. Nessun timeout prova il rilascio di ioctl bloccati.
L01 richiede misure di consumi, spegnimento elettrico e wake ripetibile;
identificare meccanismo hardware/PMIC prima di scriverne registri. Schema SoM
incompleto: non inventare controllo di spegnimento.

## Analisi offline delle misure del 7 dicembre e interventi candidati

Il percorso applicativo installato termina con `poweroff -f` dopo cleanup,
sync e smontaggi (`app/packaging/persistent/app.sh`). Il kernel riferisce
`Power off not available: System halted instead`. Il comando software da solo
non produce il distacco elettrico osservabile. Sul foglio 3 U4 LTC2955 ha
l'ingresso KILL collegato a `#KILL_POWER` attraverso R381. Lo schema annota
che la completa operatività fu ottenuta rimuovendo R381. Questa annotazione
rende la popolazione reale di R381 decisiva: se il componente manca, il
segnale della CPU non raggiunge KILL lungo quel ramo. Non esiste una misura
della popolazione della scheda provata o del livello di KILL durante l'arresto.

A cavo collegato, Q14 ha source e drain a 24,2 V e gate a 24,0 V: la
piccola differenza source-gate è coerente con Q14 spento. La tensione sul
drain può essere sostenuta da un altro percorso, da definire con schema e
popolazione reali. Dopo il distacco del cavo, con la radio ancora arrestata,
source 14,2 V, gate 0 V e drain 14,3 V indicano Q14 acceso a batteria.
Q15 ha gate a 0 V ed è coerente con spento; il nodo EN di U4 è a 0 V.
Le letture statiche non mostrano un eventuale impulso KILL né permettono
di attribuire il mantenimento del gate basso a un componente specifico.

**Lavoro offline giustificato dalle misure:**

1. Tracciare su schema e netlist il percorso completo `#KILL_POWER` dalla CPU
   a R381/U4, la proprietà del pin, la polarità e gli stati previsti durante
   cleanup, halt e successiva accensione. Confrontare con DTB, pinctrl e
   percorso installato. Documentare una modifica software solo se il percorso
   fisico e la popolazione la rendono efficace.
2. Tracciare i possibili percorsi di alimentazione verso `V_SYSTEM_OUT` con
   alimentatore presente e verso il gate di Q14 a sola batteria. Considerare
   Q15, U4, caricatore, diodi e varianti R57/R381. Esporre come ipotesi ogni
   ramo che dipende dalla distinta o dalla scheda montata.
3. Preparare una sequenza di arresto candidata che intervenga su KILL soltanto
   **dopo** la conferma di cleanup e smontaggi, con polarità e temporizzazione
   tratte dal componente reale. Tenerla separata dal normale bundle app-only:
   pinctrl e meccanismo finale possono richiedere kernel/DT e integrazione
   persistente. Simulare offline successo, mancata conferma, timeout e
   riavvio a batteria prima di qualsiasi prova live.

Fino a conferma della popolazione e della proprietà del pin, non impostare
registri PMIC né assegnare un GPIO a KILL. Il valore di circa 200 mA è basato
su R19 nominale; la verifica dello shunt montato resta necessaria per
qualificare il consumo.

## Candidata di integrazione finale, solo offline

Il gestore `persistent/app.sh` ha un punto di estensione dopo la ricevuta
`U24_STORAGE_UNMOUNTED` e prima di `poweroff -f`. L'azione KILL è disabilitata
per impostazione predefinita. Richiede contemporaneamente il file volatile
`/run/radio4g-kill-power-enable` con contenuto esatto `armed-v1` e l'eseguibile
`/usr/bin/radio4g-kill-power`. Nessuno dei due è fornito da questa modifica.
In assenza della coppia, il gestore registra che il poweroff fisico resta
non qualificato e segue il percorso di halt esistente. Se un futuro helper
abilitato restituisce errore, il gestore registra l'errore e continua verso
l'halt. La richiesta non costituisce conferma del distacco delle rail.

La netlist RN_BOARD_04 collega J43-48 a R381-1; R381-2 appartiene alla net
di KILL di U4 (pin 9 del LTC2955IDDB-2 in DFN). Il pin 2 è PGD.
Il pulsante SW1 raggiunge PB (U4-5) tramite R67. L'uscita EN (U4-3)
è sulla rete di Q15-D e R55-2. Lo schema RN_BOARD rev. 04, fogli 3 e 7,
annota che la piena operatività fu ottenuta rimuovendo R381.
Il pad del SoM dietro J43-48 e la popolazione reale di R381 restano da
verificare. Nei dati GPIO e pinmux letti al banco non è emerso un segnale
KILL nominato.
Questa integrazione resta dunque un punto di inserimento, senza un attuatore
hardware pronto per la radio. L'abilitazione necessita di una candidata
separata con mappatura del pin, polarità, temporizzazione, ownership e prova
fisica della connessione.

## Arresto e ripartenza al banco del 9 dicembre 2026

Nella prova di recupero dopo il blocco Wayland, p4 e p10 sono state
smontate prima di `reboot -f`. Il kernel ha riportato
`Reboot failed -- System halted`. La pressione del pulsante senza
variare l'alimentazione non ha avviato U-Boot. Il successivo ciclo
completo di alimentazione ha avviato l'unità. In una prova separata
**Arresta** dal pannello ha confermato cleanup, sync e smontaggi con
`tainted=0`, poi il kernel ha raggiunto l'halt. KILL era disarmato.
In questa sessione non sono state ripetute le misure elettriche.
Cattura `serial-demo-GktojbIz/readable.log` nella build root locale.

## Fonti

`app/src/platform/workers/shutdown_runner.*`, [contratti R03](application.md#r03-coordinamento-e-ui-chiusa-solo-offline),
[prove U23/U24](application.md#display-standby-ora-e-arresto), catture `u23-*`,
`u24-*` e scroll7 in `firmware/evidence/serial/`. Per rails condivise e ordine
di cleanup usare i documenti [audio](audio.md), [Camera](camera.md),
[hub e supporti USB](usb.md) e [LTE](cellular.md), senza riutilizzare un GPIO gia posseduto.
