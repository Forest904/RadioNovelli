# Radio4G hardware map

## System view

The radio is not one monolithic PCB. It consists of an undocumented i.MX6 system-on-module (SoM), a large custom carrier, a narrow connector board, and off-board display, optical drive, battery, audio and mechanical parts.

```mermaid
flowchart LR
    DC[24 V DC jack] --> CB[RN_CB connector board]
    CB -->|CAB1| PWR[charger / battery / power tree]
    BAT[4S1P Li-ion battery] --> PWR
    SOM[i.MX6 DualLite SoM] <-->|3 x 100-pin connectors| MAIN[RN_BOARD carrier]
    PWR --> SOM
    MAIN -->|USB hub U13| DVD[USB optical drive]
    MAIN -->|USB hub U13| USB1[external USB-A J1]
    MAIN -->|USB hub U19| USB2[external USB-A J2]
    MAIN -->|USB hub U19| LTE[Telit LE910V2 + SIM + LTE antennas]
    SOM <-->|SDIO / UART / I2S| WLAN[TI WL1837MOD Wi-Fi / BT / BLE]
    MAIN <-->|I2C / UART / analog audio| DAB[Keystone T4B DAB / FM / RDS]
    MAIN --> TFT[LVDS display + I2C touch]
    MAIN --> CAM[parallel DVP camera]
    MAIN --> AUDIO[MAX98089 codec]
    AUDIO --> AMP[TPA3116D2 stereo amplifier]
    AMP --> SPK[speakers + panel terminals]
    AUDIO --> HP[connector-board 3.5 mm jack]
    USB1 --> CB
    USB2 --> CB
    MAIN -->|USB U13 port 4| SD[USB2244 + microSD]
    SD --> CB
```

Sources: carrier interface and power sheets [7–12](<../../hardware/10. Board/10.4 rn_board.pdf#page=7>), display/audio/radio sheets [14–24](<../../hardware/10. Board/10.4 rn_board.pdf#page=14>), and connector-board sheets [1–3](<../../hardware/10. Board/10.6 rn_cb.pdf#page=1>).

## Boards and processing module

### Main carrier

The current carrier is RN_BOARD design `04_00_04`, board item `10401a-04`. The fabrication package describes an eight-layer, rigid FR-4, nominal 1.6 mm PCB. Its fabrication cover gives 266 × 118 mm, while schematic sheet 25 gives 266 × 104 mm. This unresolved dimensional conflict may distinguish a fabrication envelope/panel feature from the finished outline; measure the actual board before using either value mechanically. [Fabrication drawing, p. 1](<../../hardware/3. DOC_17LK10401B_RN_BOARD_V4/3.1 DOC_17LK10401B_RN_BOARD_V4/RN_BOARD_V4.pdf#page=1>), [schematic, p. 25](<../../hardware/10. Board/10.4 rn_board.pdf#page=25>).

### Connector board

RN_CB design `03_00_05` is the user-accessible edge board. The schematic and BOM call its PCB `10401b-02` and give 110 × 25 × 1.6 mm; the fabrication package is named RN_CB_V3/`10401B-03`, is four-layer FR-4 and gives nominal 1.6 mm thickness. The naming mismatch is documented rather than resolved. [RN_CB schematic, p. 3](<../../hardware/10. Board/10.6 rn_cb.pdf#page=3>), [fabrication drawing, p. 1](<../../hardware/4. DOC_17LK10401B_RN_CB_V3/10401B-03.pdf#page=1>).

### i.MX6 SoM

The three populated 100-pin J42/J43/J44 stacking connectors establish the separate Leila SoM interface, and the carrier BOM contains no CPU, RAM or eMMC. Photographs and runtime identify those compute/storage parts with the fitted module, but the missing Leila schematic prevents a design-level claim about their exact internal wiring. [Carrier schematic, p. 7](<../../hardware/10. Board/10.4 rn_board.pdf#page=7>), main BOM `BOM_R&D` row 93, [unit photo inspection](unit-photo-inspection-2026-09-02.md), and [runtime baseline](runtime-baseline.md).

The retained production DTB identifies a `MAS i.MX6 DualLite LNK001 board`, compatible with i.MX6 DualLite. It describes two Cortex-A9 CPU nodes, a memory region from `0x10000000` of length `0x40000000` (1 GiB address map), and an eight-bit non-removable USDHC3 interface consistent with eMMC. The inspected unit subsequently reported i.MX6DL revision 1.3, two CPUs, 2 GiB DRAM in installed U-Boot and the custom rescue kernel, and a 7.28-GiB `8GSD4R` eMMC. Its experimental normal DTB still exposes only 1 GiB, so the 1-GiB value is that DTB's description, not the best-supported runtime capacity. A memory test has not yet independently validated the full reported 2-GiB range. Exact RAM/eMMC package decoding and the SoM schematic/BOM remain unknown. Evidence: `firmware/release/sw/kernel/imx6dl-lnk001.dtb_LNK001_v1.0`, nodes `/`, `/cpus`, `/memory`, and `/soc/aips-bus@02100000/usdhc@02198000`; [runtime baseline](runtime-baseline.md).

## Power tree

| Stage | Documented implementation | Feeds |
| --- | --- | --- |
| External input | 24 V at RN_CB J6, through J5 and CAB1 to main J1 | Charger/system input |
| Battery | 4S1P LG 18650 Li-ion, 3.2 Ah, protection circuit and NTC, main J2 | Portable supply/charger |
| Charging and state | BQ24610 U2 charger; LTC2944 U1 gas gauge | Battery charge and I2C reporting |
| Power control | LTC2955 U4 push-button controller, MOSFET switching and watchdog/monitor | Controlled system on/off |
| Main high rail | LM5121 U3 synchronous boost, schematic net approximately 23.5/24 V | Audio amplifier and downstream conversion |
| Logic rails | TPS54561 U5 nominal 5 V; TPS54361 U6 nominal 3.3 V; INA226 U7/U8 monitor both | SoM, USB, radios and logic |
| Auxiliary 3.3 V | TPS70933 U9 | Always/auxiliary functions including serial-header pin on J52 |
| Cellular rail | LM2596 U27 adjustable converter, 3.8 V net | Telit module |
| Display rails | TPS79901 U29, TPS65165 U31 and HV9967 U69 | panel logic/bias/backlight |
| Low-voltage rails | TPS62260 U38 at 1.8 V; TPS70612 U70 at 1.2 V | translation and Keystone module |

Sources: [battery charger, p. 2](<../../hardware/10. Board/10.4 rn_board.pdf#page=2>), [power control/boost, pp. 3–4](<../../hardware/10. Board/10.4 rn_board.pdf#page=3>), [5 V/3.3 V and monitoring, pp. 5–6](<../../hardware/10. Board/10.4 rn_board.pdf#page=5>), [cellular converter, p. 12](<../../hardware/10. Board/10.4 rn_board.pdf#page=12>), [display power, p. 15](<../../hardware/10. Board/10.4 rn_board.pdf#page=15>), [1.8 V, p. 21](<../../hardware/10. Board/10.4 rn_board.pdf#page=21>), [Keystone, p. 24](<../../hardware/10. Board/10.4 rn_board.pdf#page=24>).

## Functional inventory and connections

### USB and storage

Two Microchip USB2514B four-port hubs sit on the SoM's two USB controllers. The `USB_HOST` hub U13 serves the optical drive J8, external connector-board USB J1, one unpopulated spare path, and the connector-board USB2244-to-microSD bridge. The `USB_OTG` hub U19 is nevertheless wired as a host tree and serves an unpopulated J9 DAB-stick option, external connector-board USB J2, the Telit modem, and one spare port. See [schematic pp. 9–12](<../../hardware/10. Board/10.4 rn_board.pdf#page=9>) and [RN_CB pp. 1–2](<../../hardware/10. Board/10.6 rn_cb.pdf#page=1>).

The DTB sets both USB controllers to `dr_mode = "host"`. The external socket labelled `USB OTG 2` is downstream of U19, so the label does not make it a direct USB-device/serial-downloader connection.

The exact optical-drive manufacturer/model is absent from the BOM. J8 and its switched `DVD_EN` VBUS path are confirmed; the DVD panel, frame and cover are also present in the mechanical package. [Carrier schematic, p. 9](<../../hardware/10. Board/10.4 rn_board.pdf#page=9>), [DVD frame](<../../hardware/6. Meccanica/6.11 l501_18_0070_Telaio_DVD.pdf>), [DVD cover](<../../hardware/6. Meccanica/6.19 l501_18_0260_Copertura_DVD.pdf>).

### Cellular

U26 is a Telit LE910V2 module. It connects to U19 by USB, to the SoM by a level-translated UART, to the MAX98089 by Telit DVI digital audio, and through J26/CAB interconnect to RN_CB micro-SIM J9. ANT2 and ANT4 are populated 2J 2JE11 LTE antennas. The alternative adhesive LTE antennas ANT1/ANT3 and U.FL connectors J10/J11 are not mounted. [Carrier schematic, pp. 11 and 20](<../../hardware/10. Board/10.4 rn_board.pdf#page=11>), [RN_CB, p. 1](<../../hardware/10. Board/10.6 rn_cb.pdf#page=1>), main BOM `BOM_R&D` rows 5–6, 82 and 223.

### Wi-Fi, Bluetooth and BLE

U35 is a TI WL1837MOD with two populated 2JE07d dual-band PCB antennas ANT5/ANT6. Wi-Fi uses four-bit SDIO to the SoM. Bluetooth HCI uses a level-translated UART; Bluetooth audio uses an I2S/AUD5 path through the buffers on schematic sheets 20 and 22. Enable and IRQ GPIOs are also routed to the SoM. [Carrier schematic, pp. 19–22](<../../hardware/10. Board/10.4 rn_board.pdf#page=19>), main BOM rows 7, 229 and 232.

### DAB/FM/RDS

The current design replaced the older USB DAB dongle with a Keystone T4B-6D60CDB module Z23 on J59/J60. It receives 1.2 V and 3.3 V supplies, reset/power control, I2C control, and a UART intended for firmware update; its analog left/right output enters the MAX98089 codec. A schematic note requires `DAB_KEYST_PWRON` to remain asserted for five seconds during power-on. [Carrier schematic, p. 24](<../../hardware/10. Board/10.4 rn_board.pdf#page=24>), main BOM rows 252, 274–275 plus `modifiche` rows 30, 86–87.

### Display, touch and camera

- J38 is the populated 40-pin display connector. The current source annotation is `T070102600`; the DTB's `hrx101022a` timing describes 1280 × 800 LVDS, RGB666. The actual fitted panel should be read from its label before treating either identifier as definitive. [Carrier schematic, p. 14](<../../hardware/10. Board/10.4 rn_board.pdf#page=14>).
- J39 is the separate populated eight-pin I2C touch connector. [Carrier schematic, pp. 8 and 23](<../../hardware/10. Board/10.4 rn_board.pdf#page=8>).
- The alternative J13/J14 display path is present in the design but not mounted. Main BOM rows 83–84 and 90–91.
- J56 is a populated 24-pin parallel DVP camera connector carrying data, pixel clock, external clock, I2C, reset/power-down and power. The installed camera model is not documented. [Carrier schematic, pp. 7, 8 and 23](<../../hardware/10. Board/10.4 rn_board.pdf#page=7>), main BOM row 256.

The 2016 requirements document says “6 inch” touch display and 5 Mpx webcam, while the later electrical design points elsewhere. Those statements are historical product requirements, not confirmation of the fitted production parts. [RADIONOV_ADD, p. 7](<../technical/12.1 RADIONOV_ADD_1.0.pdf#page=7>).

### Audio

U32 MAX98089 is the central codec. Its documented sources and sinks are:

- SoM AUD4/I2S on one serial interface;
- Telit DVI digital audio on another serial interface;
- Keystone analog stereo line input;
- two electret microphones at J18/J19;
- headphone output routed through J26 to RN_CB 3.5 mm jack J8;
- stereo line output into U33 TPA3116D2.

The TPA3116D2 drives internal speaker connectors J21/J22 and front/panel terminal connectors J33/J34. [Codec, p. 16](<../../hardware/10. Board/10.4 rn_board.pdf#page=16>), [audio power/amplifier, pp. 17–18](<../../hardware/10. Board/10.4 rn_board.pdf#page=17>), [RN_CB, p. 1](<../../hardware/10. Board/10.6 rn_cb.pdf#page=1>).

The requirement document's 50 W/102 dB speaker figures are not a production BOM specification. The cable sheet does identify the installed speaker leads as Link part `L501.17.0969`; see [BOM and cabling](bom-and-cabling.md#seven-specified-harnesses).

### User controls and illumination

SW2 is the left rotary encoder with an on/off push signal; SW3 is the right rotary encoder with a mute push signal. SW1 is a separate tactile switch in the LTC2955 power-controller circuit. Eight RGB LEDs are driven through PCA9685 U44, and seven additional green LEDs are populated. [Power button, p. 3](<../../hardware/10. Board/10.4 rn_board.pdf#page=3>), [encoders, p. 13](<../../hardware/10. Board/10.4 rn_board.pdf#page=13>), [I2C/LED controller, p. 8](<../../hardware/10. Board/10.4 rn_board.pdf#page=8>), main BOM rows 207–210 and 231.

## Current external and service connectors

| Location | Reference | Population/function |
| --- | --- | --- |
| RN_CB | J6 | Populated 24 V DC jack |
| RN_CB | J1, J2 | Two populated USB-A host sockets |
| RN_CB | J7 | Populated microSD socket behind USB2244 bridge |
| RN_CB | J8 | Populated 3.5 mm audio jack |
| RN_CB | J9 | Populated micro-SIM socket for the Telit module |
| RN_BOARD | J8 | Populated internal USB-A optical-drive port |
| RN_BOARD | J9 | USB-A DAB-stick option, not mounted |
| RN_BOARD | J38, J39 | Populated display and touch connectors |
| RN_BOARD | J56 | Populated DVP camera connector |
| RN_BOARD | J62 | Populated 3.3 V TTL console connector; receive path verified on the inspected unit |
| RN_BOARD | J52 | Same console UART alternative; `BOM_R&D` says NM, while `BOM_XY` and the inspected unit show populated |
| RN_BOARD | J35 | JTAG footprint, not mounted |
| RN_BOARD | J46 | Alternative on-carrier SIM socket, not mounted |
| RN_BOARD | J59, J60 | Populated Keystone module connectors |

Sources: main BOM `BOM_R&D` rows 78–96, 252–256 and 277; connector-board BOM `BOM_R&D` rows 18–24; [carrier connector sheet, p. 23](<../../hardware/10. Board/10.4 rn_board.pdf#page=23>).

## Schematic page guide

| Page | Current RN_BOARD subject |
| ---: | --- |
| 1 | title and hierarchy |
| 2 | battery charger |
| 3 | power/on-button controller |
| 4 | main step-up converter |
| 5 | 5 V and 3.3 V DC/DC converters |
| 6 | rail current sensing |
| 7 | SoM connector banks and signal inventory |
| 8 | I2C and LED controller |
| 9 | USB host hub and optical drive |
| 10 | second/“OTG” USB hub |
| 11 | 4G modem |
| 12 | 3.8 V converter |
| 13 | rotary encoders and LEDs |
| 14 | TFT/LVDS interface |
| 15 | TFT bias and backlight power |
| 16 | audio codec and microphone/headphone paths |
| 17 | audio power control |
| 18 | class-D amplifier and speaker outputs |
| 19 | Wi-Fi/Bluetooth module |
| 20 | 1.8 V/3.3 V translation |
| 21 | 1.8 V supply |
| 22 | Bluetooth I2S path |
| 23 | display/touch/camera/service connectors |
| 24 | Keystone DAB/FM/RDS module |
| 25 | PCB/mechanical items |

RN_CB page 1 contains all external connector routing and power input, page 2 contains the USB2244 microSD bridge, and page 3 contains PCB/mechanical items. [RN_BOARD](<../../hardware/10. Board/10.4 rn_board.pdf>), [RN_CB](<../../hardware/10. Board/10.6 rn_cb.pdf>).

## Historical hardware that is not on the current carrier

RN_BOARD revision 02_7 had a populated RJ45 MagJack J30, HDMI J31, mini-PCIe J32, two internal USB-A sockets J8/J9 and a USB DAB device. The current 04_00_04 schematic removes the Ethernet MagJack/connector implementation plus the HDMI/mini-PCIe circuitry, makes J9 not mounted, and adds the Keystone module; Ethernet LED and MDI signals remain only at test points on current sheet 7. Compare [old schematic pp. 24–25](<../../hardware/7. RN_BOARD_02_7/7.4 rn_board_02_7.pdf#page=24>) with [current pp. 7 and 23–25](<../../hardware/10. Board/10.4 rn_board.pdf#page=7>) and the main BOM `modifiche` rows 30–32 and 84–87.
