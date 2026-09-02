# Radio4G hardware discovery

This directory is the readable map of the retained Radio4G engineering evidence. It describes the hardware as documented; it does not authorize flashing, rewiring, or selecting a replacement Linux stack.

## Immediate answers

1. **Use J62 first.** It is a populated six-pin connector explicitly designed for an FTDI `TTL-232R-3V3` cable. It carries the i.MX6 UART4 boot console at `0x021f0000` and 115200 8N1. The retained production and custom rescue DTBs call it `ttymxc3`; the experimental normal DTB currently misaliases the same UART as `ttymxc0` while requesting `ttymxc3`. The inspected unit has produced successful receive captures and an interactive U-Boot exchange using the established three-wire cable. Never connect an adapter power pin. See [Access paths](access-paths.md#recommended-first-access-j62-console).
2. **J52 is useful, but second choice.** It exposes the same UART4 and its pin 1 is `3V3_AUX`, so leaving that pin disconnected is important. Main-BOM worksheet `BOM_R&D` marks it `NM`, while the same workbook's `BOM_XY` placement sheet assigns it a fitted part and the inspected unit has it populated. See the unit photo inspection.
3. **The USB lead/dongle at the optical drive is a normal downstream host connection.** J8 is the populated DVD USB-A port behind hub U13. It can probably host another USB device after the `DVD_EN` power switch is enabled, but the two USB-A sockets on the connector board are easier. None is documented as a direct i.MX USB-device recovery port.
4. **Both the retained production environment and the captured installed development environment describe a USB alternate boot.** The installed variables use `ext4load` on USB device 0, partition 2, for `/boot/uImage` and `/boot/imx6dl-lnk001.dtb`, with `/dev/sdb2` as root. This is confirmed configuration, not a verified working path: USB enumeration, socket mapping and boot success remain untested.
5. **The production update package is not an access mechanism or a generic “BIOS updater.”** This radio uses U-Boot. The outer USB filesystem is not required to be EXT4. The updater looks for an encrypted, exactly named package on partition 1; its decrypted payload contains an EXT4 image and scripts which overwrite several eMMC partitions, but the inspected current package does not flash U-Boot itself. Do not test it casually.
6. **Current hardware has no ready-to-use Ethernet connector.** The carrier retains link/LED test points and four probable PHY-side MDI pairs at TP102–TP111, but the older revision's integrated-magnetics RJ45 circuit was removed. A purpose-built MagJack adapter may be feasible; ordinary pin headers and loose wires are not an adequate Gigabit-Ethernet implementation. A supported USB-Ethernet adapter remains the simpler initial option.
7. **The active Linux 6.6.142 binaries have exact off-unit copies and exact saved configs, but no reproducible source tree in the authorized locations.** Read-only `IKCONFIG` extraction proves that the retained rescue and production configs exactly match their respective kernels. The kernel source/archive, toolchain binaries, host tools and complete include graph are absent, so schema validation and hash-reproducing rebuilds remain blocked. See [Linux source, binding and driver audit](kernel-source-provenance.md).

## Research notes

- [Hardware map](hardware-map.md) — boards, power tree, processing module, radios, audio, display, controls, storage, buses, connectors and schematic-page index.
- [BOM and cabling](bom-and-cabling.md) — accounted BOM populations, active parts, not-mounted options, battery and every specified harness.
- [Access paths](access-paths.md) — safe console pinout, USB topology, alternate boot, destructive updater and Ethernet assessment.
- [Evidence and open questions](evidence-and-open-questions.md) — revision control, verification performed, contradictions, confidence and the next useful observations.
- [Unit photo inspection, 2026-09-02](unit-photo-inspection-2026-09-02.md) - as-built observations for the inspected unit, including J62/J52/J55 findings.
- [Runtime baseline](runtime-baseline.md) - scrubbed serial snapshots, detected hardware, boot flow, failures, contradictions and raw-capture hashes.
- [DTB evidence matrix](dtb-evidence-matrix.md) - property-by-property comparison of the retained production, recovered working-radio, rescue and active normal DTBs against design, physical and runtime evidence.
- [Peripheral verification matrix](peripheral-matrix.md) - staged progress from design confirmation through repeatable control, without treating DTB presence as functional proof.
- [Linux source, binding and driver audit](kernel-source-provenance.md) - exact artifact/config correlation, candidate build provenance, missing inputs and per-block Linux 6.6 support audit.
- [Minimal DTB requirements](minimal-dtb-requirements.md) - evidence classifications and scope for a future UART-only, RAM-first device tree; not a selected DTS.
- [Inert RAM-rescue requirements](ram-rescue-requirements.md) - fail-closed, reproducible, RAM-only investigation environment and eMMC read-only policy; not an implemented image.

## Evidence labels

Architecture claims use four independent evidence layers. **Design intent** comes from the current schematic and electrical netlist. **Manufacturing placement** comes from reference-level BOM/placement data and may contradict a stale quantity or `NM` field. **Actual-unit population** requires a photograph, marking or direct inspection of the specific radio. **Runtime behavior** requires captured command or kernel output and proves only the observed path. Firmware and DTBs are software descriptions; they do not by themselves prove carrier population. When layers disagree, the disagreement remains explicit rather than being silently resolved.

## Production baseline

The baseline used throughout the design-evidence notes is:

| Assembly        | Authoritative design evidence                                                                                                         | Revision/date                                            | Fabrication evidence                                                                                                            |
| --------------- | ------------------------------------------------------------------------------------------------------------------------------------- | -------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------- |
| Main carrier    | [RN_BOARD schematic](<../../hardware/10. Board/10.4 rn_board.pdf>), [BOM](<../../hardware/1. BOM_RN_Board-DA/1.1 BOM_RN_Board-DA.XLSX>) | design`04_00_04`, 17 Sep 2018; BOM `DA`, 18 Sep 2018 | [RN_BOARD V4 fabrication drawing](<../../hardware/3. DOC_17LK10401B_RN_BOARD_V4/3.1 DOC_17LK10401B_RN_BOARD_V4/RN_BOARD_V4.pdf>) |
| Connector board | [RN_CB schematic](<../../hardware/10. Board/10.6 rn_cb.pdf>), [BOM](<../../hardware/2. BOM-RN_CB-CB/2.1 BOM-RN_CB-CB.XLSX>)             | design`03_00_05`, 17 Sep 2018; BOM `CB`, 17 Sep 2018 | [RN_CB fabrication drawing](<../../hardware/4. DOC_17LK10401B_RN_CB_V3/10401B-03.pdf>)                                           |
| Battery         | [battery specification](<../../hardware/10. Board/10.1 10401-BATTERY-AD.XLSX>)                                                         | `AD`, 5 Sep 2018                                       | specification and embedded pack drawing                                                                                         |
| Harnesses       | [cable specification](<../../hardware/10. Board/10.2 10401-CAB-BC_specifica.XLSX>)                                                     | `BC`, 29 Aug 2018                                      | seven cable definitions                                                                                                         |

The copies under `hardware/9. Schemi_Elettrici/` are byte-identical to the corresponding `hardware/10. Board/` DSN and PDF files. The older `hardware/7. RN_BOARD_02_7/` and `hardware/8. RN_CB_v1_0/` files are retained only to explain revision changes; they are not evidence that an RJ45, HDMI, mini-PCIe socket or USB DAB stick exists on the production board.

## Reading conventions

- **Confirmed** means directly supported by the current schematic/BOM, fabrication evidence, or a specific firmware artifact.
- **Corroborated** means two independent evidence types agree, for example schematic nets plus U-Boot console settings.
- **Inference** means the evidence strongly suggests a conclusion but a missing SoM schematic or physical observation prevents confirmation.
- **Historical** means a requirement, concept, manual, presentation, old board revision or obsolete Android behavior.
- **Unknown** means the retained evidence does not answer the question.

Component population follows the BOM literally: `NM(...)` means a footprint or option exists but is not fitted in the documented build. A device-tree node marked enabled is not, by itself, evidence that the production carrier has the matching connector or component.

## Scope and safety

The initial document/firmware audit did not power, probe, flash or alter a radio. Subsequent unit-specific observations are explicitly dated in the photo inspection and runtime baseline. The first serial capture was observational and did not flash storage. Decrypted temporary update content, raw unit logs, unique identifiers and encryption material are not retained in Git.
