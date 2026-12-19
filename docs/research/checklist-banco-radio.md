# RadioNovelli · Checklist con multimetro

## Essenziali · Preparazione, DAB e backlight

Data __________  Tecnico __________________  Unità/seriale __________________  
Revisione PCB __________  Multimetro __________________  Risoluzione mV DC __________  
Batteria e tensione nominale __________________  Alimentatore __________________  
Cavi/accessori collegati __________________  Luogo della prova __________________

**Ordine di banco.** Individuare i punti a radio disalimentata, poi fare DAB e backlight nella stessa accensione. Completare arresto e batteria insieme nella scheda successiva. Le sigle e i numeri di foglio si riferiscono allo [schema RN_BOARD rev. 04_00_04](../../hardware/10.%20Board/10.4%20rn_board.pdf).

- [ ] **Prese del tester.** Inserire il cavo nero in **COM**, il rosso in **V/Ω**. Lasciarli in queste prese per tutta la checklist. Per le tensioni selezionare **V⎓** (continua), portata automatica o 60/200 V manuale per i circuiti fino a 24 V. Per R19 usare **mV⎓**.
- [ ] **Massa per il puntale nero.** Con alimentatore, batteria e cavi esterni scollegati, verificare in V⎓ che le rail da toccare siano scariche. Solo allora selezionare continuità (cicalino), nero su **J2 pin 1**, rosso su una piazzola GND accessibile. Confermare continuità stabile e fissare lì il nero. Massa scelta __________. **Tornare su V⎓ prima di alimentare.**
- [ ] Verificare verso del pin 1 e serigrafie. Fotografare J55 __________ e J63 __________ (aperto/chiuso/assente), R381 __________ e R57 __________ (montata/assente). Lasciarli come trovati. Preferire piazzole raggiungibili con puntali isolati. Segnare «N/M» se il contatto è inaccessibile.

### DAB · Le alimentazioni arrivano al modulo durante la ricerca? (foglio 24)

- [ ] Verificare innesto antenna su **CON2 FM/Band III**. Estendere l’antenna. Se disponibile, provare una radio DAB accanto alla Novelli, nella stessa posizione. Servizio ricevuto __________. Sulla Novelli provare FM, avviare la scansione concordata, poi Stop. Evitare ClearDB.
- [ ] **V⎓ · nero su GND**. Durante gli stati indicati appoggiare il rosso sui tre punti, uno per volta. Scrivere i volt. Se la scansione termina prima di una lettura, segnare N/M.

| Rosso sul punto indicato | FM udibile | Ricerca DAB | Dopo Stop |
|---|---|---|---|
| L87 lato modulo · alimentazione 3,3 V RTC DAB | | | |
| Q74 drain · alimentazione 3,3 V DAB | | | |
| C414 lato collegato a U70 pin 5 · uscita 1,2 V | | | |

Servizi trovati ______  FM udibile dopo un nuovo avvio FM __________.

### Backlight · A luminosità zero arriva il comando al driver LED? (foglio 15)

- [ ] **V⎓ · nero su GND, rosso su R656 lato U69 pin 4 (PWMD)**. Tenere ferma la luce ambiente. Leggere i volt e osservare il bordo del pannello in ciascuno stato. Per standby usare Power breve.

| Osservazione | Massimo | Zero | Standby | Risveglio |
|---|---|---|---|---|
| Tensione PWMD (V DC, media del PWM) | | | | |
| Luce al bordo (spenta / debole / accesa) | | | | |

## Essenziali · Arresto fisico e batteria

**Obiettivo.** Misurare insieme l’effetto dell’arresto sulle alimentazioni e la corrente che continua a passare dalla batteria. La radio ha già completato gli smontaggi e raggiunto `System halted`. Lo schermo spento da solo non conferma l’halt. [Prova di arresto](linux-6.18/power.md)

- [ ] **Primo giro, alimentatore + batteria.** In Home silenziosa compilare la prima colonna, incluse le righe batteria. Scegliere **Arresta** dal pannello. Attendere la fine della procedura, quindi ripetere le stesse letture. Conferma dell’halt (es. ultimo messaggio seriale) __________. Se manca, annotare «halt non verificato». Intervallo delle letture dopo l’arresto __________ s.
- [ ] **Secondo giro, sola batteria.** Preparare la configurazione a radio arrestata. Avviare normalmente e ripetere Home → Arresta → misure. Conferma dell’halt __________. Intervallo delle letture __________ s.
- [ ] **Righe in V:** selettore V⎓, nero sulla massa verificata, rosso sul punto indicato. Per la tensione al connettore batteria usare direttamente J2: nero pin 1, rosso pin 2. Il pin 3 è la sonda di temperatura.
- [ ] **Riga R19:** selettore mV⎓, **togliere il nero dalla massa**. Metterlo su R19 lato **SENSE−** (verso J2 pin 2), rosso sull’altro capo di R19, **SENSE+** (verso R18). Misurare direttamente sulle due estremità dello shunt e scrivere il segno. Per la misura successiva in volt, riportare il nero a massa e il selettore su V⎓.

| Punto e unità | Rete + batt. Home | Rete + batt. arresto | Solo batt. Home | Solo batt. arresto |
|---|---|---|---|---|
| Q14 source · V_SYSTEM_IN (V, f. 3) | | | | |
| Q14 drain · V_SYSTEM_OUT (V, f. 3) | | | | |
| C29 positivo · rail 24 V (V, f. 4) | | | | |
| R71 lato uscita 5V (V, f. 5) | | | | |
| R80 lato uscita 3V3 (V, f. 5) | | | | |
| J2 pin 2 rispetto al pin 1 (V, f. 2) | | | | |
| R19 tra SENSE+ e SENSE− (mV, f. 2) | | | | |
| Corrente batteria ricavata (mA) | | | | |
| Corrente letta sull’alimentatore DC (mA), se disponibile | | | — | — |

- [ ] **Calcolo batteria.** Confermare R19 da **0,010 Ω** tramite marcatura o distinta della scheda: riferimento __________. Con quel valore moltiplicare i mV per 100 per ottenere i mA. Esempio: −2,0 mV = −200 mA (scarica), +2,0 mV = +200 mA (carica). Se il valore di R19 è incerto, conservare solo i mV. Per cadute indistinguibili dallo zero annotare risoluzione e limite misurabile __________.
- [ ] Leggere l’assorbimento esterno dal display dell’alimentatore o da uno strumento DC già in linea. Metodo/risoluzione __________. Con batteria collegata la lettura comprende anche l’eventuale ricarica. **Mai appoggiare i puntali in portata A/mA ai poli della batteria o dell’alimentatore.**

**Riscontro prima di lasciare il banco:** prima rail ancora alimentata dopo Q14 __________; corrente batteria dopo halt __________; rail DAB anomala __________; PWMD e luce residua a zero __________.

## Secondarie · Solo se resta tempo

Scegliere il blocco in base all’anomalia osservata. Per tutte le righe in volt usare **V⎓, nero sulla massa verificata** salvo indicazione diversa. Scrivere il valore anche se inatteso.

### Se dopo l’arresto V_SYSTEM_OUT resta presente (fogli 3 e 7)

- [ ] Con la sorgente che ha riprodotto il problema __________, confrontare Home e arresto. Misurare i due lati di R381 anche se la resistenza è assente, sulle rispettive piazzole accessibili.

| Puntale rosso · V DC | Home | Dopo arresto |
|---|---|---|
| R381 lato CPU · comando #KILL_POWER | | |
| R381 lato U4 · ingresso KILL (U4 pin 9, LTC2955IDDB-2) | | |
| U4 pin 3 · uscita EN | | |

- [ ] Se una rail scende lentamente, ripetere sullo stesso punto __________: a ____ s, ____ V; a ____ s, ____ V. Se Q14 interrompe ma una rail a valle rimane stabile, registrare eventuali cavi alimentati __________. Un impulso breve di KILL richiede l’oscilloscopio.

### Se la scansione DAB restituisce zero servizi (foglio 24)

- [ ] **V⎓, nero a massa**, rosso sui pin indicati. Confrontare i livelli stabili. Per stabilire ordine e durata di POWER_ON, RESET o traffico UART serve l’oscilloscopio.

| Rosso sul connettore J59 | Home | FM | Ricerca DAB | Stop |
|---|---|---|---|---|
| Pin 6 · PWR15_EN, comando a Q74 | | | | |
| Pin 7 · POWER_ON, attivo basso | | | | |
| Pin 11 · RESET, attivo basso | | | | |

- [ ] Se manca 3,3 V RTC, confrontare ingresso Q66 e uscita L87. Se manca 3,3 V DAB, confrontare source e drain di Q74. Se manca solo 1,2 V, confrontare U70 pin 1 e pin 5. Nero a massa, rosso sui due punti in sequenza: punto A __________ ____ V; punto B __________ ____ V. Con rail presenti e riferimento DAB udibile, approfondire antenna e ricezione RF. [Prove DAB](linux-6.18/dab.md)

### Se a zero il pannello emette ancora luce (fogli 14 e 15)

- [ ] Display montato J38/J13 __________. Verificare la popolazione di R656, Q51, R579 e R643 __________. Ripetere massimo e zero. Per l’ultima riga spostare entrambi i puntali.

| Impostazione V⎓ e puntali | Massimo | Zero |
|---|---|---|
| Nero GND, rosso R656 lato PWM1 (ingresso) | | |
| Nero GND, rosso R656 lato U69 pin 4 (PWMD) | | |
| Nero GND, rosso R674 lato pannello (ANODE) | | |
| Nero L86 lato pannello (CATHODE), rosso ANODE su R674 | | |

- [ ] Confrontare PWM1 e PWMD con la luce osservata. L’anodo può rimanere a 24 V anche a LED spenti. Per distinguere zero stabile da impulsi stretti a 20 kHz, osservare i due lati di R656 con oscilloscopio. [Prova backlight](linux-6.18/backlight.md)

### Se la lettura batteria è dubbia (foglio 2)

- [ ] In Home a batteria, **V⎓**: sul connettore accessibile del pacco, nero al negativo e rosso al positivo ____ V. Subito dopo, nero J2 pin 1 e rosso J2 pin 2 ____ V. Tenere invariato il carico. Lasciare chiusi pacco e protezioni.
- [ ] Se disponibile, leggere il gauge LTC2944 insieme alle misure di J2 e R19. Stato __________ ora __________ raw V/I __________ J2 ____ V, R19 ____ mV. Se la caduta dopo halt è inferiore alla risoluzione, annotare quale strumento più sensibile occorre __________. [Prova batteria](linux-6.18/battery.md)
