# Radio4G

Il [bundle app-only di osservabilita FM/DAB](docs/research/linux-6.18/application.md#app-only-osservabilita-tuner-installata-e-provata)
`76f8c59d...` e installato sulla nuova radio. La scansione DAB live con
antenna estesa ha dato zero servizi; tracce scanner salvate senza drop,
FM udibile e Stop riusciti. Ricezione DAB e causa dello zero restano aperte.
Il candidato integrato L01-L04 e stato installato in uno slot separato e
avviato temporaneamente; il boot salvato R07 resta invariato. Il collaudo
ha trovato un FAIL nell'helper GPIO LTE del bundle, corretto nel sorgente e
provato solo in RAM. SIM dati non provata; il resto delle evidenze e nella
[matrice](docs/research/peripheral-status.md).

Aggiornamento app-only DAB `c5c717e2...`: gate completo R07/R06 PASS,
payload verificato e cattura COM8 aperta prima dell'accensione. Preflight
live R07, geometria e inventario dati concordi; app installata con previous
R07 conservata. Scansione DAB 0 servizi, Cancel durante Searching sicuro;
ritorno FM udibile e Stop confermati. Chiusura con smontaggi e `System halted`.
Ricezione e causa del precedente DB=0 restano indimostrate.
[Payload e prove](docs/research/linux-6.18/application.md#aggiornamento-app-only-dab-del-4-novembre-2026).

Precedente indagine DAB offline: dopo l'isolamento UART/GPIO, corretto
il timeout mascherato da Cancel e rafforzati due test del divieto ClearDB.
Prove con worker/trasporto reali e peer PTY indipendente; causa live del DB
zero ancora indeterminata, candidato/bundle invariati,
nessuna connessione radio o avvio L01-L04. Prossime diagnosi solo interne,
senza misure fisiche.
[Prove e prossimo discriminante](docs/research/linux-6.18/dab.md#fault-del-worker-e-riesame-dei-test-solo-offline).

Live del 4 novembre 2026: il candidato `p4-6588a40f203526c6` e stato
staged e provato con boot temporanei. Bluetooth reconnect pendente e writer
Microfono hanno superato i gate mirati, incluso WAV riletto e udibile dopo
POR. La scansione DAB ripetuta con antenna estesa ha completato 0..40 ma
enumerato zero servizi; ricezione/audio e causa restano aperti senza
ricevitore indipendente. Boot salvato R07 e halt finale sicuro.
[Risultati e limiti](docs/research/linux-6.18/application.md#collaudo-live-del-4-novembre-2026-candidato-p4-6588a40f203526c6).

Software product for the Radio4G on its original hardware: Linux 6.18,
a C/LVGL radio application with local backend and frontend, and a planned
Python server in the same repository. R01-R07 passed their offline gates;
R07 live testing is in progress. Hardware completion, application features and connected services follow the
[product roadmap](docs/research/prototype-roadmap.md).

Local functions remain independent of the server and user accounts. The target
is a qualified, stable OS with user-initiated application updates; catalogs and
data refresh during connected use. The server is planned, not implemented.

## Repository contents

- `hardware/` - original electrical, manufacturing and mechanical evidence. Internal names and layouts are unchanged.
- `docs/research/` - canonical project notes and per-module Linux RAM procedures.
- `docs/original-dvd-checksum.pdf` - retained provenance catalogue for the original archive.
- `tools/` - application, Linux builders, diagnostics and serial-capture sources.
- `server/` - planned Python service location; not implemented yet.
- `firmware/` - local-only original firmware, RAM artifacts, selected raw evidence and vendor references; intentionally excluded from Git.

Start with [`docs/research/README.md`](docs/research/README.md). The validated FM and speaker path is recorded in [`docs/research/linux-6.18/audio.md`](docs/research/linux-6.18/audio.md).

For application development, start with [`tools/prototype-ui/README.md`](tools/prototype-ui/README.md).
The November 3 Browser/MMC successor `p4-2437d4cf858088d6` passed its
offline gate and was staged on the new radio for a temporary live boot.
The Browser runtime mounted correctly and light-page browsing worked; two
initial exits and UX latency remain follow-up issues. CD track 03
played continuously for at least 180 seconds according to the user, with
TOC and controls working. Ten Camera cycles passed across two candidate
boots. Bluetooth reconnect temporarily blocked shutdown; a Microphone/Stop
sequence halted safely without partial files, though writer state at the
shutdown ACK was not captured. DAB RF remains the next live gate. The saved
boot remains R07. [Live results and recovery](docs/research/linux-6.18/application.md#correttivo-browsermmc-del-3-novembre-2026-offline).
R07 is the persistent boot selection on the new unit. The current app is
`76f8c59d...`, with `c5c717e2...` as previous; `d7e47784...` remains the
historical R07 release, and consolidamento9 an offline reference.
Prototype 1 live tests covered Home, FM, Wi-Fi/Web,
Bluetooth, microSD, Camera, Microphone, Browser and persistence. DAB controls
and scan worked but found no services; CD ejected the disc before TOC.
Shutdown and Camera Runtime PM need further work. RDS names and untested
media/format cases remain open; integrated qualification is still open.
See [current evidence and recovery](docs/research/linux-6.18/application.md)
and the [peripheral matrix](docs/research/peripheral-status.md).
Hardware baseline builders are indexed in [`tools/ram-test-6.18/README.md`](tools/ram-test-6.18/README.md);
`tools/serial/` contains the serial recorder and transfer utilities.

Obsolete application material, temporary extractions, build caches and embedded credentials are not part of Git.

## Source

The retained material was extracted from the verified archive:

`Radio 4G-20260901T132304Z-1-003.zip`

SHA-256: `B2370C3910B7B5C4B27746710F6878568230D27BA168E2400EBD235634133B06`

## Local firmware inventory

| Path | Size (bytes) | SHA-256 |
| --- | ---: | --- |
| `firmware/UBOOT.zip` | 902271901 | `9F8F6A19D4FF6F3BC37C95A4F16852805FD61804EB4084D5F0B799D1128F538E` |
| `firmware/production/5.1 lnks00_0.0_force.tgz` | 366807104 | `14D9CE45B1588054BA5E272E1AD0EC39AAC740DBD41932B6B71732060731FF57` |
| `firmware/production/5.2 oceanus` | 12373420 | `BD1AA9BF7A6DBBEF2CD4BA6EBA59BF537F5EA84E3BF97205E628D7FC9B352C51` |
| `firmware/production/5.3 OceanusConfig.txt` | 324 | `F0776E638DE922FDF17EBC16FB39BACE9396CEF56EEB60AC16FE0F63E306DE52` |
| `firmware/release/sw/kernel/imx6dl-lnk001.dtb_LNK001_v1.0` | 39330 | `FCC7DD5F19291C3718010C75C79E48DFFFE9F532C945ED000B5B36578973EDC9` |
| `firmware/release/sw/kernel/imx6dl-lnk001.dtb_LNK001-dev-poc_bec1457` | 39366 | `24BBC3AAFBC4EC576CA45C8D2351E00243FB60B23158ACB618017C2EAA57F7C2` |
| `firmware/release/sw/kernel/imx6q-lnk001.dtb_LNK001-LLAQ0041-dev-poc_ca89c8b` | 40611 | `712A8D03A42318DBFA88FEA055933CD1358AE4BA5FE9FC723A3EF6EDF449A474` |
| `firmware/release/sw/kernel/uImage_LNK001-dev-poc_bec1457` | 8493568 | `0CE7D78FB5A6DA00214A911D76667EAD03EC1CF93BF6E670155A7158576591B7` |
| `firmware/release/sw/kernel/uImage_LNK001-LLAQ0041-dev-poc_ca89c8b` | 8493472 | `1C4186CEFEE435798DC09BD589DACCB0465FB51F2D9160C0AC5223D87335AC3D` |

## Root filesystem recovery

All three downloaded `link_m601` XZ copies fail full integrity tests: two report an XZ data error and one ends unexpectedly. They and the related `Radio_Digitale` downloads are retained outside this repository under `Downloads/Radio4G-recovery-needed` until a valid copy can be downloaded.
