# Alimentazione, standby e arresto

## Collaudo del 3 novembre e prossimo contratto

Shutdown UI dopo CD/Browser/Camera/DAB: cleanup, GPIO sicuri, `tainted=0`,
sync, p4/p10 smontate e `System halted`. Il kernel dichiara poweroff non
disponibile: nessuna qualifica elettrica. Writer/operazione pendente assenti.
Il successore ripristina anche il controllo Browser idle perso dal gestore
correttivo; busy impedisce shutdown prima dello storage. Test offline con
worker/lease trattenuti non autorizzano una ricevuta su timeout. Prova live:
registrazione Microfono ancora attiva, Camera preview, scan DAB Searching,
ciascuna con accettazione shutdown, esito commit/cancel, rilascio e successiva
integrita documentati. Browser montato deve essere rilasciato prima di p10.
[Piano e recupero](application.md#correttivo-browsermmc-del-3-novembre-2026-offline).

## App CD buffer live, 30 ottobre 2026

Sul boot temporaneo correttivo con nuova app `62d79ae7...`, stop app da
Home RC0 con `UI_SHUTDOWN_TOTAL confirmed=1`, figli UI assenti e p4/p10 RO.
Durante FM udibile confermata dall'utente, il comando **Arresta** della UI
ha prodotto `U24_SHUTDOWN UI cleanup and GPIO confirmed`,
`UI_SHUTDOWN_REQUEST cleanup=confirmed`, amplificatore/tuner/CD sicuri,
`tainted=0`, `RADIO4G_MEDIA_P4_UNMOUNTED`, `U24_SYNC_COMPLETE`,
`U24_STORAGE_UNMOUNTED` e infine kernel `System halted`. Il runtime Browser
non era montato in quel boot; writer attivo, DAB/Camera pendenti e
spegnimento elettrico restano **NON ESEGUITO**. POR successivo ha ripreso
il boot R07 salvato senza `saveenv`. [Dossier](application.md#app-cd-buffer-live-30-ottobre-2026).

## Live correttivo del 30 ottobre 2026

**PASS limitato** per app stop e halt del candidato dopo FAIL CD: ricevuta
`radio4g-app.clean`, `UI_AUDIO_CLEANUP release_confirmed=1`, nessun figlio UI,
`BROWSER_RUNTIME_RELEASE confirmed=1`, backing loop assente, sync, p4/p10
smontate, GPIO sicuri, `tainted=0` e kernel `reboot: System halted`.
Anche lo shutdown prima del boot temporaneo e riuscito; nessun `saveenv`.
UI shutdown, writer attivo, DAB/Camera pendenti e spegnimento elettrico
**NON ESEGUITO**. Console diagnostica in `/tmp`. Il rollback ha ripreso R07.

## Correttivo teardown R07, offline

Causa dimostrata live: squashfs Browser globale trattiene il backing file su
p10 dopo uscita dei figli. Il gestore ora porta cwd a `/`, richiede stop app
e Camera, ferma runtime Browser, poi sync/smontaggio p4/p10. Runtime verifica
idle, umount ordinario e assenza backing loop prima della ricevuta; nessun
lazy/force. PASS 15 test gestore, fault busy/umount/loop residuo e squashfs
reale in namespace WSL. Console esterna in `/data` resta un errore di prova:
cwd `/tmp` obbligatorio. Il fix richiede il nuovo initramfs, non app-only.
UI shutdown, app stop, halt, writer attivo e GPIO/taint target NON ESEGUITO
sul [bundle](application.md#bundle-correttivo-successivo-al-live-del-29-ottobre-solo-offline).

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
