# Radio4G

Clean engineering baseline for rebuilding the Radio4G software stack on Linux while retaining the original hardware.

## Repository contents

- `hardware/` - original electrical, manufacturing and mechanical evidence. Internal names and layouts are unchanged.
- `docs/research/` - canonical project notes and per-module Linux RAM procedures.
- `docs/original-dvd-checksum.pdf` - retained provenance catalogue for the original archive.
- `tools/` - reproducible RAM-image, diagnostic and serial-capture sources.
- `firmware/` - local-only original firmware, RAM artifacts, selected raw evidence and vendor references; intentionally excluded from Git.

Start with [`docs/research/README.md`](docs/research/README.md). The validated FM and speaker path is recorded in [`docs/research/ram-test-6.18/audio-fm-validated.md`](docs/research/ram-test-6.18/audio-fm-validated.md).

For application development, start with [`tools/prototype-ui/README.md`](tools/prototype-ui/README.md).
The current offline browser candidate is YouTube6/scroll7 (`p4-e97ae35e89e71a16`),
with timeout recovery, adaptive frames and a touch scrollbar. V15 remains the
saved boot selection; the earlier installed trial is not qualified. See
[bundle, evidence and live qualification gates](docs/research/ram-test-6.18/prototype_ui.md#youtube6-con-barra-laterale-scroll7-offline).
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
