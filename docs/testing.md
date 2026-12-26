# Verifiche e criteri di rilascio

Usare Ubuntu 24.04 e `RADIONOVELLI_BUILD_ROOT` esterna. Scegliere le
prove in base alle aree toccate. Nelle evidenze precedenti R06 e R07 erano
le ultime milestone del refactoring. I nomi degli script restano compatibili.

| Quando | Verifica | Ingresso dalla radice e risultato |
|---|---|---|
| Modifica app | Contratti essenziali | `bash app/scripts/development/test-host-contracts.sh` e test host specifici per funzione |
| Confini e pacchetti | Struttura | `python3 app/verification/check-layout.py` e [controlli app](../app/README.md#comandi-principali) |
| Worker, Stop, storage | Robustezza, transizioni e risorse (R06) | `python3 app/verification/r06/verify.py "$OUT"` con nuova directory. Verificare errori, risposte tardive, fault dei writer, figli, thread, descrittori e misure nel report. |
| Candidata app | Verifica completa della release offline (R07) | `python3 app/verification/r07/verify.py "$OUT" --chromium "$CHROME" --app-version "$VERSION"` con output nuovo, Chromium host e versione esplicita. Controllare confini, host, robustezza, sanitizer supportati, ARM/QEMU, fault e doppia build. |
| Servizi | Compatibilità server | [Ambiente isolato](../server/README.md#avvio-locale), da server `python manage.py test radio`. Provare client installati, risposte vuote, errori e rete assente. |
| Integrazione | Banco radio autorizzato | Identificare unità, slot e artefatti, ripetere scenario del modulo, Stop e stato finale. Distinguere conferma utente, log e misura. |

Per i passaggi obbligatori un test saltato o mancante impedisce di dichiarare
il successo. Dichiarare i limiti degli strumenti, incluso TSan su WSL.
QEMU verifica codice ARM senza dimostrare ricezione RF, fluidità o durabilità.

## Qualifica di produzione

Sulla stessa combinazione di OS, app e runtime ripetere su più unità
avvio, uso prolungato, tutte le sorgenti e uscite, transizioni, standby,
rete degradata, server assente, supporti rimossi e spazio esaurito.
Misurare latenza, memoria, CPU, temperatura, consumi, scritture e risorse
residue dopo Stop. Fissare prima della beta soglie e durata motivate dalle
misure sul target. Conservare valori, limiti e regressioni per scenario.

Su banco dedicato e autorizzato verificare interruzioni durante download,
scrittura, commit, primo avvio e ripristino, rollback manuale app e recupero
automatico OS. Verificare dati integri, sync, ritorno RO e arresto sicuro.
Nessuna prova distruttiva è autorizzata dalla checklist.

Registrare prima nel modulo data, unità, build, condizioni, durata, esito
e prova successiva. Aggiornare solo le righe interessate della
[matrice](qualification.md) e il [registro](updates/releases.md) per le release.
Chiudere la 1.0 solo con copertura dei [requisiti](product.md) e decisioni
esplicite sugli impedimenti.
