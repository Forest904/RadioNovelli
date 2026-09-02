# BOM, population and cabling

## How the BOMs were accounted

The current workbooks were read cell-by-cell, including the modification sheets, reference-level `BOM_XY` placement data and embedded battery/cable drawings. Three different quantities must not be conflated:

- a `BOM_R&D` **quantity cell** is a purchasing/group total and can be stale;
- an explicit **reference token** identifies a designed footprint and carries the row's `NM(...)` classification;
- a `BOM_XY` **placement record** identifies manufacturing output for a reference, but is still manufacturing evidence rather than proof of the population on the inspected unit.

The current main BOM contains known conflicts between those layers. Consequently no single grand total is presented as an audited as-built component count.

| Assembly / counting method | Grouped BOM rows | Total | Populated | Not mounted |
| --- | ---: | ---: | ---: | ---: |
| Main `BOM_R&D` quantity cells, excluding PCB | 271 | 1,176 | 212 rows / 983 units | 59 rows / 193 units |
| Main `BOM_R&D` explicit reference tokens | 271 | 1,187 | 994 tokens | 193 tokens |
| Connector-board `BOM_R&D`; quantity cells and references agree | 35 | 69 | 28 rows / 62 units | 7 rows / 7 units |

Sources: [main BOM](<../../hardware/1. BOM_RN_Board-DA/1.1 BOM_RN_Board-DA.XLSX>), sheets `Header`, `BOM_R&D` and `modifiche`; [connector-board BOM](<../../hardware/2. BOM-RN_CB-CB/2.1 BOM-RN_CB-CB.XLSX>), sheets `BOM_R&D` and `modifiche`.

The following main-carrier prefix table counts explicit reference tokens, including suffixed references such as `C150B` and `R252B`. It is a design-footprint inventory, not an as-built count:

| Prefix | Kind | Total | Populated | Not mounted |
| --- | --- | ---: | ---: | ---: |
| ANT | antenna | 6 | 4 | 2 |
| C | capacitor | 353 | 319 | 34 |
| D | diode/protection device | 26 | 21 | 5 |
| DL | RGB/indicator LED | 15 | 15 | 0 |
| FUS | fuse/polyfuse | 4 | 3 | 1 |
| J | connector/battery item | 47 | 34 | 13 |
| L | inductor/ferrite | 72 | 47 | 25 |
| Q | transistor/MOSFET | 61 | 58 | 3 |
| R | resistor | 530 | 422 | 108 |
| RL | relay | 2 | 2 | 0 |
| RT | thermistor | 1 | 1 | 0 |
| SW | switch/encoder | 3 | 3 | 0 |
| U | integrated circuit/module | 38 | 37 | 1 |
| X | crystal/oscillator | 4 | 4 | 0 |
| Z | module/mechanical item | 25 | 24 | 1 |
| **Total** |  | **1,187** | **994** | **193** |

`BOM_R&D` row 126 lists five fitted FDN336P references (`Q49,Q66,Q69,Q71,Q74`) but says Qty 4. Row 137 lists 51 fitted 10 kΩ references but says Qty 41. `BOM_XY` assigns an actual part record to every one of those 56 references, resolving the intended manufacturing population while leaving actual-unit population subject to physical confirmation. The workbook has additional quantity/reference irregularities at rows 40, 143, 189 and 193; they do not currently alter an architecture-critical active-device identity. Values, tolerances, packages and exact references remain in the workbook.

## Main-carrier active parts

| Reference | Part | Qty | Function / principal connection |
| --- | --- | ---: | --- |
| U1 | LTC2944 | 1 | I2C battery gas gauge |
| U2 | BQ24610 | 1 | 4-cell battery charger from the 24 V input |
| U3 | LM5121 | 1 | synchronous boost controller for the main high-voltage rail |
| U4 | LTC2955 | 1 | push-button on/off controller |
| U5 | TPS54561 | 1 | main 5 V buck converter |
| U6 | TPS54361 | 1 | main 3.3 V buck converter |
| U7, U8 | INA226 | 2 | I2C current/power monitors on 5 V and 3.3 V rails |
| U9 | TPS70933 | 1 | auxiliary 3.3 V LDO |
| U10 | SN74LVC1G126 | 1 | enabled single buffer |
| U11 | TPS3828-50 | 1 | voltage monitor/watchdog |
| U13, U19 | USB2514B | 2 | two four-port USB 2.0 high-speed hubs |
| U15, U23 | TPS2553 | 2 | current-limited switches for the two external USB-A sockets |
| U26 | Telit LE910V2 | 1 | cellular/4G modem; USB, UART, DVI audio and SIM |
| U27 | LM2596 adjustable | 1 | 3.8 V modem supply |
| U29 | TPS79901 | 1 | adjustable 200 mA display LDO |
| U31 | TPS65165 | 1 | TFT bias supply |
| U32 | MAX98089 | 1 | stereo audio codec, microphones and headphone output |
| U33 | TPA3116D2 | 1 | stereo class-D speaker amplifier |
| U35 | WL1837MOD | 1 | 2.4/5 GHz Wi-Fi, Bluetooth and BLE module |
| U38 | TPS62260 | 1 | 1.8 V buck converter |
| U44 | PCA9685 | 1 | I2C LED PWM controller |
| U45–U47, U59–U62, U65–U68 | SN74LV1T125 | 11 | single-channel buffers/level translation for UART/I2S/control paths |
| U69 | HV9967BMG-G | 1 | TFT backlight LED driver |
| U70 | TPS70612 | 1 | 1.2 V Keystone supply |
| Z23 | Keystone T4B-6D60CDB | 1 | DAB/DAB+/FM/RDS receiver module |

U12, an optional third TPS2553 USB power switch, is the only not-mounted `U` designator. Sources: main BOM `BOM_R&D` rows 211–232 and 272–275; [current schematic](<../../hardware/10. Board/10.4 rn_board.pdf>).

### Antennas and indicators

- ANT2 and ANT4 are populated 2J `2JE11` LTE antennas covering the BOM-stated 698–960 and 1700–2700 MHz ranges.
- ANT5 and ANT6 are populated 2J dual-band WLAN antennas. The BOM value and secondary part-number field say `2JE07d`, but the primary manufacturer-part-number field says `2JE07e`; the fitted suffix should be checked physically before ordering replacements.
- Alternative adhesive cellular ANT1/ANT3 and U.FL J10/J11/J23/J24 are not mounted.
- DL1–DL8 are eight populated RGB LEDs; DL9–DL15 are seven populated green LEDs.

Source: main BOM `BOM_R&D` rows 5–7, 74–77 and 82.

## Main-carrier connector population

| Reference(s) | Population | Purpose |
| --- | --- | --- |
| J1 | populated | 24 V input from RN_CB via CAB1 |
| J2 | populated | main battery: ground, positive, NTC |
| J3, J4, J7, J12, J15, J17, J20, J25, J45, J49, J55, J57, J58, J63 | populated | two-pin headers used by power, debug/test and local connections; interpret by schematic net, not connector number alone |
| J8 | populated | internal USB-A optical-drive port |
| J9 | not mounted | superseded USB DAB-stick option |
| J10, J11, J23, J24 | not mounted | alternative U.FL RF connectors |
| J13, J14 | not mounted | alternative display path |
| J18, J19 | populated | left/right electret microphones |
| J21, J22 | populated | right/left internal speakers |
| J26 | populated | 40-pin FFC to RN_CB |
| J33, J34 | populated | right/left external/panel speaker terminals |
| J35 | not mounted | 20-pin JTAG header footprint |
| J38 | populated | primary TFT connector |
| J39 | populated | touch connector |
| J41 | not mounted | optional coin-cell holder entry |
| J42, J43, J44 | populated | three 100-pin SoM stacking connectors |
| J46 | not mounted | alternative on-carrier micro-SIM socket |
| J47 | not mounted | two-pin option |
| J50 | not mounted | four-pin spare USB header |
| J51 | populated | VL1220/HFN 3 V, 7 mAh rechargeable coin cell assembly |
| J52 | `BOM_R&D` says NM; `BOM_XY` and the inspected unit show populated | four-pin UART4 console alternative; pin 1 carries `3V3_AUX` |
| J56 | populated | 24-pin DVP camera connector |
| J59, J60 | populated | two 32-pin Keystone board-to-board connectors |
| J62 | populated | six-pin FTDI 3.3 V TTL UART4 console connector |

Sources: main BOM `BOM_R&D` rows 78–96, 252–256 and 277; [connector sheet, p. 23](<../../hardware/10. Board/10.4 rn_board.pdf#page=23>).

The DA modification sheet records J52 as added but `NM`, while `BOM_XY` row 444 assigns it a fitted `M20-9990446`. It also records J62 as newly added and populated, J9/J35/J47/J50 as not mounted, and the Keystone interface/module as added. Sources: main BOM `modifiche` rows 25–35 and 84–87; `BOM_XY` row 444.

The table is a design/manufacturing baseline, not an assertion that every unit matches it. Photographs of the inspected unit show J52 populated, agreeing with `BOM_XY` and contradicting the `NM` value in `BOM_R&D`. J62 is populated as documented and has produced a successful 115200 8N1 boot capture. See [unit photo inspection](unit-photo-inspection-2026-09-02.md) and [runtime baseline](runtime-baseline.md).

## Connector-board contents

The connector board is mostly passive routing plus one storage bridge:

| Reference | Part/function | Population |
| --- | --- | --- |
| A1 | PCB `10401b-02` | present |
| J1, J2 | USB 2.0 type-A sockets | populated |
| J3 | 40-pin FFC to the main carrier | populated |
| J5 | two-pin power lead to main carrier | populated |
| J6 | 2.5 mm-centre DC jack | populated |
| J7 | push-push microSD socket | populated |
| J8 | 3.5 mm audio jack | populated |
| J9 | micro-SIM socket | populated |
| U3 | Microchip USB2244 USB-to-SD/MMC bridge | populated |
| X1 | 24 MHz crystal | populated |

It also has 52 populated passive/protection designators (22 capacitors, 18 resistors, 7 diodes/protection devices and 5 inductors/ferrites) plus seven explicitly not-mounted options (5 resistors, 1 protection device and 1 LED). Source: connector-board BOM `BOM_R&D`, especially rows 5 and 18–40; [RN_CB schematic](<../../hardware/10. Board/10.6 rn_cb.pdf>).

## Battery pack

The battery specification defines a 4S1P pack using LG 18650 Li-ion cells, nominal capacity 3.2 Ah, with a protection circuit and NTC. Maximum textual dimensions are 83 × 70 × 23 mm and all three leads are 250 mm. Connector J2 is:

| Pin | Wire | Function |
| ---: | --- | --- |
| 1 | black, 20 AWG | ground |
| 2 | red, 20 AWG | battery positive |
| 3 | blue, 20 AWG | NTC |

Source: [battery specification](<../../hardware/10. Board/10.1 10401-BATTERY-AD.XLSX>), worksheet `NS12`. The embedded pack drawing was also inspected; the textual 23 mm maximum is retained because the artwork's local dimension annotation is visually ambiguous.

## Seven specified harnesses

| Cable | From → to | Length | Conductors/polarity |
| --- | --- | ---: | --- |
| CAB1 | main J1 → RN_CB J5 | 350 mm | red: main pin 2 → RN_CB pin 2; black: main pin 3 → RN_CB pin 1; main J1 pins 1 and 4 marked not mounted in the cable specification |
| CAB2 | main J21 → right speaker `L501.17.0969` | 600 mm | black −, white + |
| CAB3 | main J22 → left speaker `L501.17.0969` | 500 mm | black −, white + |
| CAB4 | main J33 → right panel terminal `RS 392-677` / `L501.17.1202` | 700 mm | white +, black −; middle position unused |
| CAB5 | main J34 → left panel terminal `RS 392-677` / `L501.17.1202` | 80 mm | white +, black −; middle position unused |
| CAB6 | main J18 → left MIC1, CUI `CMC-6036-40T` / `L501.17.1595` | 130 mm | black −, red + |
| CAB7 | main J19 → MIC2, same microphone; probably right side | 650 mm | black −, red + |

Source: [cable specification](<../../hardware/10. Board/10.2 10401-CAB-BC_specifica.XLSX>), worksheet `NS12`. Its embedded microphone polarity drawing was visually inspected.

The cable sheet labels CAB6 `Microfono1 (SX)` (left) but labels CAB7 `Microfono2 (RX)`, rather than the expected Italian abbreviation `DX` for right. The asymmetric 130 mm/650 mm lengths support CAB7 being the opposite/right microphone, but its side remains an inference until the physical harness is traced.

## Off-board parts confirmed only by interface or mechanics

The retained BOMs cover the two PCBs, battery and cable set; they are not a complete purchasing BOM for the whole enclosure. The following are physically intended but lack an exact production manufacturer/model in the retained records:

- exact i.MX6 SoM, RAM and eMMC purchasing part numbers (the inspected unit's runtime identity/capacity is partly established separately);
- primary TFT/touch panel (electrical source identifiers exist, but the fitted label is needed);
- parallel DVP camera;
- USB optical drive;
- exact internal speaker electrical specification;
- external 24 V power adapter.

Mechanical drawings confirm a DVD panel/frame/cover, fixing kit, speaker grilles, handle, illuminated disc, spacer pin and knob. See [`hardware/6. Meccanica/`](<../../hardware/6. Meccanica/>). `6.1 3D_finale.pdf` contains interactive 3D content that the PDF renderer did not reproduce as a conventional page, so it was not used for component claims.

## Revision trap: obsolete populated parts

The older RN_BOARD_02_7 BOM and schematic include an RJ45 MagJack, HDMI, mini-PCIe and a USB DAB device. They are not in the current DA BOM. Treat [the old BOM](<../../hardware/7. RN_BOARD_02_7/7.1 BOM-RN_BOARD_02_7_r1_2.xlsx>) and [old schematic](<../../hardware/7. RN_BOARD_02_7/7.4 rn_board_02_7.pdf>) only as change history.
