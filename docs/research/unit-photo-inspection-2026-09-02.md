# Radio4G unit photo inspection - 2026-09-02

## Scope and evidence rules

This note records observations from twelve user-supplied photographs of the open radio, taken on 2026-09-02. The photographs show the component side of the main carrier and the installed modules, speakers and some cabling. They do not show the PCB underside, connector-board USB hub, optical drive, display face, or every cable endpoint.

The photographs were inspected in place and were not copied into the repository. Image numbers below refer to their order in the user submission. A photograph can confirm visible population and markings, but it cannot establish electrical function, hidden routing, continuity, supply voltage, firmware state or the identity of an obscured component.

States used here follow [evidence_to_linux_plan.md](evidence_to_linux_plan.md). `physically-confirmed` means visible on this particular unit; it does not mean functionally verified.

## Unit identity and overall condition

| Observation | State | Confidence | Photo evidence / limits |
| --- | --- | --- | --- |
| The carrier silkscreen reads `RN_BOARD_04`. | physically-confirmed | high | Image 9. This agrees with the current v4 design package. |
| A unit/board identifier is visible on the label. | physically-confirmed | high | Images 1 and 6. The exact identifier is retained with the off-repository photographs, not in Git; its manufacturing meaning is not documented here. |
| The PCB carries `94V-0` and lead-free/RoHS-style marks. | physically-confirmed | high | Images 1-3. `94V-0` is a flammability marking, not a board revision. |
| The main carrier is installed in a red enclosure with the photographed component side facing outward. | physically-confirmed | high | Image 1. |
| No obvious burnt area, fractured PCB or heavily corroded region is visible in the supplied views. | physically-confirmed | medium | All images. This is not an electrical health assessment; large areas are obscured. |
| The PCB underside, connector board, USB rear hub and optical drive are not covered by this set. | unknown | high | Scope statement from the user and photographic coverage. Their absence from the images must not be recorded as absence from the radio. |

## Serial-access findings

### Connector population and location

- J62 is physically populated with a six-position staggered/alternating-pin male header. It is beside the coin cell, immediately to the left of J52 in images 4-6. The footprint data likewise shows pins 1-6 alternating between two lateral positions rather than forming an ordinary straight 1x6 row. This confirms that the preferred console connector is accessible on this unit, but a generic straight 1x6 plug must not be forced onto it.
- J52 is also physically populated with a four-position single-row male header beside J62. This contradicts `BOM_R&D`/`modifiche`, which say NM, but agrees with the same workbook's `BOM_XY` placement record. The photograph remains the controlling population evidence for the inspected unit.
- J35, labelled `JTAG`, is an unpopulated pad array above the SoM. It is not the recommended first-access route.
- J50, labelled `AUX UARTS`, is an unpopulated footprint below the SoM. It must not be confused with the documented UART4 console on J62/J52.
- The populated headers around J62/J52 are close to the coin-cell holder, the SoM edge and nearby components. Individually insulated female jumper sockets are preferable to a loose unkeyed multiway plug during first access.

### What the photographs do and do not resolve

The six electrical positions of J62 remain those established from the current schematic and firmware evidence in [access-paths.md](access-paths.md):

| J62 pin | Board signal | First-access use |
| ---: | --- | --- |
| 1 | GND | adapter GND |
| 2 | no connection | leave open |
| 3 | no connection | leave open |
| 4 | `UART4_RX` | adapter TXD, only after the adapter and passive test pass |
| 5 | `UART4_TX` | adapter RXD |
| 6 | no connection | leave open |

The submitted photographs did not unambiguously expose a pin-1 numeral or square PCB pad. During direct inspection, the user subsequently identified the small pin-1 dot repeated beside the board connectors and confirmed the dot at J62. This resolves the connector orientation for the unit: the J62 pin beside the dot is pin 1, and numbering follows the staggered sequence through pin 6. A continuity check remains a valuable independent confirmation. The current layout/netlist connects both J8 USB-A shell mounting contacts (`H1` and `H2`) directly to board ground, so the metal outer shell of the populated J8 receptacle is a documented accessible ground reference. Of J62's six pins, only pin 1 is connected to ground; pins 2, 3 and 6 are unconnected and pins 4 and 5 are UART signals.

J52 remains a less safe alternative because its documented pin 1 carries `3V3_AUX`. Its physical population on this unit does not change that warning.

### Prolific adapter boundary

`Prolific` identifies a USB-UART chip/vendor family, not the electrical interface of the complete cable. Prolific-based products exist with different connectors, signal levels and wire assignments. A product described merely as a "Prolific serial TTL converter" is not yet sufficiently identified for connection.

Before it is attached, record:

- exact product or module model and PCB/cable markings;
- USB VID/PID and the Windows COM port;
- authoritative confirmation that its UART I/O is 3.3-V TTL (not RS-232 and not 5-V TTL);
- the adapter's own GND, RXD and TXD pin/wire mapping;
- preferably, measured TXD idle voltage relative to adapter GND.

Do not infer voltage from a PL2303-family USB identifier alone: that identifies the USB bridge, not necessarily any level shifter fitted after it. Never connect the adapter supply pin to J62.

### Historical working cable connection

The user subsequently supplied a photograph of this Prolific four-wire cable connected during an earlier successful serial session and confirmed that black was on J62 pin 1. The photograph shows only black, white and green in use; red is unused. This prior working configuration agrees with the board mapping and the common mapping of this cable:

| Cable wire | Adapter function | J62 connection |
| --- | --- | --- |
| black | GND | pin 1, GND |
| green | TXD | pin 4, board `UART4_RX` |
| white | RXD | pin 5, board `UART4_TX` |
| red | adapter supply output | leave disconnected and insulated |

This is direct unit/cable history rather than a conclusion based only on wire colour. It supports reproducing the three-wire connection. It does not authorize connecting the red supply wire.

## Visible compute and module population

| Item | Visible observation | State / interpretation |
| --- | --- | --- |
| Leila SoM | A black module marked `LEILA` is fitted to the carrier. Its processor is covered by a black heatsink. | physically-confirmed; exact CPU marking remains hidden |
| SoM memory | Two Samsung packages marked approximately `K4B4G1646...` are visible beside the heatsink. | physically-confirmed markings; installed U-Boot and the custom rescue kernel subsequently report 2 GiB, but exact package decoding/hidden population remains incomplete |
| SoM storage candidate | A Samsung package marked approximately `KLM8G1GESD B04P` is visible on the SoM. | physically-confirmed approximate marking; both captured kernels subsequently detect a 7.28-GiB `8GSD4R` eMMC |
| SoM connectors | The module is seated on the carrier and mechanically retained by at least one visible mounting screw/standoff. | physically-confirmed; connector integrity is not electrically verified |
| Keystone module | A daughterboard marked `Keystone Semiconductor`, with controller marking `K61100C`, is installed on the carrier connectors. | physically-confirmed |
| Keystone label | The shield label identifies a `T4B-6D60CDB-1.2`; a second unit-specific marking is retained only with the off-repository photographs. | physically-confirmed; this is the strongest unit-specific DAB-module identification in the photographs |
| Keystone antenna lead | A coaxial lead is attached at the module's `CON2` end. | physically-confirmed; destination and RF performance are not shown/tested |
| J55 | The user reports that the two-pin J55 header is populated and shorted by a shunt. | physically-confirmed by direct unit observation; the shunt itself is not unambiguous in the supplied photo angles |
| J46 | The large outlined J46 position is not populated. | physically-confirmed for the visible side; its intended function should be taken from design evidence, not inferred from shape |
| Coin cell | A Panasonic coin cell is installed in holder J51; `VL2020` appears visible. | physically-confirmed approximate marking; charge and health unknown |

## Visible interfaces, peripherals and cabling

- One carrier USB-A receptacle at J8 is populated (images 1, 7, 8 and 10-12). Nothing is inserted in it in the photographs.
- Multiple display/camera-labelled FFC areas are visible. At least two flexible cables are attached in the photographed lower-edge area, including the connector labelled `J38 DISPLAY 1`; the exact endpoint and function of every ribbon cannot be established without following the cables.
- The carrier has a visible `MIPI CAM` area and related connectors/jumpers. A connector or ribbon near that label does not prove that a camera module is installed or functional.
- J26, labelled `CONNECTOR BOARD`, is visible without its mating cable in these views. The separately omitted connector board cannot be assessed from these photographs.
- Two large K-array loudspeakers are installed. Their labels visibly include `2000905`, `16 ohm`, `10818`, `Made in Italy`, and `www.k-array.com` (image 1). Both are wired, but coil continuity, polarity and operation were not tested.
- Two spring-clip speaker terminal assemblies and associated wiring are installed on the carrier (image 1).
- A telescopic rod antenna is physically present along the enclosure edge (image 1). Its electrical endpoint and function are not traceable from these views.
- The `BATTERY`-labelled connector area is populated with wiring, and a nearby `+24` marking/connector is visible (images 1, 9 and 11). Cable destinations and actual voltages were not established.
- Several user-interface/display ribbons and harnesses are present. Their photographed presence supports continued continuity/endpoint mapping but not functional status.

## Population observations relevant to later discovery

- The visible hardware agrees with the current-revision architecture in having the Leila SoM and the board-mounted Keystone DAB/FM/RDS module rather than establishing the older USB DAB arrangement.
- J55 is not a serial-console selector. The layout/netlist connects J55 pin 2 to ground and pin 1 to the control node shared by Q66 gate, Q67 drain and the 3.3-V pull-up R648. With the shunt fitted, that node is forced low, turning on the P-channel Q66 path from `3V3` through L87 to `3V3_RTC_DAB`. This is strong design evidence that the fitted shunt forces the DAB RTC 3.3-V rail on. Leave it in its observed state during serial discovery; removing it would change the radio's power configuration without helping console access. This function is corroborated by `NEUTRAL-RN_BOARD_04.txt` entries for J55, Q66, Q67, R648 and L87, plus the current DAB schematic.
- J35 JTAG pads and J50 AUX UARTS pads are available only as unpopulated development footprints. They are lower-priority investigation paths than populated J62.
- The large SoM heatsink prevents visual identification of the fitted processor. Runtime console output remains the simplest safe way to establish CPU and memory identity.
- Components and headers around the SoM are visible, but photos alone cannot resolve the known BOM questions concerning Q49, Q66, Q69, Q71 and Q74: the reference designators and/or packages are not all legible in a way that supports a reliable fitted/not-fitted classification.
- The photos do not establish Ethernet population or absence because the relevant test-pad and hidden/module details cannot be electrically characterized from these views. Existing design evidence still controls that assessment.

## Contradictions and unknowns

1. **J52 source contradiction:** the unit visibly has J52 installed and `BOM_XY` assigns it a fitted part, while `BOM_R&D` and `modifiche` say it is not mounted. Record the worksheet disagreement; no as-built deviation needs to be inferred from the evidence currently available.
2. **J62 pin-1 orientation resolved by direct inspection:** the user identified the board's pin-1 dot at J62 after the photographic review. The dot, rather than apparent top/bottom orientation, is the unit-specific reference.
3. **Adapter mapping supported by prior use:** the exact model/level remains incompletely documented, but the user supplied a photograph and direct history of this cable successfully using black/green/white on J62 with red omitted. Reproducing that connection is better supported than identifying it from colour alone.
4. **Package identity remains incomplete:** runtime now establishes i.MX6DL revision 1.3, two CPUs, a 2-GiB U-Boot/rescue memory report and a 7.28-GiB `8GSD4R` eMMC. The heatsink and limited markings still prevent exact CPU/RAM/eMMC package and SoM-revision claims.
5. **Unpictured assemblies unknown:** no conclusions are drawn about the USB connector board, optical drive or the opposite PCB side.
6. **Functional state unknown:** none of the visible modules, speakers, power paths, ports or cables has been electrically or functionally tested.
7. **Reason for the J55 factory shunt unknown:** its electrical effect is recoverable from the design, but the photographs and retained documents reviewed here do not establish why this particular unit was assembled with the override fitted or whether that was the standard production configuration.

## Serial-access result and next gate

Cold-boot receive and interactive U-Boot access have now succeeded on Windows COM8 at 115200 baud, 8 data bits, no parity, one stop bit and no flow control, using the documented three-wire connection. The raw logs remain outside Git and are summarized in [runtime-baseline.md](runtime-baseline.md). Snapshot 2 verifies both the board-to-PC receive path and PC-to-board command path through J62.

The first U-Boot inventory ran only `version`, `printenv`, `help` and `bdinfo`. It confirmed that the installed development build uses a two-second delay and a custom eMMC rescue path. No MMC/USB enumeration, saved-environment operation, recovery/update variable, erase/write/partitioning command or fastboot operation was run. Retain black/GND on J62 pin 1, green/adapter TXD on pin 4, white/adapter RXD on pin 5, and keep red/supply disconnected for any later serial session.

## Source correlation

- Serial mapping, console parameters and original design/BOM references: [access-paths.md](access-paths.md).
- Evidence states, three-boot capture requirement and interactive-access gate: [evidence_to_linux_plan.md](evidence_to_linux_plan.md).
- Current board architecture and connector descriptions: [hardware-map.md](hardware-map.md) and [bom-and-cabling.md](bom-and-cabling.md).
- Physical-layout comparison only: `hardware/3. DOC_17LK10401B_RN_BOARD_V4/3.1 DOC_17LK10401B_RN_BOARD_V4/OTHER/PCB_RN_BOARD_04_assy_bot.pdf`. This is a bottom assembly view and must not independently determine the physical pin orientation.
