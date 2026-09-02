# Radio4G peripheral verification matrix

## Purpose

This register prevents a schematic claim, DTB node, probe attempt or visible UI result from being silently promoted into broader hardware truth. Each stage requires its own evidence. A later stage normally implies the earlier technical stages for the tested path, but gaps remain visible when, for example, a SoC controller binds while an off-chip device has not been physically identified.

The current state is evidence as of 2026-09-02. `Yes` means the cited stage is met; `partial` names the limited path; `no` means contrary evidence exists; `not tested` means no suitable observation has been made; `blocked` names a prerequisite. A DTB node alone can support design comparison but cannot satisfy physical, runtime or functional stages.

Within `design-confirmed`, schematic/netlist evidence records electrical design intent and `BOM_XY` records intended manufacturing placement. Neither is `physically-confirmed` for the inspected unit without unit-specific inspection. A conflicting BOM quantity or `NM` field is retained explicitly.

## State definitions

| Stage | Required evidence |
| --- | --- |
| `design-confirmed` | Current RN_BOARD/RN_CB schematic and BOM, or authoritative SoM documentation, identify the device and complete connection. A firmware description alone is not enough. |
| `physically-confirmed` | The relevant device, label, connector or populated path is visible on the actual unit, with limits recorded. |
| `runtime-detected` | The off-chip device responds/enumerates or exposes a device identity. Registration of only an SoC controller is recorded as partial. |
| `driver-bound` | A named driver is attached to the intended device, not merely compiled or registered. |
| `functionally-verified` | A bounded test proves the stated real-world function. It does not imply all modes work. |
| `controllable` | A documented, repeatable interface controls the intended function and can restore a known safe state. |

## Matrix

| Device or path | `design-confirmed` | `physically-confirmed` | `runtime-detected` | `driver-bound` | `functionally-verified` | `controllable` | Current conclusion and next promotion evidence |
| --- | --- | --- | --- | --- | --- | --- | --- |
| i.MX6 DualLite CPU / Leila SoM | Partial: carrier proves SoM interface; production DTB identifies i.MX6DL, but SoM schematic is missing | Yes: LEILA module fitted; CPU marking hidden by heatsink | Yes: i.MX6DL rev 1.3, two CPUs | Yes: kernel platform/CPU support | Partial: both CPUs started; no stress/thermal test | No | `runtime-detected`; obtain SoM documentation and capture thermal/clock/upper-memory behavior from RAM-only Linux. |
| DRAM | No exact design: SoM design missing | Partial: approximate Samsung markings, incomplete population view | Yes: U-Boot/rescue report 2 GiB; normal DTB exposes 1 GiB | Yes: MMDC/memory in both kernels | No full-range test | No | `runtime-detected`; verify reserved ranges and upper GiB without modifying eMMC. |
| eMMC user area / boot areas / RPMB | Partial: USDHC3 route inferred from SoM/firmware; exact package design missing | Partial: approximate Samsung package marking | Yes: `8GSD4R`, user area, boot0/1, RPMB and partitions | Yes: USDHC/MMC | Partial: read/enumeration and existing boot path work; integrity not fully tested live | No safe general control interface accepted | `driver-bound`; use RAM-only, forced-read-only inspection. RPMB remains uncaptured. |
| J62 UART4 console | Yes: schematic p. 23, BOM row 277, production firmware | Yes: populated; pin-1 dot directly identified | Yes: UART `0x021f0000` produces U-Boot/rescue output | Yes: U-Boot and Linux serial drivers | Yes: bidirectional U-Boot commands at 115200 8N1 | Partial: U-Boot console only; normal Linux console is broken by aliasing | `functionally-verified`; next prove uninterrupted cold-boot Linux shell with `serial3`/`ttymxc3`. |
| J52 alternate UART4 header | Yes; `BOM_R&D` says NM but `BOM_XY` assigns a fitted part | Yes: populated on this unit, agreeing with `BOM_XY` | Not separately tested | Not separately tested | No | No | `physically-confirmed`; leave unused because pin 1 carries `3V3_AUX`; J62 already proves the UART path. |
| USB controllers `0x02184000`/`0x02184200` and U13/U19 upstreams | Yes: schematic pp. 9-10 prove two hub paths; exact SoC-address-to-hub mapping needs the missing SoM map or a port test | Partial: J8/hub area visible, neither hub marking/root mapping explicitly recorded | Yes: two root EHCI controllers and two `0424:2514` hubs | Yes: EHCI/hub | Partial: both upstream hubs enumerate | No mapped physical control | `driver-bound`; photograph RN_CB/cabling and map each root bus/downstream port one at a time. |
| RN_CB external USB-A J1/J2 | Yes | Not photographed | No port-specific enumeration | No | No | No | `design-confirmed`; needs RN_CB photos and one-device-at-a-time port mapping. |
| Internal DVD USB J8 and optical drive | Yes: J8 and switched VBUS; drive model absent from BOM | Partial: J8 visible empty; drive not photographed | No; U-Boot reported DVD disabled | No | No | No | `design-confirmed` for port, `unknown` for fitted drive; photograph label/cabling before power sequencing. |
| USB2244 microSD bridge / RN_CB J7 | Yes | Not photographed | No | No | No | No | `design-confirmed`; first runtime test should use disposable read-only media after port mapping. |
| WL1837 Wi-Fi SDIO | Yes: U35, SDIO, active-high module enable via `EIM_A18`/GPIO2_IO20, translated IRQ via GPIO6_IO11 and antennas on sheets 19-21/BOM | No: the recorded photo note does not identify U35 or its markings | Yes: high-speed SDIO function enumerated | Partial: wl18xx/wlcore attempted init; synchronization timed out | No network/RF test | No | `runtime-detected`; the DT polarity encoding conflicts with the carrier enable circuit. Resolve it, supply verified firmware/config and capture GPIO/IRQ/pinctrl before RF/network testing. |
| WL1837 Bluetooth/BLE UART | Yes: sheets 19-20 | Same physical U35 limitation | No HCI controller | No; protocol modules merely registered | No | No | `design-confirmed`; identify UART, reset/enable and serdev/TTY binding before an identity-only test. |
| WL1837 Bluetooth audio/I2S | Yes: sheets 19 and 22 | Same physical U35 limitation | No | No | No | No | `design-confirmed`; depends on Bluetooth controller and exact audio clock/routing evidence. |
| PFUZE100-class SoM PMIC | No authoritative SoM design retained | Not visible/identified | Yes: U-Boot ID/revision and normal Linux probe | Yes in normal; rescue rejected/deferred ID | No rail validation | No | `driver-bound` in normal only; obtain SoM documentation and capture regulator consumers without changing voltage. |
| INA226 5-V monitor U7 at `0x40` | Yes: schematic pp. 5-8/BOM; fitted R71 is a 0.01 Ω four-terminal shunt | Not individually photographed | Yes: responded at `0x40` | Yes | No calibrated reading captured | No | `driver-bound`; capture raw/scaled readings and compare with an independent meter before treating them as calibrated. |
| INA226 3.3-V monitor U8 at `0x44` | Yes: schematic pp. 5-8/BOM; fitted R80 is a 0.01 Ω four-terminal shunt | Not individually photographed | Yes: responded at `0x44` | Yes | No calibrated reading captured | No | `driver-bound`; capture raw/scaled readings and compare with an independent meter before treating them as calibrated. |
| PCF85063 RTC at `0x51` | Yes | Not individually photographed | Yes: registered as rtc0; reported power loss/invalid time | Yes | Partial: device communication works; time retention does not | No | `driver-bound`; record status/time, then separately assess coin-cell/retention without overwriting evidence. |
| LTC2944 battery gauge U1 at `0x64` | Yes: schematic p. 2/BOM | Not individually photographed | No captured probe | No | No | No | `design-confirmed`; verify driver/modalias and scaling parameters before interpreting readings. |
| LVDS display/J38 | Yes: sheets 14-15, but source/timing identity conflicts | Partial: J38 ribbon visible; panel label not seen | Partial: DRM/LDB/framebuffer registered | Yes: SoC display components | Yes: visible graphical output in one missed-interrupt boot | Partial: graphical userspace drove it; exact mode/backlight control unknown | `functionally-verified` for visible output only; panel-label photos and cold-boot mode capture required. |
| Backlight/bias/VCOM | Yes: sheet 15 | No component/label confirmation beyond attached display path | Partial: backlight evidently lit; no rail/PWM observation | Partial: PWM/backlight framework described; exact control binding not proven | Partial: light sufficient for visible display | No documented safe range/restore test | `functionally-verified` only as part of display; capture PWM, GPIO and regulator ownership before control tests. |
| FocalTech-family touch at `0x38` | Yes: address/routing in sheets 8 and 23; exact controller model absent | Partial: touch cable/display present; controller marking unseen | Yes: input device at `0x38` | Yes: `edt_ft5x06` | Yes: user observed touch response | Partial: graphical UI received touch; raw axes/calibration not recorded | `functionally-verified`; photograph controller/FPC and capture raw multitouch edges, orientation and IRQ behavior. |
| MAX98089 codec U32 at `0x10` | Yes: schematic p. 16/BOM | Not individually photographed | No successful current-hardware probe captured | No; rescue probed the wrong CS42888 | No | No | `design-confirmed`; first bind correct codec/clock/DAI without enabling amplifier outputs. |
| TPA3116D2 amplifier U33 | Yes: sheets 17-18/BOM | Not individually identified | No | No direct bus driver expected; GPIO/mixer ownership unknown | No | No | `design-confirmed`; map power/mute GPIOs and safe gain path before any tone. |
| Internal speakers J21/J22 | Yes: BOM/cable specification | Yes: two wired K-array speakers | No software identity expected | Not applicable | No | No | `physically-confirmed`; photograph labels/endpoints and establish safe impedance/polarity before bounded audio. |
| Headphone jack and microphones | Yes: sheets 16 and RN_CB p. 1 | RN_CB/jack/mics not adequately photographed | No | No | No | No | `design-confirmed`; photograph and trace cables, then validate codec routes one path at a time. |
| PCA9685 RGB LED controller U44 at `0x60` | Yes: sheets 8/13 and reference-level `BOM_XY` strap placement select individual address `0x60`; `0x70` is the all-call address | Not individually photographed | No: normal DTB used `0x70` and probe returned `-ENXIO` | No | No | No | `design-confirmed` for intended manufacture; photograph the actual straps, correct only a future candidate DTB, then verify power/OE/bus before one targeted read-only probe or low-duty channel. |
| SW2 left rotary/push | Yes: sheet 13/BOM | Partial: user operates it as power control; component not macro-identified | Partial: long press powers unit off through established hardware behavior; no Linux event | No Linux binding captured | Yes for long-press power-off behavior only | Partial: hardware power function is repeatable; encoder/UI controls unverified | Split state: `functionally-verified` for power-off only, `physically-confirmed` for rotary. Capture passive input events. |
| SW3 right rotary/mute | Yes | Not separately macro-identified | No event capture | No | No | No | `design-confirmed`; passive event capture before relying on recovered legacy rotary bindings. |
| Keystone T4B DAB/FM/RDS | Yes: sheet 24/BOM | Yes: T4B-6D60CDB-1.2 label; J55 shorted | No; U-Boot reported disabled | No | No | No | `physically-confirmed`; obtain protocol/control-sequence evidence and map UART5/GPIOs before enabling. |
| Telit LE910V2 cellular modem | Yes: sheets 11-12/BOM | Not clearly label-confirmed in supplied photos | No; U-Boot forced it off | No | No | No | `design-confirmed`; macro photograph module/SIM/antennas, then identity-only USB/UART test after control mapping. |
| Parallel DVP camera/J56 | Yes for connector/transport; camera model unknown | No: ribbon/area visible but sensor module not proven | Partial: SoC media nodes only; no sensor response | Partial: IPU CSI/process blocks, not camera | No | No | `design-confirmed` for port only; follow ribbon and photograph sensor PCB before enabling rails. |
| FEC/Ethernet | Partial: four PHY-side MDI pairs reach test points; current carrier lacks MagJack and the SoM PHY design is missing | No usable port physically established | Partial: FEC/PTP MAC registered, no PHY/link | SoC FEC driver only | No | No | `driver-bound` for the MAC, `absent` as a ready-to-use carrier port; identify the SoM PHY before any controlled-impedance MagJack adapter design. |

## Promotion rules

1. Record the exact artifact, command output, photograph number or schematic/BOM location in the row before changing a stage to `Yes`.
2. A failure does not demote design or physical evidence; it narrows the runtime state and creates a contradiction to resolve.
3. A kexec result must say so. Cold boot and kexec are separate observations because clocks, regulators, GPIOs and devices may retain state.
4. `functionally-verified` is scoped. For example, visible pixels do not verify mode timing, and a responding touch gesture does not verify axis calibration.
5. `controllable` requires a reversible control and a captured safe-restoration step. Merely writing a sysfs node or sending an undocumented command is not enough.
6. Update [the DTB evidence matrix](dtb-evidence-matrix.md) whenever an observation resolves a device-tree contradiction.

## Exact active-kernel driver availability

The active-normal zImage's embedded config exactly matches the retained production config (SHA-256 `c5f80cb01bc0924a406b30f69f275eb3df3cbc4080c9960167c2fc2d41c8fb04`). It builds in i.MX UART, eSDHC/MMC, PFUZE100, i.MX I2C, ChipIdea/EHCI host, i.MX DRM/LVDS, PWM backlight, EDT FT5x06, INA2XX, PCF85063, LTC2941-family gauge, PCA9685 PWM, WL18xx/wlcore SDIO, HCI LL UART, MAX98088-family codec, FSL SSI/AUDMUX/card, simple-card, i.MX media and FEC support. `CONFIG_INPUT_GPIO_ROTARY_ENCODER` and `CONFIG_USB_HUB_USB251XB` are not set.

This source/config discovery changes **no matrix stage**. Compiled support does not prove population, response, binding, safe power ownership or function. Exact paths, binding caveats and the missing-source limitation are in [kernel-source-provenance.md](kernel-source-provenance.md#binding-and-driver-availability-audit).

## Evidence sources

- [DTB evidence matrix](dtb-evidence-matrix.md).
- [Current RN_BOARD schematic](<../../hardware/10. Board/10.4 rn_board.pdf>) and [RN_CB schematic](<../../hardware/10. Board/10.6 rn_cb.pdf>).
- [BOM and cabling](bom-and-cabling.md).
- [Unit photo inspection](unit-photo-inspection-2026-09-02.md).
- [Runtime baseline](runtime-baseline.md).
- [Linux source, binding and driver audit](kernel-source-provenance.md).
