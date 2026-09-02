# Evidence, contradictions and open questions

## Verification performed

### Hardware revisions and integrity

- `hardware/10. Board/10.3 RN_BOARD.DSN` and `hardware/9. Schemi_Elettrici/9.1 RN_BOARD.DSN` have the same SHA-256: `C776F34172AF537298669A51C25918CCEDB0F9C76F8CD1DFF201720F20286DB0`.
- The corresponding main PDFs are also identical: `93A4E12CB4F6FA0C68B5C35E45CAC20C2DC0041B8860FD6ED78EE50D97A45485`.
- The two current RN_CB DSNs are identical: `FD0C39570BE9A768C148F980F8D7D3CC4D9F9B4EF07D5756FA9E53B9F5863AF4`.
- The two current RN_CB PDFs are identical: `91F35D5523F1C9181604171CAB5ABEF6CE011FBE83C3D1BBEB82D902C076CC54`.

This proves folders 9 and 10 do not represent competing current schematic revisions. The DA/CB BOM headers and schematic title blocks establish the September 2018 baseline described in [the research index](README.md#production-baseline).

The retained [original DVD checksum catalogue](../original-dvd-checksum.pdf) was independently checked against the local files. These MD5 values match exactly:

| Artifact | Verified MD5 |
| --- | --- |
| main DA BOM | `40B9E6039E8D6ABEE8CA08C8BBD26F10` |
| connector-board CB BOM | `2326EC976D9CB2842623B21C4BF4C5E2` |
| battery AD workbook | `A5A4D48F597E61A3597A9B7288F4ADFE` |
| cable BC workbook | `BE40ADF442F6DAB5CD404813C18E0187` |
| current main schematic PDF | `AFC36C78711B4C503A2712D9EC34BDF5` |
| current RN_CB schematic PDF | `E723CF19287C3A9000FAE59133D7E6E1` |
| encrypted production image | `2F245CFF22798A844370220DC31AD5C1` |
| Oceanus binary | `92A80E9B48A1DD18F83DF3F6CADB159A` |
| Oceanus configuration | `E29C5CF88ADA6DCC48D12B5FDEE5A2EC` |

MD5 here is catalogue identity evidence, not a recommendation to use MD5 for modern security.

### PDFs and schematics

The current and old main/connector schematics were text-extracted and every page was rendered for visual inspection: current RN_BOARD 25 pages, current RN_CB 3, old RN_BOARD_02_7 25, and old RN_CB v1 1. The 18-page main and 11-page connector-board fabrication drawings, both assembly drawings, and ten conventional mechanical drawing PDFs were also rendered and inspected.

All algorithm, technical and PDF presentation documents were extracted and rendered: 168 pages across `docs/algorithms/`, `docs/technical/` and the PDF files in `docs/presentations/`. These establish historical requirements and product behavior, but later electrical evidence controls hardware-population claims.

The interactive content in `hardware/6. Meccanica/6.1 3D_finale.pdf` did not render as an ordinary page and was not used for dimensional/component conclusions. Legacy presentation videos were inventoried but no media decoder was available in this environment; they are feature demonstrations, not BOM/schematic evidence.

### Workbooks

All six retained XLSX files were read as OOXML, with values, formulas, designators, population flags and modification sheets extracted:

- current main and connector-board BOMs;
- battery and seven-harness specifications;
- old main and old connector-board BOMs.

The embedded battery photograph/dimension drawing and microphone polarity drawing were separately decoded and inspected. A native Excel/LibreOffice workbook renderer was unavailable, so verification used workbook XML, embedded media and the reference-level `BOM_XY` placement records. The connector-board quantity and reference totals reconcile at 69. The main workbook does not have one valid grand placement total: `BOM_R&D` gives 1,176 quantity units but 1,187 explicit reference tokens. [BOM and cabling](bom-and-cabling.md#how-the-boms-were-accounted) records both bases and the affected rows.

### Firmware

- The production i.MX6DL DTB was structurally decoded and its nodes/properties traced to schematic interfaces.
- The exact recovered working-radio, installed rescue and active normal DTB copies were also decompiled with DTC 1.7.0 and compared against the retained production DTB. Sizes, hashes, property-level conflicts and required resolving observations are recorded in [the DTB evidence matrix](dtb-evidence-matrix.md).
- The production U-Boot binary was extracted from the retained ZIP and searched with byte offsets, not inferred from generic i.MX defaults.
- The production updater was decrypted only for local, read-only inspection with retained production material. Its tar/EXT4 structure and shell scripts were read. No key or decrypted payload is part of these notes.
- `docs/original-readme.docx` was checked at OOXML level and contains only an empty paragraph; it holds no missing instructions or hidden inventory.

During the original repository-only audit, no firmware was executed, no storage was written, and no radio was connected. That sentence describes the audit stage only. The inspected unit was subsequently photographed and observed through J62 on 2026-09-02. The first raw serial capture remains outside Git; its hash and scrubbed results are in [runtime-baseline.md](runtime-baseline.md). No storage-writing command was issued in that captured session.

The two Linux kernels/DTBs present on the unit are custom experimental images installed for Wi-Fi/module-path debugging. They may contain faults and are not the final Linux choice. Runtime detections from them can corroborate hardware, but their missing devices, failed probes, memory limit and UART aliasing cannot by themselves establish hardware absence or define the future architecture.

### Linux 6.6.142 source provenance

All three authorized locations were inventoried with ignored/hidden files included. No Linux 6.6 top-level source `Makefile`, `linux-6.6.142` source tree or source archive was found. Exact rescue and active-normal binaries were hash-correlated with their off-unit installation evidence. Their embedded `IKCONFIG` payloads hash exactly to the two saved configs, proving config provenance and Arm GNU 14.3.1/binutils 2.44 identity. The old repository's wrappers, historical DTS and later patches are partial build evidence only: required source/tool binaries and the transitive include graph are absent, and a current same-config production rebuild does not hash to the active kernel. Full evidence is in [kernel-source-provenance.md](kernel-source-provenance.md).

## Conclusions by confidence

| Conclusion | Confidence | Why |
| --- | --- | --- |
| J62 is the intended 3.3 V TTL UART4 console | High | explicit FTDI schematic annotation, populated BOM row, U-Boot/DTB console agreement |
| Console is `115200 8N1` on physical UART4 at `0x021f0000` | High | schematic, production firmware and successful unit capture agree; Linux suffix depends on the active DTB aliases |
| J52 carries 3.3 V on pin 1 and is populated on the inspected unit | High | schematic establishes the nets; `BOM_R&D` says NM, `BOM_XY` assigns a fitted part, and the unit photograph agrees with `BOM_XY` |
| External USB-A sockets and DVD J8 are downstream host ports | High | two hub schematics, RN_CB routing, BOM and host-mode DTB agree |
| Retained production and installed development U-Boot environments describe a USB partition 2 EXT4 alternate boot | High as captured configuration; unverified as operation | both environments contain the essential load/boot variables, but no USB enumeration, socket mapping or alternate boot has been attempted |
| Production USB package overwrites eMMC partitions | High | decoded package scripts contain explicit raw `dd` targets |
| Current carrier has no complete Ethernet port | High | current BOM/schematic versus old revision comparison |
| The inspected unit is i.MX6 DualLite revision 1.3 and reports 2 GiB RAM | High as runtime identity | installed U-Boot and rescue kernel agree; the current normal DTB exposes only 1 GiB, which remains a documented discrepancy |
| The inspected unit has a 7.28-GiB `8GSD4R` eMMC exposed as `mmcblk2` | High as runtime identity | both captured kernels enumerate the device, its boot areas, RPMB and partition set; exact package/vendor decoding remains pending |
| PCA9685 U44 individual I2C address is `0x60`, not DTB `0x70` | High as design correction | current schematic/BOM straps set A5 high and A0-A4 low; the [NXP data sheet](https://www.nxp.com/docs/en/data-sheet/PCA9685.pdf), sections 7.1.1-7.1.2, defines `0x70` as the default all-call address; the normal probe at `0x70` failed |
| SW3/MUTE triggers automatic USB recovery | Medium-low | historical procedure plus U-Boot button strings; no current source/live test |
| TP104–TP111 are probably PHY-side Gigabit Ethernet MDI pairs | Medium-high | the same net names route directly to integrated-magnetics J30 in old sheet 24; SoM schematic/live test absent |
| Ordinary headers or flying wires will provide reliable Ethernet | Low | old design used a Gigabit MagJack and routed four differential pairs; present pad geometry and signal integrity are unverified |

## Contradictions and traps kept visible

### Old and current carrier hardware

The most consequential trap is copying revision 02_7 hardware into revision 04_00_04. RJ45, HDMI, mini-PCIe, the second internal USB-A port and the USB DAB module appear in the old sources. The current carrier replaces DAB with Keystone and omits those other populated circuits. See [Hardware map — historical hardware](hardware-map.md#historical-hardware-that-is-not-on-the-current-carrier).

### “USB OTG 2” label versus electrical topology

The RN_CB connector is labelled OTG, but it is downstream of USB2514B U19 and a TPS2553 VBUS switch. The DTB sets the parent controller to host. It is an external host socket in this design, not demonstrated USB-device recovery access.

### UART numbering

The schematic's UART4 console and the retained production DTB correspond to Linux `ttymxc3`. Oceanus uses `ttymxc4`, corresponding to a different UART used in the application/radio area. Linux suffixes are assigned through DT aliases, not directly from the hardware instance number. This matters on the inspected unit: its custom rescue DTB correctly exposes J62 as `ttymxc3`, while its custom normal DTB exposes the same `0x021f0000` UART as `ttymxc0` even though the command line still says `console=ttymxc3`. That is a real active-DTB mismatch, not the older false disagreement between UART4 and zero-based numbering.

### Generic SoM device tree versus populated carrier

The DTB enables FEC Ethernet and contains HDMI-related and SGTL5000 audio nodes. The current carrier has no HDMI connector and uses a MAX98089 codec. This suggests the DTB contains generic SoM capabilities or inherited nodes; enabled status cannot be used as a carrier population list.

### Requirements versus later production evidence

The 2016 requirements document names a 6-inch touch display, 5 Mpx webcam, two microSD slots and 50 W/102 dB speakers. The 2018 BOM/schematic is later and documents one external microSD bridge, primary display source annotations and interfaces without exact fitted camera/speaker models. Requirements are product intent, not as-built proof. [Requirements, p. 7](<../technical/12.1 RADIONOV_ADD_1.0.pdf#page=7>).

### Board naming and dimensions

- Main fabrication cover: 266 × 118 mm; schematic mechanics sheet: 266 × 104 mm.
- Connector-board schematic/BOM item: `10401b-02`; fabrication package/drawing name: RN_CB_V3 / `10401B-03`.
- The RN_BOARD V4 fabrication package contains a Gerber-folder design file named `PCB_RN_BOARD_02.dsn`; its stale-looking filename is not used in place of the current `RN_BOARD.DSN` revision `04_00_04`.
- Main BOM row 7 identifies populated WLAN antennas as `2JE07d` in the value/secondary part-number fields but `2JE07e` in the primary manufacturer-part-number field.
- The harness workbook calls CAB6 microphone 1 `SX` (left) but CAB7 microphone 2 `RX`, not the normal `DX` abbreviation for right; CAB7's physical side is probable, not confirmed.

None of these discrepancies changes the established functional topology, but none should be silently resolved when fabricating fixtures, boards or replacement antenna assemblies.

### BOM quantity, placement and actual-unit population

The main DA workbook contains three evidence layers which are now kept separate. `BOM_R&D` quantity cells describe grouped purchasing totals; its explicit reference strings describe designed footprints; `BOM_XY` gives reference-level manufacturing placement output. Rows 126 and 137 under-count fitted references by 1 and 10 respectively, while `BOM_XY` assigns parts to all of them. J52 is the opposite kind of conflict: `BOM_R&D`/`modifiche` says NM, `BOM_XY` assigns a fitted part, and the inspected unit is physically populated. Neither worksheet alone proves actual-unit population.

### “EXT4 USB update”

The phrase merges two paths. U-Boot's alternate boot requires partition 2 EXT4. The running production updater auto-mounts partition 1, reads an encrypted file, and only then loop-mounts an inner EXT4 image before overwriting eMMC. See [Access paths — two USB mechanisms](access-paths.md#two-different-usb-bootupdate-mechanisms).

## Unknowns that require the physical unit or missing source

1. Exact SoM schematic, PCB revision, RAM/eMMC package decoding and Ethernet PHY identity. CPU type/revision and runtime-reported RAM capacity are now known.
2. Whether the current unit still has exactly the preserved working-radio partition table and non-p4 contents. The offline working-radio acquisition now supplies exact image size/hash, MBR/EBR offsets, filesystem identities and critical boot-artifact hashes, but the live modified unit has not been compared byte-for-byte and its RPMB was never captured.
3. Actual display, camera and optical-drive labels. The speaker label and normal-DTB touchscreen response are partly established, but model/functionality remain incomplete.
4. Which external/internal socket the installed development U-Boot enumerates as `usb 0`, whether its configured USB partition 2 path works, and which Linux block device that media becomes. Snapshot 2 confirms the variables exist but does not execute them.
5. Whether the current SW3/MUTE state invokes `recovery_cmd` on this U-Boot build.
6. Exact fitted Ethernet PHY, its strap/center-tap requirements, and whether a purpose-built TP102–TP111-to-MagJack adapter can negotiate a stable link.
7. Electrical documentation or measurement of the Prolific cable's TX voltage. J62 pin 1 and the working black/green/white mapping are now physically established for this unit/cable pair.
8. Linux console authentication and root-shell availability. Exact off-unit copies and provenance are now recorded for the rescue and normal kernel/DTB/initramfs payloads, but their hashes were not read directly from the radio. A missed-interrupt attempt confirms a working display and responding touchscreen but not console login or root access.
9. Whether a USB-Ethernet chipset already present to the user has a driver in the installed or future test kernel.

## Simplest useful next investigation

Continue offline. Do not boot the installed normal system again merely to inventory it because its command line requests p4 read-write.

1. Obtain only the row-specific label/connector photographs requested in [the DTB evidence matrix](dtb-evidence-matrix.md#targeted-photographs-still-needed), without moving powered wiring or altering J55.
2. Reacquire and hash the exact Linux source/tool inputs identified in [the provenance audit](kernel-source-provenance.md#reproducibility-gate) so binding-schema checks and reproducible DTB builds are meaningful.
3. Review [minimal-dtb-requirements.md](minimal-dtb-requirements.md); do not create a deployable DTS until its offline source/schema gates pass.
4. Review [ram-rescue-requirements.md](ram-rescue-requirements.md); do not build or boot it until its reproducibility, fail-closed and disposable-media gates pass.
5. Review the boot command and expected failure/exit paths before any on-unit session. Keep USB enumeration and U-Boot MMC inventory as separately approved sessions if later needed.

The three-repeat cold-boot criterion remains useful, but it is deferred until a non-persistent Linux path exists. `saveenv`, recovery/update variables, erase/write/partitioning commands, fastboot and unreviewed GPIO/regulator operations remain prohibited.

## Not yet verified

- No electrical waveform or voltage measurement of the serial adapter, although a working serial boot capture exists.
- No U-Boot USB enumeration or alternate USB boot. Snapshot 2 confirms the installed variables only; Linux has enumerated both carrier USB2514B hubs.
- No recorded continuity measurement; J62 pin 1 was identified from its physical dot and a previously working cable arrangement.
- The working-radio user-area image is structurally verified offline, but restoration has not been tested, boot0/boot1 are separate all-zero captures, RPMB is absent, and no live comparison proves that every current non-p4 byte is unchanged.
- No Ethernet electrical measurement.
- No native visual render of the XLSX sheets.
- No interactive rendering of the 3D PDF or decoding of historical presentation videos.

[Access paths](access-paths.md) now contains both the original sourced bench plan and the successful unit-specific J62 results. Interactive U-Boot is functionally verified; an interactive Linux root shell, alternate USB boot and recovery remain unverified.
