# Independent review of the Radio4G discovery notes

> **Scope boundary:** This report is the point-in-time review of the repository-only discovery notes before a unit was connected. Its statements that J52 is `NM`, J62 orientation is unknown, RAM/eMMC are unverified, and no live access occurred describe the production BOM or the audit state at that time. They are not the current as-built status of unit `RDNBOARDV4G 000160`. Later unit evidence is authoritative for that unit: [unit photo inspection](unit-photo-inspection-2026-09-02.md) and [runtime baseline](runtime-baseline.md). In particular, J52 is physically populated, J62 pin 1 is identified by its dot, J62 receive works at 115200 8N1, U-Boot/rescue report 2 GiB, and Linux detects a 7.28-GiB `8GSD4R` eMMC. The installed custom Linux kernels/DTBs are experimental and are not the selected final stack.

Audit date: 2026-09-02

Scope: `docs/research/README.md`, `hardware-map.md`, `bom-and-cabling.md`, `access-paths.md`, and `evidence-and-open-questions.md`

Method: read-only comparison against the original schematics, BOM workbooks, fabrication data, checksum catalogue, and local firmware artifacts

## Executive verdict

The discovery set is technically strong and, with one important exception, unusually careful about separating production evidence from historical evidence and inference. The revision baseline, system topology, serial-console identification, USB topology, production-update behavior, Ethernet revision history, and device-tree contradictions are substantially supported by the repository.

The exception is the current RN_BOARD BOM accounting. The workbook's quantity column sums to 1,176, but its reference-designator lists contain 1,187 tokens. Two grouped rows are internally inconsistent: worksheet row 126 lists five MOSFET references with quantity 4, and row 137 lists 51 resistor references with quantity 41. Moreover, a literal reading of the current workbook's `NM` flags yields 984 populated and 192 not-mounted quantity units, not the documented 983/193 split. The published resistor and grand totals therefore are not independently reproducible and must not be presented as audited placement totals until the source workbook is reconciled.

No critical finding was identified. There is one high-severity evidence-integrity finding, two medium findings, two low findings, and confirmed/noted results below. No original evidence was edited. No hardware was powered, probed, flashed, erased, or repartitioned.

## Findings, ordered by severity

| ID | Severity | Claim under test | Verdict | Exact evidence | Reasoning | Recommended correction | Confidence |
|---|---|---|---|---|---|---|---|
| H-1 | high | The current RN_BOARD BOM contains 271 grouped rows, 1,176 designator quantities, 983 populated units and 193 `NM` units; all prefix totals in `bom-and-cabling.md` reconcile. | **incorrect** | `hardware/1. BOM_RN_Board-DA/1.1 BOM_RN_Board-DA.XLSX`, `BOM_R&D` rows 5–277, especially rows 126 and 137; `docs/research/bom-and-cabling.md`, “How the BOMs were accounted” | The quantity cells do sum to 1,176, but literal `NM(...)` and bare `NM` classification gives 984 populated and 192 NM. It gives resistor totals 413/107, not 412/108. The grouped-row split is 213/58, not 212/59. The reference lists contain 1,187 tokens because row 126 is 5 references versus quantity 4 and row 137 is 51 versus quantity 41. | Replace the published current-main population figures with the independently reproducible figures and explicitly disclose both stale rows. Do not silently choose the quantity cell or reference list as assembly truth; obtain an approved manufacturing BOM or placement output. | high |
| M-1 | medium | The Ethernet breakout evidence is enough to support restoration through a purpose-built MagJack adapter. | **partly confirmed** | Current `hardware/10. Board/10.4 rn_board.pdf`, p. 7; historical `hardware/7. RN_BOARD_02_7/7.4 rn_board_02_7.pdf`, p. 24; historical BOM row 98; current BOM all rows | The same four `TXRXP/TXRXM` pairs that reach TP104–TP111 on the current carrier went directly to a Bel Fuse `0826-1A1T-23-F` integrated-magnetics jack on the historical carrier. This makes a designed adapter plausible. The repository does not contain the SoM schematic, PHY datasheet/design constraints, adapter layout, pair-impedance analysis, or bench validation. | Retain “plausible”, not “proven”. Require a reviewed controlled-impedance adapter with magnetics and the missing SoM/PHY evidence before any hardware recommendation. State that ordinary headers or flying wires are not an adequate final 1000BASE-T interconnect. | medium-high |
| M-2 | medium | The proposed J62 receive-only bench connection is safe and fully specified. | **partly confirmed** | Current RN_BOARD p. 23 at 600-DPI; OrCAD connectivity/ERC in `hardware/10. Board/10.3 RN_BOARD.DSN`; current BOM row 277; bottom assembly drawing `hardware/3. DOC_17LK10401B_RN_BOARD_V4/3.1 DOC_17LK10401B_RN_BOARD_V4/OTHER/PCB_RN_BOARD_04_assy_bot.pdf` | Electrical pin functions and population are confirmed, and a receive-only connection to J62 pin 5 plus pin 1 ground is the least invasive console observation. The repository does not establish the physical unit's keyed orientation, cable color convention, measured idle voltage, or ground integrity. The assembly bottom view is mirrored. | Keep the existing “verify before connection” warnings. Do not publish a probe-by-location instruction until pin 1 is identified on the physical PCB with power removed. Use only a 3.3-V TTL input; do not connect VCC or drive RX during initial capture. | high for nets; medium for physical orientation |
| L-1 | low | All Markdown links and anchors resolve. | **incorrect** | `docs/research/evidence-and-open-questions.md` line 12 links to `README.md#production-baseline`; `docs/research/README.md` has no heading with that anchor | All 79 inline relative links were tested. Files exist, but this one anchor does not. | Point the link to an existing heading, or add a stable “Production baseline” heading. | high |
| L-2 | low | The active-parts citation range includes the Keystone module. | **incorrect** | `docs/research/bom-and-cabling.md`, “Main-carrier active parts”; current main BOM rows 273–275 | U69 is row 273, U70 row 274, and Z23 is row 275. The cited range ending at row 274 does not support the adjacent Z23 entry. A similar p. 24/BOM citation in `hardware-map.md` should name row 275 explicitly. | Extend the cited range through worksheet row 275. | high |
| N-1 | note | Folders 9 and 10 contain duplicate current schematics and represent the 2018 production baseline; RN_BOARD_02_7 and RN_CB_v1_0 are historical. | **confirmed** | Folders `hardware/9. Schemi_Elettrici` and `hardware/10. Board`; current title blocks; old schematic/BOM title blocks; `docs/original-dvd-checksum.pdf`, pp. 1, 3, 5 | Each corresponding DSN and PDF pair in folders 9 and 10 is byte-identical. Current RN_BOARD is project revision `04_00_04`, dated 2018-09-17, with BOM revision DA dated 2018-09-18. Current RN_CB is `03_00_05`, dated 2018-09-17, with BOM revision CB dated 2018-09-17. The older main workbook identifies RN_BOARD-2_7/project schematic 2_6, revision 1_2, dated 2017-10-31; the old connector-board BOM is revision 1 dated 2017-10-19. | No substantive correction. Keep the historical/current boundary prominent. | high |
| N-2 | note | Current fabrication identity and dimensions are fully consistent. | **partly confirmed** | Current RN_BOARD p. 25; RN_BOARD fabrication PDF p. 1; current RN_CB p. 3; `hardware/4. DOC_17LK10401B_RN_CB_V3/10401B-03.pdf`, p. 1 | Main fabrication says revision 4, eight layers, 1.6 mm and 266 × 118 mm, while the current schematic mechanical item says `10401a-04`, 266 × 104 × 1.6 mm. RN_CB schematic item A1 says `10401b-02`, 110 × 25 × 1.6 mm, whereas the fabrication package is named `10401B-03`/RN-CB v3 and gives a 120 × 160 mm panel, not a board outline. These conflicts are correctly kept visible in the discovery notes. | Do not normalize the numbers. Obtain the released board-outline drawing or measure the unpowered boards. | high |
| N-3 | note | The RN_CB population totals and categories reconcile. | **confirmed** | `hardware/2. BOM-RN_CB-CB/2.1 BOM-RN_CB-CB.XLSX`, `BOM_R&D` rows 6–40, excluding PCB item A1 at row 5 | There are 35 grouped rows and 69 listed designators/quantity units: 28 populated rows/62 units and seven NM rows/seven units. Every prefix subtotal in the documentation matches. | No correction. | high |
| N-4 | note | J62/J52 are the U-Boot/Linux console at 115200 8N1 and are distinct from Oceanus `/dev/ttymxc4`. | **confirmed for the design evidence at audit date** | RN_BOARD p. 23; current BOM rows 255 and 277; exact U-Boot ZIP member and offsets listed below; production DTB `/chosen` and `aliases/serial3`; `firmware/production/5.3 OceanusConfig.txt` | The DA BOM says J62 populated and J52 `NM`. Later unit evidence shows J52 populated on unit `000160`. Production firmware uses `ttymxc3`; the experimental normal DTB on the unit currently misaliases the same UART as `ttymxc0`. See the scope boundary above. | Preserve the design finding and use the later unit notes for as-built/runtime status. | high |
| N-5 | note | No current external connector directly exposes i.MX6 USB device/Serial Downloader mode. | **confirmed** | RN_BOARD pp. 7, 9, 10 and 23; RN_CB pp. 1–2; current BOM population | Both used i.MX6 USB controllers feed upstream ports of populated USB2514B hubs configured/represented as host paths. All reachable downstream paths terminate at peripherals or USB-A host connectors. No direct OTG/device connector exists in the current schematic or populated BOM. | Keep Serial Downloader explicitly unverified/inaccessible without undisclosed SoM access. | high |
| N-6 | note | U-Boot alternate USB boot and the encrypted running-system updater are distinct; the outer update USB filesystem need not explicitly be EXT4. | **confirmed** | Exact U-Boot member/offsets below; production package `firmware/production/5.1 lnks00_0.0_force.tgz`; contained `check_usb_decrypt_upgrade.sh` and `do_upgrade.sh` | U-Boot explicitly performs `ext4load usb 0:2` for its alternate root. The running updater mounts `/dev/sdb1` or `/dev/sda1` without `-t`, decrypts the package, then explicitly loop-mounts the inner `disk.img` as EXT4. Therefore only the inner image is explicitly required to be EXT4 by that script. | Keep the two mechanisms separate and retain destructive warnings around the updater. | high |
| N-7 | note | Current RN_BOARD has Ethernet test pads but no populated MagJack/RJ45; current sheet 24 is Keystone, not Ethernet/HDMI. | **confirmed** | Current RN_BOARD pp. 7 and 24; current BOM all rows; old RN_BOARD p. 24 and old BOM row 98 | Current p. 7 has TP102/TP103 and TP104–TP111; no J30, MagJack, or RJ45 entry exists in the DA BOM. Current p. 24 is the Keystone DAB/FM/RDS block. Old p. 24 contains J30/HDMI and old BOM row 98 specifies the Bel Fuse MagJack. | No correction. | high |
| N-8 | note | The production DTB proves populated HDMI and SGTL5000 hardware on this carrier. | **incorrect** | `firmware/release/sw/kernel/imx6dl-lnk001.dtb_LNK001_v1.0`; current RN_BOARD pp. 14–18 and BOM | The DTB enables inherited/generic HDMI and SGTL5000 nodes, but the production carrier schematic/BOM uses a MAX98089 codec and contains no current HDMI connector/transmitter path. Device-tree presence is firmware expectation, not purchasing/population evidence. The discovery notes correctly warn about this contradiction. | Continue treating those nodes as stale/generic until correlated with the SoM schematic and running hardware. | high |
| N-9 | note | The documented cable, battery, antenna, and off-board qualification statements match the workbooks. | **confirmed** | `hardware/10. Board/10.1 10401-BATTERY-AD.XLSX`; `hardware/10. Board/10.2 10401-CAB-BC_specifica.XLSX`; current main BOM row 7; workbook modification sheets and embedded images | CAB1–CAB7 pin, color, gauge, polarity and final length statements match `NS12` and modification histories. The battery text specifies 4s1p LG 18650 3.2 Ah, protection, NTC and 83 × 70 × 23 mm; its picture also contains a conflicting/ambiguous 15-mm annotation. ANT1–ANT6 use value `2JE07d`, but the primary manufacturer-P/N cell says `2JE07e` while an alternate P/N says `2JE07d`. Exact display, touch, camera, DVD drive, speakers, mains adapter, and SoM assembly are not purchasing-BOM items and remain interface/mechanical inferences. | Preserve both the battery-artwork and antenna-suffix conflicts. Do not promote inferred off-board items to purchasing facts. | high |
| N-10 | note | The discovery notes are free of secret values, decrypted production payload data, and unsupported unsafe bench instructions. | **confirmed** | All five Markdown files; repository diff; temporary audit handling | No key value, credential, decrypted payload content, or executable secret was found in the Markdown. Destructive updater writes are described as evidence and clearly warned against. Console instructions prohibit VCC and initial transmit. No original evidence changed. | Continue excluding firmware/key material from Git. | high |

## Revision authority and integrity

The current authority chain is:

- RN_BOARD schematic: `hardware/10. Board/10.4 rn_board.pdf`, title-block revision `04_00_04`, 2018-09-17; identical to `hardware/9. Schemi_Elettrici/9.2 rn_board.pdf`.
- RN_BOARD BOM: `hardware/1. BOM_RN_Board-DA/1.1 BOM_RN_Board-DA.XLSX`, BOM revision DA, project revision `04_00_04`, 2018-09-18.
- RN_CB schematic: `hardware/10. Board/10.6 rn_cb.pdf`, revision `03_00_05`, 2018-09-17; identical to `hardware/9. Schemi_Elettrici/9.4 rn_cb.pdf`.
- RN_CB BOM: `hardware/2. BOM-RN_CB-CB/2.1 BOM-RN_CB-CB.XLSX`, BOM revision CB, project revision `03_00_05`, 2018-09-17.

Byte comparison, not merely catalogue metadata, produced these SHA-256 matches:

| Folder-9 member | Folder-10 member | SHA-256 | Result |
|---|---|---|---|
| `9.1 RN_BOARD.DSN` | `10.3 RN_BOARD.DSN` | `C776FBB2F65AD6B4A0A7880853EC879A6DDB84BDA08A09F6BC7877F6493C7DB0` | identical |
| `9.2 rn_board.pdf` | `10.4 rn_board.pdf` | `93A4E3A56F0C8CA957E01C384BFAC0BB564B15476C78A00F431874E34D0B5485` | identical |
| `9.3 RN_CB.DSN` | `10.5 RN_CB.DSN` | `FD0C8DF4D397211F0B134358331BF9593CC1C66F4E5D6C2EC60BD5127E963AF4` | identical |
| `9.4 rn_cb.pdf` | `10.6 rn_cb.pdf` | `91F35F7050733DBFC8F15B28A8F4038BCB91DC0C14F2CFAE0C3B1EF2C40DCC54` | identical |

Repository MD5 values independently match the checksum catalogue for the current BOMs, schematics, battery/cable workbooks, production image, Oceanus binary, and Oceanus configuration. The catalogue evidence is on pp. 1, 2, 3, and 5 of `docs/original-dvd-checksum.pdf`. The current-main fabrication package is revision 4 dated 2018-09-20; the current connector-board fabrication package is named `10401B-03`/RN-CB v3 dated 2018-06-28. Neither fabrication name overrides the later schematic/BOM authority described above.

Historical evidence remains separate:

- `hardware/7. RN_BOARD_02_7` documents the 2017 RN_BOARD-2_7 era (schematic title block 2_6; workbook project RN_BOARD-2_7, revision 1_2).
- `hardware/8. RN_CB_v1_0` documents the 2017 connector-board revision 1.
- Their Ethernet/HDMI and population content must not be merged into the 2018 carrier map.

## Independently recomputed BOM totals

### Current RN_BOARD

Accounting basis: `BOM_R&D` rows 5–277, excluding PCB item A1 at worksheet row 4. A row is NM when the value begins `NM(...)` or is the bare text `NM`. “Quantity basis” sums column D. “Reference basis” tokenizes column C.

| Measure | Populated | NM | Total |
|---|---:|---:|---:|
| Grouped rows | 213 | 58 | 271 |
| Quantity-column units | 984 | 192 | 1,176 |
| Explicit reference tokens | 995 | 192 | 1,187 |

The two source inconsistencies account for all 11 extra explicit references:

| Worksheet row | Part | Explicit references | Qty cell | Difference |
|---:|---|---:|---:|---:|
| 126 | FDN336P; `Q49,Q66,Q69,Q71,Q74` | 5 | 4 | +1 |
| 137 | 10K 0603 resistor group | 51 | 41 | +10 |

Quantity-column category reconciliation:

| Prefix | Total | Populated | NM | Published result |
|---|---:|---:|---:|---|
| ANT | 6 | 4 | 2 | matches |
| C | 353 | 319 | 34 | matches |
| D | 26 | 21 | 5 | matches |
| DL | 15 | 15 | 0 | matches |
| FUS | 4 | 3 | 1 | matches |
| J | 47 | 34 | 13 | matches |
| L | 72 | 47 | 25 | matches |
| Q | 60 | 57 | 3 | matches only the Qty cells; references contain 61 |
| R | 520 | 413 | 107 | **documentation says 412/108**; references contain 530 |
| RL | 2 | 2 | 0 | matches |
| RT | 1 | 1 | 0 | matches |
| SW | 3 | 3 | 0 | matches |
| U | 38 | 37 | 1 | matches |
| X | 4 | 4 | 0 | matches |
| Z | 25 | 24 | 1 | matches |
| **Total** | **1,176** | **984** | **192** | **documentation says 983/193** |

The workbook's `modifiche` sheet contains 17 formula cells. They are layout/row-height helper formulas such as multiplication by a row-height value; they do not repair the two BOM quantity/reference mismatches. The same sheet documents population changes including populated J62, NM J52 and NM option connectors. It does not supply a defensible rule for reclassifying one populated resistor quantity as NM.

### Current RN_CB

Accounting basis: `BOM_R&D` rows 6–40, excluding PCB item A1 at row 5.

| Measure | Populated | NM | Total |
|---|---:|---:|---:|
| Grouped rows | 28 | 7 | 35 |
| Quantity units | 62 | 7 | 69 |
| Explicit reference tokens | 62 | 7 | 69 |

| Prefix | Total | Populated | NM |
|---|---:|---:|---:|
| C | 22 | 22 | 0 |
| D | 8 | 7 | 1 |
| DL | 1 | 0 | 1 |
| J | 8 | 8 | 0 |
| L | 5 | 5 | 0 |
| R | 23 | 18 | 5 |
| U | 1 | 1 | 0 |
| X | 1 | 1 | 0 |
| **Total** | **69** | **62** | **7** |

### Cable and battery reconciliation

All final CAB1–CAB7 statements match the `NS12` rows and modification sheet:

| Cable | Verified endpoint/polarity | Conductors | Final length |
|---|---|---|---:|
| CAB1 | RN_BOARD J1 pin 2 to RN_CB J5 pin 2; J1 pin 3 to J5 pin 1; J1 pins 1/4 NM | red/black AWG20 | 350 mm |
| CAB2 | J21 right speaker: pin 1 black negative, pin 2 white positive | AWG22 | 600 mm |
| CAB3 | J22 left speaker: pin 1 black negative, pin 2 white positive | AWG22 | 500 mm |
| CAB4 | J33 right panel: pin 1 white positive, pin 2 NM, pin 3 black negative | specified harness | 700 mm |
| CAB5 | J34 left panel: same polarity | specified harness | 80 mm |
| CAB6 | J18 microphone 1/SX: pin 1 black to terminal 2 negative; pin 2 red to terminal 1 positive | AWG24 | 130 mm |
| CAB7 | J19 microphone 2 labelled `RX`: same polarity | AWG24 | 650 mm |

`RX` is the literal workbook label; interpreting it as Italian `DX`/right remains an inference. The modification history also records CAB8 removal.

The battery workbook is revision AD/project revision 2 dated 2018-09-05 and specifies 4s1p LG 18650 3.2-Ah cells, protection, NTC, and J2 pins 1 ground/black, 2 positive/red, 3 NTC/blue, all 250-mm AWG20. The textual maximum dimension is 83 × 70 × 23 mm. The embedded image's local 15-mm mark is contradictory or dimensionally ambiguous and must not replace the text specification.

## System topology audit

Each documented edge was checked against a current schematic net/path and BOM population. The following is the evidence map; “NM option” means the edge is not treated as fitted.

| Function | Verified path | Evidence |
|---|---|---|
| Power | 24-V input/battery charger and selection; derived 23.5 V, 5 V/USB, 3.3 V/1.8 V and switched audio/camera/DAB rails | RN_BOARD pp. 2–6, 12, 15, 17–18 |
| SoM | Three populated 100-pin FX8 stacking connectors J42/J43/J44 carry power and all major buses | RN_BOARD p. 7; current BOM row 93 |
| USB host | i.MX `USB_HOST` → U13 upstream; downstream USB1 DVD, USB2 RN_CB external USB, USB3 NM spare, USB4 RN_CB USB2244/microSD | RN_BOARD pp. 7 and 9; RN_CB pp. 1–2 |
| USB OTG-labelled host path | i.MX `USB_OTG` → U19 upstream; downstream USBO1 J9 DAB stick (NM), USBO2 RN_CB external USB, USBO3 Telit modem, port 4 unconnected spare | RN_BOARD pp. 7, 10–11; RN_CB p. 1 |
| microSD | U13 port 4 → RN_CB U3 USB2244 → RN_CB J4 microSD socket | RN_BOARD p. 9; RN_CB p. 2; RN_CB BOM |
| Cellular | U19 USBO3 → Telit modem; SIM/audio/control cross J26 to RN_CB | RN_BOARD pp. 10–11, 20, 23; RN_CB pp. 1 and 3 |
| Wi-Fi/Bluetooth | Populated U35 WL1837MOD with SDIO, UART and audio-level translation; ANT suffix conflict retained | RN_BOARD pp. 19–22; BOM rows 7, 229 and 232 |
| DAB/FM/RDS | Populated Keystone Z23 with U70 rail, control/audio paths and J59/J60 board headers; optional USB DAB stick J9 is NM | RN_BOARD pp. 10 and 24; BOM rows 252, 274–275 |
| Audio | Populated MAX98089 codec → headphones/microphones and TAS5414 power amplifiers → speaker connectors | RN_BOARD pp. 16–18 and 23; active-part and connector BOM rows |
| Display/touch | First LVDS source and touch paths fitted; second display source explicitly NM | RN_BOARD pp. 7, 8 and 14–15; BOM population |
| Camera | Parallel camera/control/power reaches populated J56; exact installed camera is not a purchasing-BOM fact | RN_BOARD pp. 7–8 and 23; BOM connector population |
| Controls/LEDs | Rotary encoders, switches, PWM/current drivers and illumination nets are present; exact front-panel assemblies remain mechanical/interface evidence | RN_BOARD pp. 8 and 13; harness workbook; mechanics |

No NM schematic option was counted as populated in this audit. The exact SoM assembly, panel/display/touch module, camera, DVD drive, loudspeakers, mains adapter, and several mechanical subassemblies are not listed as purchasable items in the two board BOMs. Their presence or identity is only inferred from interfaces, harness specifications, labels, or mechanical drawings.

## Serial access audit

### Physical connector

RN_BOARD p. 23 and the OrCAD connectivity records establish:

| Header | Pin | Net | Population |
|---|---:|---|---|
| J62 | 1 | GND | populated M20-8770646P, BOM row 277 |
| J62 | 2 | NC | same |
| J62 | 3 | NC | same |
| J62 | 4 | `UART4_RX` | same |
| J62 | 5 | `UART4_TX` | same |
| J62 | 6 | NC | same |
| J52 | 1 | `3V3_AUX` | NM M20-9990446, BOM row 255 |
| J52 | 2 | `UART4_TX` | same |
| J52 | 3 | `UART4_RX` | same |
| J52 | 4 | GND | same |

The OrCAD ERC record independently identifies J62 pins 2, 3 and 6 as unconnected and pin 1 as a power-type/GND connection. The schematic labels pin 4 RX and pin 5 TX. The page annotation specifies an FTDI TTL-232R-3V3 cable. This does not justify using RS-232 levels, 5-V TTL, or connecting a VCC lead.

For first capture, adapter RX to J62 pin 5 and adapter ground to J62 pin 1 is electrically supported. At this report's audit date, pin numbering still required physical confirmation because the bottom-assembly artwork is mirrored and cable colours are not universally authoritative. Later direct inspection identified the pin-1 dot on unit `000160`, and a prior successful photograph plus a current boot capture established its particular black/green/white cable mapping.

### Firmware proof

The exact ZIP member is `uboot/u-boot.imx.emmc_LNK001R3-LLAD0061-prod_132315a723`, length 437,248 bytes, SHA-256 `7C3D6A3ED82FF6C057EDD817D636E28DA15215E6F954EC3834E5BB1AAC9D37A6`. Exact ASCII evidence includes:

| Offset | Evidence |
|---:|---|
| `0x49dbc` | `bootdelay=3` |
| `0x49dc8` | `baudrate=115200` |
| `0x49df9` | `baudrate=115200n8` |
| `0x4a14e` | `console=ttymxc3` |
| `0x4a865` | `ext4load usb 0:2 ${loadaddr} boot/${bootfile}` |
| `0x4a89d` | USB DTB-load command |
| `0x4a940` | `usbroot=/dev/sdb2` |
| `0x4a992` | `usb_boot` sequence |
| `0x4a9ef` | `usb_test`: start USB, test storage, run USB boot, otherwise Android recovery |
| `0x4aa43` | `recovery_cmd=run usb_test` |
| `0x4bb18` | `LNK001#` prompt |
| `0x558a9` | production U-Boot version identifier |
| `0x575d7` | build string dated 2018-11-07 13:48:19 |

The production DTB sets `/chosen/stdout-path` to `/soc/aips-bus@02100000/serial@021f0000`; alias `serial3` resolves to the same node. `OceanusConfig.txt` names `/dev/ttymxc4`. The console and Oceanus application port are therefore distinct.

## USB and update-path audit

### Hub-port trace

| Hub/port | Net and destination | Population result |
|---|---|---|
| U13 downstream 1 | `USB-1` → J8 optical drive | fitted path; switched VBUS fitted |
| U13 downstream 2 | `USB-2` → J26 → RN_CB J3 → external USB-A J1 through populated current limiter | fitted |
| U13 downstream 3 | spare → U12/J50 option | NM |
| U13 downstream 4 | `USB4` → J26 → RN_CB U3 USB2244 → microSD J4 | fitted |
| U19 downstream 1 | `USB-O1` → J9 DAB USB stick option | J9 and associated VBUS option NM |
| U19 downstream 2 | `USB-O2` → J26 → RN_CB J3 → external USB-A J2 | fitted |
| U19 downstream 3 | `USB-O3` → Telit modem | fitted |
| U19 downstream 4 | spare D+/D-/power pins | not connected |

Neither current hub upstream is wired to a user connector, so there is no documented direct i.MX6 USB-device/Serial-Downloader access point.

### Alternate boot versus production updater

The U-Boot environment requires an EXT4 filesystem on USB device 0 partition 2 for its kernel/DTB loads and uses `/dev/sdb2` as the alternate root. Whether a reachable external USB-A port enumerates as U-Boot `usb 0`, whether its media becomes `sdb`, and whether the production binary's hub support works on this board are not proven without a non-writing boot capture.

The running-system production updater is separate. The encrypted outer artifact was recognized by its `Salted__` envelope, decrypted only into temporary audit storage using retained repository key material without exposing it, and inspected read-only. The inner image contains `check_usb_decrypt_upgrade.sh` and `do_upgrade.sh`. The first script:

- checks `/dev/sdb1`, then `/dev/sda1`;
- mounts the outer USB filesystem without specifying a filesystem type;
- decrypts and extracts the expected package into RAM;
- loop-mounts the inner `disk.img` explicitly as EXT4;
- invokes the upgrade script.

The current `do_upgrade.sh` can write or replace all of these eMMC-resident targets:

| Target | Operation evidenced |
|---|---|
| `/root/check_usb_decrypt_upgrade.sh` | file replacement when version differs |
| `/boot/uImage` | file replacement |
| `/boot/imx6dl-lnk001.dtb` | file replacement |
| `/dev/mmcblk2p1` | raw write of `boot-imx6dl.img` |
| `/dev/mmcblk2p2` | raw write of `recovery-imx6dl.img` |
| `/dev/mmcblk2p5` | raw write of `system_raw.img` |

`/dev/mmcblk2p4` is named as `DATA`, but no write to it was counted. The current package contains no U-Boot write. None of these scripts was executed. Historical `autostart.sh` in `firmware/UBOOT.zip` does contain the instruction to hold MUTE at the next reboot, so the SW3/MUTE historical lead is supported but does not prove the current production trigger path.

## Ethernet revision analysis

At high resolution, current RN_BOARD p. 7 contains:

- TP102: `RGMII_LED_ACT`;
- TP103: `RGMII_LINK`;
- TP104/TP105: `TXRXM_D`/`TXRXP_D`;
- TP106/TP107: `TXRXM_C`/`TXRXP_C`;
- TP108/TP109: `TXRXM_B`/`TXRXP_B`;
- TP110/TP111: `TXRXM_A`/`TXRXP_A`.

Historical RN_BOARD_02_7 p. 24 connects those A–D differential pairs directly to J30, a Bel Fuse `0826-1A1T-23-F` 1000BASE-T integrated-magnetics jack. Historical BOM worksheet row 98 independently names that exact part. The current DA BOM contains no J30, MagJack, or RJ45 item, and current sheet 24 is the Keystone receiver.

The three requested assessments are deliberately separate:

1. **PHY probably present on the SoM — high confidence inference.** Current MDI-like A–D pairs emerge through the SoM connectors, and the historical carrier routes them directly to magnetics. The production DTB enables FEC in RGMII mode. Missing: the actual SoM schematic/BOM and PHY identity.
2. **Purpose-built MagJack adapter plausible — medium-high confidence.** The old implementation supplies strong topology precedent. Missing: PHY electrical constraints, released adapter schematic/layout, controlled-impedance and return-path design, protection/grounding requirements, and validation.
3. **Ordinary pin headers/flying wires adequate — no, high confidence engineering assessment.** A 1000BASE-T MDI needs preserved differential pairing/impedance, short controlled routing, magnetics and appropriate protection/grounding. Headers/test pads may support a carefully engineered prototype fixture; unstructured flying wires are not a technically adequate restoration design.

## Firmware-versus-carrier audit

The production DTB independently establishes these firmware facts:

| DTB evidence | Result and qualification |
|---|---|
| root `model`/`compatible` | `MAS i.MX6 DualLite LNK001 board`; compatible with `fsl,imx6dl-lnk001` and `fsl,imx6dl` |
| CPU nodes | two Cortex-A9 CPU nodes, `cpu@0` and `cpu@1` |
| memory `reg` | address `0x10000000`, span `0x40000000` (1-GiB mapped region); this is not a purchasing-BOM DRAM-part proof |
| USDHC `02198000` | status okay, bus-width 8, non-removable; strong eMMC inference, not proof of capacity/vendor |
| LDB channel 0 | SPWG, 18-bit/RGB666, 1280 × 800 timing; channel 1 disabled |
| USB `02184000`, `02184200` | both okay and `dr_mode=host`; HSIC controllers are host-mode but disabled |
| FEC `02188000` | status okay, `phy-mode=rgmii`; firmware expectation only |
| HDMI nodes | enabled generic/inherited nodes; no current carrier-population proof |
| `sgtl5000@0a` and sound node | present in DTB, contradicted by the carrier's populated MAX98089 path |

The exact CPU package, RAM devices, eMMC capacity/vendor, panel part number, and HDMI/SGTL5000 carrier population remain unverified. Generic i.MX6 expectations were not used to fill those gaps.

## Contradictions and unresolved questions

### Confirmed contradictions

- Main BOM row 126: five Q designators versus quantity 4.
- Main BOM row 137: 51 R designators versus quantity 41.
- Published RN_BOARD population split 983/193 versus reproducible literal split 984/192.
- Main board dimension 266 × 118 mm in fabrication cover versus 266 × 104 mm in schematic item A1.
- RN_CB schematic item `10401b-02` versus fabrication naming `10401B-03`/RN-CB v3; the fabrication cover's 120 × 160 mm is a panel, not a demonstrated board size.
- ANT value/alternate part `2JE07d` versus primary manufacturer P/N `2JE07e`.
- Battery text thickness 23 mm versus an unexplained 15-mm annotation in the embedded image.
- DTB SGTL5000/HDMI nodes versus current carrier MAX98089/no HDMI population.
- Historical Ethernet/HDMI hardware versus its absence from the current DA baseline.
- Broken `README.md#production-baseline` anchor.

### Unresolved questions

- Which corrected manufacturing source resolves the two stale RN_BOARD BOM rows and the one-unit populated/NM discrepancy?
- What is the exact fitted SoM revision, CPU marking, RAM population, eMMC vendor/capacity, and onboard Ethernet PHY?
- What are the physical PCB outlines/dimensions for released RN_BOARD and RN_CB, independent of panel and schematic-item conflicts?
- What exact display, touch, camera, DVD, speaker, adapter, and antenna suffix were installed in a production unit?
- Which external USB-A path enumerates as U-Boot `usb 0`, and does the production U-Boot enumerate both cascaded carrier hubs without modification?
- Is any undocumented SoM pad or fixture point available for i.MX6 Serial Downloader mode?
- What is the physical pin-1 orientation of J62 on the specific unit, and what idle voltage is measured with a high-impedance instrument?
- Does the current production boot chain still use the historical MUTE trigger, or only the U-Boot recovery/USB environment?
- Which stale/generic DTB nodes can be removed only after observing the production kernel and hardware?
- Can Ethernet be validated through a reviewed magnetics adapter once the SoM PHY evidence is obtained?

## Documentation sections needing correction

1. `docs/research/bom-and-cabling.md`, **How the BOMs were accounted**: replace 212/59 and 983/193; change resistor 412/108 to 413/107 on a literal quantity-cell basis; disclose 1,187 reference tokens and the two stale grouped rows.
2. `docs/research/bom-and-cabling.md`, **Main-carrier active parts**: extend the source row range through row 275 for Z23.
3. `docs/research/hardware-map.md`, **DAB/FM/RDS**: cite current main BOM row 275 for Z23 explicitly.
4. `docs/research/evidence-and-open-questions.md`, **Hardware revisions and integrity**: repair the nonexistent `README.md#production-baseline` anchor.
5. `docs/research/README.md`, **Immediate answers** and any summary that calls the main BOM totals verified: qualify that the workbook is internally inconsistent and that the published populated/NM split is pending source correction.

No substantive correction is presently required to the serial, USB topology, update-path, Ethernet-history, cable, battery, or firmware-versus-carrier conclusions, provided their existing uncertainty and safety qualifications remain intact.

## What was and was not verified

### Verified

- All five discovery Markdown files were read completely and treated as claims.
- `AGENTS.md` and the repository `README.md` were read first.
- Current and historical revision title blocks, workbook headers, dates, revisions, relevant checksums, and folder-9/folder-10 byte identity.
- Relevant schematic and fabrication pages were rendered and visually inspected, including current RN_BOARD pp. 7, 9, 10, 23–25; current RN_CB pp. 1–3; historical RN_BOARD p. 24; fabrication covers; and assembly artwork. Current schematic text/net paths were also traced sheet by sheet.
- All six XLSX workbooks through direct OOXML inspection: cell values, all worksheets, `NM` forms, modification sheets, formulas, drawings, relationships, and embedded media. Counts were independently recomputed.
- Exact J62/J52 pins and population, exact U-Boot console/boot strings and offsets, production DTB nodes, Oceanus serial configuration, hub-port topology, encrypted updater container structure, contained update scripts, and all current eMMC write targets.
- All 79 relative inline Markdown links and their internal anchors were tested; one broken anchor is reported as L-1.
- Markdown secret/safety review and repository diff review.

### Limitations and not verified

- A native spreadsheet renderer was unavailable: neither Microsoft Excel automation nor LibreOffice was available, and no callable artifact spreadsheet runtime was exposed. Workbook visual layout was therefore not rendered natively. Values/formulas were parsed from OOXML and embedded PNG/JPEG/EMF drawings were independently extracted and inspected. Calculated formula caches were not trusted as BOM truth.
- No physical-unit observation was performed during this report's repository-only audit. Later physical and runtime work is recorded separately in the unit photo inspection and runtime baseline; no adapter-voltage measurement, Ethernet test or full opposite-side/connector-board inspection is yet recorded.
- No proprietary SoM schematic/BOM, PHY constraints, released adapter design, boot source code, or complete production partition provenance was available.
- No production updater or U-Boot command was executed. Decrypted material was used only in temporary local audit storage, no secret was printed or copied into this report, and the temporary decrypted data was removed after inspection.
- The report verifies repository evidence, not the as-built state of any particular radio.

Overall confidence is **high** for revision identity, documented net topology, serial-console settings, U-Boot environment content, updater write targets, RN_CB counts, and the stated BOM inconsistency; **medium-high** for the inferred SoM Ethernet PHY and adapter feasibility; and **low/unverified** for physical connector orientation and as-built off-board part identity.
