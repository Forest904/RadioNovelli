# Alimentazione, standby e arresto

## Preparazione L01 offline del 6 novembre 2026

Il contratto `core/system_contract.*` distingue dimming, standby, suspend,
halt e poweroff. La policy batteria richiede calibrazione identificata,
campione valido/fresco, soglie esplicite e permanenza; dati assenti o stale
azzerano l'attesa. L'intento usa `app_runtime_control(INPUT_POWER_LONG)`
e il percorso supervisionato esistente. Nessuna soglia reale o monitor
batteria automatico attivato. Poweroff e suspend restano non qualificati.


## Stato corrente e prove di shutdown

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
profondo o consumo minimo. [Backlight](backlight.md) a zero resta acceso.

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

## Fonti

`tools/prototype-ui/platform/shutdown_runner.*`, [contratti R03](application.md#r03-coordinamento-e-ui-chiusa-solo-offline),
[prove U23/U24](application.md#display-standby-ora-e-arresto), catture `u23-*`,
`u24-*` e scroll7 in `firmware/evidence/serial/`. Per rails condivise e ordine
di cleanup usare i documenti [audio](audio.md), [Camera](camera.md),
[storage](storage.md) e [LTE](cellular.md), senza riutilizzare un GPIO gia posseduto.
