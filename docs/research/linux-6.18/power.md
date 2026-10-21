# Alimentazione, standby e arresto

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
