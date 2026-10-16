# Wi-Fi e rete validati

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

La [UI U13](prototype_ui.md#media-rete-e-bluetooth) ha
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
non sono prova di Internet. Retry e gate nel [documento UI](prototype_ui.md#candidata-integrata-v1-per-la-nuova-radio).
Prima prova: rete dal nome noto/accentato, rete nascosta, reconnect dopo POR,
ora automatica e perdita/ripristino Internet. Nessuna nuova qualifica live.
