# Hardware and boot access paths

## Ranked recommendation

| Rank | Path | Value now | Risk / limitation |
| ---: | --- | --- | --- |
| 1 | J62 3.3 V TTL serial console | Boot log, U-Boot prompt and Linux console without changing storage; receive path verified on the inspected unit | Pin 1 is marked by the physically observed dot; wrong voltage or powering the board through the adapter can still damage hardware |
| 2 | Configured U-Boot USB alternate path | Could test a kernel/DTB/root filesystem without overwriting eMMC | Installed variables now confirm the path is configured, but USB enumeration, socket mapping, root-device naming and boot success are not verified |
| 3 | Existing Android/Linux inspection over console | Inventory `/proc`, `/sys`, USB, MMC, network and GPIO state | Requires a bootable installed system and possibly credentials |
| 4 | External USB-Ethernet adapter under a known OS | Easiest practical network interface if a supported driver is present | Not useful until USB host and the driver are working |
| 5 | J52 UART4 pads/header | Electrically the same useful console as J62 | `BOM_R&D` says NM, but `BOM_XY` and the inspected unit show it populated; pin 1 carries 3.3 V auxiliary power |
| 6 | Current-board Ethernet test pads | Possible future hardware investigation | Not a pin-header job; missing interface documentation and signal-integrity hardware |
| Avoid initially | Production USB updater | Restores/replaces production images | Deliberately overwrites eMMC partitions |

## Recommended first access: J62 console

J62 is populated specifically for an FTDI `TTL-232R-3V3` cable. The connection uses 3.3 V TTL logic, **not RS-232 voltage levels and not a 5 V USB-UART adapter**. [Current schematic, p. 23](<../../hardware/10. Board/10.4 rn_board.pdf#page=23>), main BOM `BOM_R&D` row 277 and `modifiche` row 31.

### J62 pinout

| J62 pin | Board signal | Adapter connection |
| ---: | --- | --- |
| 1 | GND | GND |
| 2 | no connection | leave open |
| 3 | no connection | leave open |
| 4 | `UART4_RX` (board receive) | adapter TXD, only after receive-only test |
| 5 | `UART4_TX` (board transmit) | adapter RXD |
| 6 | no connection | leave open |

The bottom assembly drawing places J62 near J35, J52 and J51, but a bottom-side drawing can be mirrored relative to the physical view. The retained evidence does not unambiguously establish which visible end is pin 1. Confirm the square pad/silkscreen and, with all power disconnected, continuity from the proposed ground pin to a known ground before attaching the adapter. [Bottom assembly drawing](<../../hardware/3. DOC_17LK10401B_RN_BOARD_V4/3.1 DOC_17LK10401B_RN_BOARD_V4/OTHER/PCB_RN_BOARD_04_assy_bot.pdf>).

On the photographed unit, the user directly identified the small dot beside J62 pin 1. A prior successful connection photograph and the 2026-09-02 capture establish this cable mapping on that unit: black/GND to pin 1, green/adapter TXD to pin 4, white/adapter RXD to pin 5, and red/supply disconnected. See [unit photo inspection](unit-photo-inspection-2026-09-02.md) and [runtime baseline](runtime-baseline.md). This unit-specific observation does not make cable colours universal.

### Corroborated console settings

The production U-Boot binary contains:

- `baudrate=115200` and `baudrate=115200n8`;
- `console=ttymxc3`;
- `bootdelay=3`;
- prompt text `LNK001#`;
- version `U-Boot 2015.04_LNK001R3-LLAD0061-prod_132315a723`, built 7 Nov 2018.

The production DTB's `/chosen/stdout-path` resolves to UART at `0x021f0000`; its alias is `serial3`, which Linux names `ttymxc3`. The i.MX UART instance is UART4, matching the schematic net name. This resolves an otherwise confusing zero-based Linux device number.

Evidence: `firmware/UBOOT.zip`, member `uboot/u-boot.imx.emmc_LNK001R3-LLAD0061-prod_132315a723`, strings at file offsets `0x49dbc`, `0x49dc8`, `0x49df9` and `0x4a14e`; `firmware/release/sw/kernel/imx6dl-lnk001.dtb_LNK001_v1.0`, `/chosen`, `/aliases` and UART node `serial@021f0000`.

The installed bootloader on the inspected unit is instead the development build `U-Boot 2015.04_LNK001-R3-LLAD00A1-devel-md_d455535600` built 31 Oct 2018. A read-only interactive capture on 2026-09-02 confirmed its live environment and a two-second `bootdelay`, not the retained production build's three seconds. Its default `bootcmd` calls a custom rescue loader from eMMC device 1, partition 6. The custom rescue kernel assigns UART `0x021f0000` to `ttymxc3`; the custom normal DTB assigns the same hardware UART to `ttymxc0` while still requesting `console=ttymxc3`. That is a current DTB alias/command-line discrepancy, not a change in J62 wiring. See [runtime baseline, Snapshot 2](runtime-baseline.md#snapshot-2---interactive-u-boot-inventory-2026-09-02).

Use **115200 baud, 8 data bits, no parity, 1 stop bit, no hardware flow control**.

### Safe sequence

1. Power the radio down and disconnect the adapter.
2. Identify J62 pin 1 physically; verify ground with continuity, not only the drawing orientation.
3. Connect only adapter GND to J62 pin 1 and adapter RXD to J62 pin 5. Leave adapter VCC/5 V/3.3 V and TXD disconnected.
4. Open a `115200 8N1` terminal, then power the radio. A boot log validates voltage, ground, baud and board TX without letting the PC drive the board.
5. Power down. If interactive access is desired, add adapter TXD to J62 pin 4 and boot again. On this installed development build, press a key within its captured two-second U-Boot delay; the retained production artifact uses three seconds.
6. At the U-Boot prompt, begin with read-only inspection such as `version`, `printenv` and `help`. Do not run variables containing `update`, `erase`, `write`, `zero`, `recovery` or `fastboot` until separately audited.

Do not connect an adapter supply pin. The radio powers itself, and J62 has no documented supply pin in any case.

## J52: same console, less convenient

J52 is a four-pin alternative on the same UART4. DA worksheet `BOM_R&D` calls it `NM(M20-9990446)`, while `BOM_XY` row 444 assigns the fitted part and the inspected unit visibly has it populated. The unit therefore agrees with the placement output and contradicts the `NM` field:

| J52 pin | Signal | Use |
| ---: | --- | --- |
| 1 | `3V3_AUX` | leave disconnected |
| 2 | `UART4_TX` (board transmit) | adapter RXD |
| 3 | `UART4_RX` (board receive) | adapter TXD |
| 4 | GND | adapter GND |

Source: [current schematic, p. 23](<../../hardware/10. Board/10.4 rn_board.pdf#page=23>), main BOM `BOM_R&D` row 255, `modifiche` row 27 and `BOM_XY` row 444.

### J62/J52 are not the DAB application UART

`firmware/production/5.3 OceanusConfig.txt` configures the legacy Oceanus daemon to use `/dev/ttymxc4`. That is Linux UART5, not the `ttymxc3` boot console. The schematic routes a separate UART to the Keystone module for firmware update. Therefore an Oceanus configuration reference to `ttymxc4` does not contradict or replace the J62/J52 console conclusion.

## USB topology and the optical-drive lead

```mermaid
flowchart LR
    H[SoM USB_HOST] --> U13[U13 USB2514B]
    U13 -->|port 1, DVD_EN switched VBUS| J8[main J8 optical drive]
    U13 -->|port 2, TPS2553| E1[RN_CB J1 external USB-A]
    U13 -->|port 3| SP1[spare; switch/header not mounted]
    U13 -->|port 4| SD[RN_CB USB2244 + microSD]
    O[SoM USB_OTG, configured host] --> U19[U19 USB2514B]
    U19 -->|port 1| J9[main J9 DAB USB option, not mounted]
    U19 -->|port 2, TPS2553| E2[RN_CB J2 external USB-A]
    U19 -->|port 3| LTE[Telit LE910V2]
    U19 -->|port 4| SP2[spare]
```

Sources: [USB host/DVD, p. 9](<../../hardware/10. Board/10.4 rn_board.pdf#page=9>), [second USB hub, p. 10](<../../hardware/10. Board/10.4 rn_board.pdf#page=10>), [4G, p. 11](<../../hardware/10. Board/10.4 rn_board.pdf#page=11>), [RN_CB, pp. 1–2](<../../hardware/10. Board/10.6 rn_cb.pdf#page=1>).

What looks like a USB dongle or lead at the CD/DVD unit is therefore useful as an ordinary host connection, but it is not privileged debug access. If the optical drive is unplugged, J8 could host another USB device when `DVD_EN` enables its VBUS. The two connector-board USB-A sockets are physically easier and do not require disturbing the optical drive.

The device tree configures both SoC USB controllers in host mode and both external sockets sit downstream of hubs. No current-board connector was found that directly exposes the i.MX6 USB OTG D+/D− pair for Serial Downloader/MFGTool or USB gadget mode. U-Boot contains generic manufacturing/fastboot strings, but strings alone do not create a physical device-mode path. Treat that recovery method as **unavailable/unknown** until a direct SoM route is proved.

## Two different USB boot/update mechanisms

This platform has U-Boot, not a PC-style BIOS. The retained files use “boot,” “recovery” and “U-Boot” for different artifacts. The current encrypted production package updates kernel/DTB files and Android boot, recovery and system partitions; its inspected `do_upgrade.sh` does not flash the U-Boot binary. A separate older 2018 manufacturing package does contain U-Boot write procedures. Do not call all of these a BIOS update, because their targets and recovery risks differ.

### 1. U-Boot alternate USB boot — preferred experiment

The production U-Boot environment contains this logical sequence:

```text
bootfile=uImage
fdtfile=imx6dl-lnk001.dtb
loadk_usb=ext4load usb 0:2 ${loadaddr} boot/${bootfile}
loadfdt_usb=ext4load usb 0:2 ${fdt_addr} boot/${fdtfile}
usbroot=/dev/sdb2
usb_boot=run usbargs addcons addvideo loadk_usb loadfdt_usb; bootm ...
usb_test=usb start;if usb storage; then run usb_boot; else boota mmc1 recovery; fi;
recovery_cmd=run usb_test
```

This expects U-Boot USB storage device 0, partition 2 formatted EXT4, containing `/boot/uImage` and `/boot/imx6dl-lnk001.dtb`. The kernel command line then expects its root filesystem at `/dev/sdb2`. Loading kernel and DTB into RAM and booting them does not itself write eMMC.

The installed development environment captured in Snapshot 2 retains the same essential `loadk_usb`, `loadfdt_usb`, `usb_boot`, `usb_test`, `usbroot=/dev/sdb2` and `recovery_cmd=run usb_test` structure. It also exposes separate raw eMMC update variables, which must not be run. This confirms configuration parity for the alternate-boot variables; it does not demonstrate USB initialization, storage enumeration, socket mapping, filesystem readability or a successful boot.

The main uncertainty is enumeration: the radio already has hubs, an optical drive, microSD bridge and modem, and Linux `/dev/sdb2` is an order-dependent name. No MMC or USB command was run during the first installed-environment inventory. Any later read-only enumeration must be separately reviewed before use, and `run usb_boot` remains outside the present discovery step.

U-Boot strings report a “USB Recovery key.” A historical 2018 procedure says to hold the MUTE push-button at reboot, making SW3 the probable trigger, but no current source code or live test proves that mapping. Issuing a known command at the serial prompt avoids relying on this inference.

Evidence: production U-Boot member and offsets `0x4a865`–`0x4aa43`; historical `firmware/UBOOT.zip` release `release_LNKS00_20180628`, README/procedure text.

### 2. Running-system production updater — destructive

`firmware/production/5.1 lnks00_0.0_force.tgz` is misleadingly named: its outer bytes are an OpenSSL `Salted__` encrypted stream, not a directly mountable tarball. Local inspection, using the retained production material without preserving or publishing the key, established this sequence:

1. `check_usb_decrypt_upgrade.sh` first checks `/dev/sdb1`; if absent it tries `/dev/sda1` as uSD.
2. It mounts that partition without forcing a filesystem type. Therefore the **outer USB partition is not documented as EXT4-only**.
3. It requires the exact root filename `lnks00_0.0_force.tgz`.
4. It decrypts with AES-256-CBC/SHA-256 using `/root/key.txt`, extracts into `/dev/shm`, then loop-mounts an inner `disk.img` explicitly as EXT4.
5. `do_upgrade.sh` may first replace the installed update script, kernel and DTB and reboot.
6. On the subsequent pass it raw-writes `boot-imx6dl.img` to `/dev/mmcblk2p1`, `recovery-imx6dl.img` to `p2`, and `system_raw.img` to `p5`.

That is a production restore/update path, not an exploratory access route. Its raw writes can destroy a modified or recoverable installed system. The even older `release_LNKS00_20180628` process can erase/repartition eMMC and install U-Boot and an Ubuntu/Android layout; it is historical manufacturing tooling and should not be run on the only unit.

Evidence: encrypted production artifact plus internal scripts `check_usb_decrypt_upgrade.sh` and `do_upgrade.sh`; [checksum catalogue](../original-dvd-checksum.pdf). Decrypted files and key material were temporary inspection data only.

## Ethernet assessment

### What is confirmed

- The current carrier BOM contains no Ethernet PHY, magnetics or RJ45 connector.
- Current schematic sheet 7 exposes `RGMII_LED_ACT` at TP102, `RGMII_LINK` at TP103, and four `TXRXP_[A-D]` / `TXRXM_[A-D]` pairs at TP104–TP111 from the SoM connector area. [Carrier schematic, p. 7](<../../hardware/10. Board/10.4 rn_board.pdf#page=7>).
- The production DTB enables the i.MX FEC in RGMII mode and describes PHY reset/strap handling.
- U-Boot contains `ethprime=FEC` and generic IP/NFS variables.
- The old RN_BOARD_02_7 carrier had the missing complete Ethernet circuit and RJ45 MagJack J30. [Old schematic, p. 24](<../../hardware/7. RN_BOARD_02_7/7.4 rn_board_02_7.pdf#page=24>).

### What the revision comparison implies

Old schematic sheet 24 routes the identically named four `TXRXP/TXRXM` pairs directly into J30, a Bel Fuse `0826-1A1T-23-F` 1000BASE-T MagJack with integrated magnetics; `RGMII_LED_ACT` and `RGMII_LINK` drive its LEDs. The old BOM confirms J30 was populated (`10600 - RN_BOARD_v2_6`, row 98). In the current schematic, those same ten signals stop at TP102–TP111 and J30 is absent from the DA BOM. This is strong evidence that the Leila SoM exports PHY-side Ethernet MDI pairs and that the current carrier deleted the MagJack rather than the Ethernet signals.

It remains an inference because the Leila SoM schematic and a live link test are absent. The exact PHY, strap state, center-tap requirements and current-board routing quality are still unknown. The DTB's enabled FEC node supports the inference but does not settle those electrical details.

### Practical consequence

Do not solder ordinary 2.54 mm headers and a bare RJ45 to those pads. The old design used an integrated-magnetics MagJack, not a passive connector, and Gigabit Ethernet uses all four 100-ohm differential pairs. A credible restoration would use a very short, impedance-controlled adapter to a compatible MagJack (or equivalent magnetics plus RJ45), reproduce the required center-tap/chassis/LED treatment, add suitable ESD protection, and preserve pair mapping/polarity. Headers and loose flying wires add discontinuities, pair skew and uncontrolled stubs, so reliable 1000BASE-T operation cannot be assumed.

This does not mean Ethernet restoration is impossible. The old sheet is a valuable reference design, and a small purpose-built adapter may be feasible after the SoM/PHY and physical pad geometry are confirmed. It means “solder some pins” is not yet a safe or technically complete plan.

The sensible order is:

1. retain the now-established J62 console access and capture the installed U-Boot environment read-only;
2. identify the live SoM, PHY and network state from fuller boot logs and read-only Linux inspection;
3. obtain the Leila/LNK001 SoM schematic, confirm the fitted PHY from Linux/board markings, and continuity-map TP102–TP111 while unpowered;
4. prefer a USB-Ethernet adapter supported by the test kernel if networking is needed before that reverse engineering is complete.

## Do not do yet

- Do not connect RS-232 voltage levels, 5 V logic or any adapter VCC to J62/J52.
- Do not infer pin 1 from a mirrored bottom assembly view alone.
- Do not run the encrypted production updater merely to see what happens.
- Do not use U-Boot variables containing raw eMMC update operations.
- Do not assume external `USB OTG 2` supports i.MX6 Serial Downloader/device mode.
- Do not solder Ethernet flying wires or headers; first verify the compatible MagJack, center-tap/chassis treatment, pad geometry and adapter layout.
- Do not flash or overwrite the only eMMC before a verified, restorable image exists.
