# Linux 6.6.142 source, binding and driver audit

## Scope and result

This is an offline provenance and availability audit, not approval of the legacy Linux architecture. The search was limited to the RadioNovelli workspace and the two explicitly authorized external locations. It used `rg --files --hidden --no-ignore`, a recursive search for kernel top-level `Makefile` files, exact-size filtering, SHA-256 comparison, Git inspection and read-only extraction of the kernels' embedded `IKCONFIG` payloads.

**Result:** no exact or credibly reproducible Linux 6.6.142 source tree exists in the authorized locations. No directory contains a Linux 6.6 top-level `Makefile`, and no `linux-6.6.142.tar.xz` or equivalent source archive is present. The old Radio4G repository contains exact binaries, exact embedded/saved configurations, build wrappers, a board DTS at two historical Git states and later local patches. Those materials establish artifact and partial build provenance, but not a clean source commit or a reproducible build.

The legacy repository remains `legacy-unverified` for hardware claims. Its value here is limited to proving which bytes and build inputs were used when hashes agree.

A filename inventory for the prioritized component identifiers found no local manufacturer datasheet set or i.MX6 reference manual in the authorized locations. The RN_BOARD schematic/BOM therefore remains the primary local design/manufacturing evidence, while exact electrical limits and optional binding properties that require a manufacturer datasheet remain blocked. Existing external datasheet links in the research notes were not refreshed because this phase is offline; no cached web content was treated as evidence.

## Repository and search state

| Location | Files inventoried | Relevant result |
| --- | ---: | --- |
| `C:\Users\lucap\Documents\RadioNovelli` | 172 | Retained production firmware and research documentation; no Linux source tree. |
| `C:\Users\lucap\Documents\Radio4G-Evidence` | 17,122 | Authoritative off-unit acquisition evidence and vendor artifacts; no Linux 6.6.142 source tree/archive. |
| `C:\Users\lucap\Documents\VSC Repository\Radio4G` | 21,976 | Exact rescue/normal binaries, saved configs, wrappers and DTS/patch fragments; no complete Linux source tree/archive. |

RadioNovelli was at commit `5bcf2c4e664729d6cd4b1884e21d3144abbdeade` with a clean working tree before this audit. The legacy repository was on branch `main` at commit `511b9a6ac2aa610fc931fa267f98edc8b3c75896`, remote `https://github.com/Forest904/Radio4G.git`, with one unrelated untracked `output/` directory and no reported submodules. This Git identity describes the retained wrapper repository, not the missing kernel source.

## Artifact-to-config correlation

| Role | Exact artifact | Size | SHA-256 | Embedded config result |
| --- | --- | ---: | --- | --- |
| Rescue kernel | `linux-bringup/kernel-6.6.142/zImage` | 10,496,976 | `af1e3cdf2712a4caf511f6386c0f23053bac16470cec09a169b6b2f3dcc34875` | Embedded config SHA-256 `32c4bf6b5e96bb0769acff0f3113df1e4b6975b0a3b04d8355a82a0b05d52919`, exactly matching `kernel-6.6.142/config`. |
| Rescue DTB (`R`) | `linux-bringup/kernel-6.6.142/imx6dl-tania-rescue.dtb` | 44,745 | `cda83dc0a23ed144e9d9dc4d0db3baec4c869483c08940803b7bdb846c5f6df1` | Exact DTB copy; the wrapper-generated DTS is retained only as the closest candidate source. |
| Active normal kernel | retained off-unit copies under legacy `_local/` evidence | 9,434,496 | `54ae5867286c776d341d2b3cd85dc32b5373598948da10fc9284aa3230511217` | Embedded config SHA-256 `c5f80cb01bc0924a406b30f69f275eb3df3cbc4080c9960167c2fc2d41c8fb04`, exactly matching `production-6.6.142/config`. |
| Active normal DTB (`N`) | retained off-unit copies under legacy `_local/` evidence | 38,309 | `b3bce8497e017a1b08c32e3377d91be90aba578ef4ab88d675f2dd19329cbec2` | Exact DTB copies exist; the closest tracked DTS is the state at legacy commit `c40884a0439170e137e9aec0b08129e93204c730`. |

The exact config match is stronger than filename correlation: `CONFIG_IKCONFIG=y` permits extraction from each zImage, and the extracted bytes hash exactly to the retained saved config. Both configs identify ARM GNU Toolchain 14.3.Rel1 GCC 14.3.1 (`Build arm-14.174`) and binutils 2.44, ARM/AArch32 with AEABI and modules enabled. The rescue and active-normal runtime build identities remain those recorded in [runtime-baseline.md](runtime-baseline.md): Linux 6.6.142 build `#3` dated 2026-07-13 and build `#5` dated 2026-08-04 respectively.

The current ignored `production-6.6.142/zImage` is **not** the active normal kernel: it is 9,434,808 bytes with SHA-256 `aea1db658d0c1214dfddb92bfc999c64f421896c2ed87185bf3382d9ba7ff20a`. It embeds the same saved config, demonstrating that a config match alone does not reproduce the active binary.

## Candidate source/input sets

### Rescue candidate

| Field | Evidence and assessment |
| --- | --- |
| Expected absolute source path | `C:\Users\lucap\Documents\VSC Repository\Radio4G\linux-bringup\scripts\build_tania_kernel.sh` expects `$HOME/radio4g-kernel/linux-6.6.142`; that source path is outside the authorized Windows locations and was not inspected. No corresponding authorized source tree exists. |
| Source control identity | Unknown. The wrapper extracts a tar archive and does not require a kernel Git checkout, so no kernel remote, branch, commit or tag is recorded. |
| Clean/dirty status and submodules | Unknown/not applicable for the absent tar-extracted source. |
| Version, architecture and defconfig | `KVER=6.6.142`, `ARCH=arm`, `CROSS_COMPILE=arm-none-linux-gnueabihf-`, baseline `imx_v6_v7_defconfig`, followed by scripted config changes and `olddefconfig`. |
| Saved config | Exact: `linux-bringup/kernel-6.6.142/config`, SHA-256 `32c4bf6b...d52919`; exact match to rescue zImage `IKCONFIG`. |
| Toolchain/host tools | Compiler/binutils identity is exact from the config/runtime. The wrapper's toolchain directory and copied host-tools root are absent, so their binaries/hashes are unavailable. |
| Build commands | The wrapper builds `zImage` plus `imx6dl-tania-stage1.dtb`, `imx6dl-tania-rescue.dtb`, `imx6dl-tania-assembled.dtb` and `imx6dl-tania-m3-probe.dtb`. |
| DTS include graph | Wrapper-generated rescue DTS directly includes `imx6dl-sabreauto.dts`, which recursively depends on upstream i.MX6 DTSI files. Those included files are absent, so the exact transitive graph and source hashes cannot be recovered. |
| Local patches/out-of-tree drivers | The current rescue wrapper writes board DTS files into the source tree. No rescue-specific patch set or out-of-tree driver is recorded. The wrapper changed in legacy commits after initial bring-up; it is a candidate, not proof of the exact `#3` source state. |
| Firmware paths | Kernel config provides drivers; runtime requested firmware separately. No kernel-source firmware tree is retained. |
| Hash match | Produced-artifact copies match the installed rescue hashes, but no rebuild from the missing inputs has been performed. |

### Active-normal candidate

| Field | Evidence and assessment |
| --- | --- |
| Closest tracked state | Legacy commit `c40884a0439170e137e9aec0b08129e93204c730` (2026-08-04) introduced the production wrapper/DTS closest in time to the active kernel's embedded build timestamp. This is wrapper-repository provenance, not a kernel commit. |
| Expected source path | The production wrapper expects `$HOME/radio4g-kernel/linux-6.6.142`; no authorized copy exists. |
| Source control identity | Unknown for the kernel source; the wrapper extracts `linux-6.6.142.tar.xz`, which is absent and has no retained hash. |
| Version, architecture and defconfig | Linux 6.6.142, `ARCH=arm`, `imx_v6_v7_defconfig`, scripted options, then `olddefconfig`. |
| Saved config | Exact: `linux-bringup/production-6.6.142/config`, SHA-256 `c5f80cb0...c8fb04`; exact match to the active zImage `IKCONFIG`. |
| Compiler/binutils | Exact identity: Arm GNU 14.3.1 / binutils 2.44. Toolchain binaries are absent. |
| Reproducibility variables | The current wrapper records build user/host, build number `5` and timestamp. Their presence explains the runtime identity but does not prove the source contents. Private/unit-specific command-line values in legacy scripts are not copied into this repository. |
| DTS include graph | At `c40884a...`, `imx6dl-tania-production.dts` directly includes `imx6dl.dtsi` plus GPIO/IRQ headers. The transitive upstream include graph is absent. |
| Local patches/out-of-tree drivers | At `c40884a...`, no kernel patches were tracked. Two ASoC patches and substantial DTS changes first appear later at `1fbb7745...`; they therefore cannot be attributed to the active `#5` kernel without separate evidence. No complete out-of-tree driver source was found. |
| Artifacts | The active zImage/DTB hashes are exact off-unit identities. The current ignored production zImage/DTB are later candidates and must not replace them by name. |
| Rebuild match | Not tested and currently impossible offline because the source archive/tree and tool binaries are absent. Status: **closest candidate only**. |

## Binding and driver availability audit

The table names the expected Linux 6.6 binding and in-tree driver locations so the missing source can be reacquired and checked. Because the exact source tree is absent, schema property sets are **provisional paths**, not a completed `dtbs_check` result. Configuration state is exact for the active normal kernel because its embedded config matches the saved file.

| Functional block | Expected Linux 6.6 schema / driver source | Active-normal Kconfig evidence | Binding/property finding and legacy issue |
| --- | --- | --- | --- |
| Memory and reserved memory | `Documentation/devicetree/bindings/root-node.yaml`; `reserved-memory/reserved-memory.yaml`; core OF/memory code | `CONFIG_CMA=y`, `CONFIG_OF_RESERVED_MEM=y` | Root memory requires device-type and address/size `reg`; reserved-memory needs valid child ranges and `no-map`/`reusable` semantics where applicable. `P/W/N` truncate RAM to 1 GiB; 2 GiB remains provisional pending upper-memory validation and reserved-range review. |
| UART4 console | `serial/fsl-imx-uart.yaml`; `drivers/tty/serial/imx.c` | `CONFIG_SERIAL_IMX=y`, `CONFIG_SERIAL_IMX_CONSOLE=y` | Requires compatible/reg/interrupts/clocks and valid pinctrl for enabled use. `N`'s duplicate `serial0`/`serial3` alias is rejected; only `serial3 = &uart4` is permitted. |
| USDHC3/eMMC | `mmc/fsl-imx-esdhc.yaml`; `drivers/mmc/host/sdhci-esdhc-imx.c` | MMC/SDHCI/eSDHC i.MX all built in | `bus-width = <8>` and `non-removable` are supported semantics. `R`'s removable 4-bit/CD/WP description is rejected. `P/W` legacy `vmmc`/`vqmmc` names must be checked against schema (`vmmc-supply`/`vqmmc-supply`) and cannot assign an unknown SoM rail. |
| PFUZE PMIC | `regulator/fsl,pfuze100.yaml`; `drivers/regulator/pfuze100-regulator.c` | `CONFIG_REGULATOR=y`, `CONFIG_REGULATOR_PFUZE100=y` | Address/compatible are corroborated at runtime. Regulator children, constraints and consumers cannot be promoted without the Leila schematic; rescue's failed ID warns against inherited voltage ownership. |
| i.MX6 USB hosts | `usb/ci-hdrc-usb2.yaml` and applicable i.MX USB PHY schema; `drivers/usb/chipidea/ci_hdrc_imx.c` | ChipIdea host and EHCI built in | Both host controllers are runtime-supported, but VBUS/reset GPIO polarity and U13/U19 root mapping remain unresolved. Legacy fixed-regulator GPIO plus `enable-active-high` contradictions must not be normalized without circuit/runtime evidence. |
| USB2514B hubs | USB251x-family schema path to be resolved in the exact tree if DT-managed; expected driver `drivers/usb/misc/usb251xb.c`; generic USB hub driver | `CONFIG_USB_HUB_USB251XB` is not set; generic hub support still enumerated both hubs | Runtime enumeration does not require a DT child when hubs use straps/defaults. Do not invent I2C configuration or infer population from driver availability. |
| LVDS/display/backlight | i.MX LDB schema, `panel/panel-lvds.yaml`, `lvds-data-mapping.yaml`, `leds/backlight/pwm-backlight.yaml`; DRM i.MX LDB/panel/backlight drivers | DRM i.MX, panel LVDS and PWM backlight built in | Panel timing, data mapping, enable GPIOs and supplies must be validated from the fitted label and cold boot. Three inherited timings conflict; kexec-visible output is insufficient. |
| FocalTech touch | `input/touchscreen/edt-ft5x06.yaml`; `drivers/input/touchscreen/edt-ft5x06.c` | `CONFIG_TOUCHSCREEN_EDT_FT5X06=y` | Bus/address/family bind at `0x38`; exact compatible, IRQ trigger, reset polarity, size/orientation remain blocked by label/runtime evidence. `R` Egalax node is rejected. |
| I2C controllers/muxes | `i2c/fsl-imx-i2c.yaml`; `drivers/i2c/busses/i2c-imx.c`; mux schema/driver only where a physical mux is proven | `CONFIG_I2C_IMX=y` | Controller clocks/pinctrl are required. Rescue-only mux children and failed clients do not prove a populated mux and remain disabled/rejected until schematic corroboration. |
| INA226 | `hwmon/ti,ina2xx.yaml`; `drivers/hwmon/ina2xx.c` | `CONFIG_SENSORS_INA2XX=y` | `compatible`, `reg` and optional shunt/current calibration properties apply. `0x40/0x44` and 10 mOhm shunts are design/runtime supported; calibration still requires measurement. `P` addresses are rejected. |
| PCF85063 | `rtc/nxp,pcf85063.yaml`; `drivers/rtc/rtc-pcf85063.c` | `CONFIG_RTC_DRV_PCF85063=y` | `compatible`/`reg` are sufficient for basic binding; clock-output/interrupt properties are optional only if wired. Power-loss runtime state must not be silently cleared. |
| LTC2944 | `power/supply/lltc,ltc294x.yaml`; `drivers/power/supply/ltc2941-battery-gauge.c` | `CONFIG_BATTERY_GAUGE_LTC2941=y` | Address is design-confirmed; sense-resistor/prescaler values are software calibration and remain unverified. |
| PCA9685 | expected `pwm/nxp,pca9685-pwm.yaml`; `drivers/pwm/pwm-pca9685.c` | `CONFIG_PWM_PCA9685=y` | `#pwm-cells` and `reg` must match the reacquired exact-tree schema. `W/N reg=<0x70>` is rejected because design straps select individual address `0x60`; OE ownership remains unresolved. |
| WL1837 SDIO | MMC pwrseq schema plus TI wlcore wireless schema; `drivers/net/wireless/ti/wlcore/`, `wl18xx/` and `wlcore/sdio.c` | `WL18XX`, `WLCORE`, `WLCORE_SDIO` built in | SDIO enumeration and firmware requests are observed. Enable polarity, IRQ trigger, pwrseq ownership and firmware/NVS/config paths remain unresolved; the legacy active-low flag plus active-high enable combination is rejected pending correction. |
| WL1837 Bluetooth/audio | TI shared-transport/serdev binding as supported by exact source; `drivers/bluetooth/hci_ll.c`; ASoC routing for audio | HCI UART, serdev and LL support built in | Legacy `kim`/shared-transport nodes may be obsolete; no attached HCI controller was observed. UART instance, enable and audio clock ownership remain blocked. |
| MAX98089/SSI/AUDMUX | expected MAX98088/MAX98089 codec schema (commonly named for MAX98088), Freescale SSI/AUDMUX/machine-card schemas; `sound/soc/codecs/max98088.c`, `sound/soc/fsl/` | MAX98088 codec, FSL SSI, AUDMUX, FSL card and simple-card built in | Silicon/address are design-confirmed. The active tree's exact schema filename and machine-driver compatibility are unresolved. Later local ASoC patches are post-build candidates, not proof of active support. DAI/clock/DMA/routes require exact-source validation. |
| TPA3116D2 controls | No bus driver is expected for the carrier's analog amplifier; use regulator/GPIO/audio-routing schemas only if ownership is electrically proven | No dedicated driver expected | Power/mute GPIOs and safe sequencing are blocked by circuit decoding and runtime ownership. An enabled audio card must not imply amplifier control. |
| Rotary/button inputs | `input/rotary-encoder.yaml`, `input/gpio-keys.yaml`; rotary-encoder and gpio-keys drivers | gpio-keys built in; `CONFIG_INPUT_GPIO_ROTARY_ENCODER` is not set | `W` rotary nodes cannot work through the in-tree rotary driver in the active config. Long-press power behavior is separate hardware evidence. |
| Telit modem | Generic USB serial/network drivers plus documented GPIO/regulator controls; no fixed USB DT child required | Exact protocol-driver set requires source/config review | Module population and safe power sequence are not proven by a USB driver. Keep disabled. |
| Keystone tuner | No verified upstream binding/driver identified in retained source fragments | No verified support | Missing protocol/datasheet/vendor source blocks any client node or commands. Keep disabled. |
| Parallel camera | `media/video-interfaces.yaml`, i.MX media bindings and a sensor-specific schema; i.MX media drivers | `CONFIG_VIDEO_IMX_MEDIA=y` | SoC media-node registration does not identify a sensor. `W` OV564x and `R` ADV7180 assumptions conflict; keep sensor/rails disabled until photographed. |
| FEC/Ethernet | `net/fsl,fec.yaml`; `drivers/net/ethernet/freescale/fec_main.c` | `CONFIG_FEC=y` | MAC support exists, but PHY identity and carrier magnetics are absent/unknown. Keep disabled in a minimal investigation DTB. |

## Firmware and external-data dependencies

The captured active-normal kernel requested `ti-connectivity/wl1271-nvs.bin`, `ti-connectivity/wl18xx-conf.bin` and later wireless regulatory data paths; absence and timeout behavior are recorded in [runtime-baseline.md](runtime-baseline.md#wi-fi-debug-result). These are root-filesystem inputs, not proof of kernel-source completeness. No authoritative fitted-module NVS/calibration file has been identified. Firmware discovery must record exact filenames and hashes without committing private/calibration content.

## Reproducibility gate

Before any schema claim or rebuilt artifact is called reproducible, acquire into an authorized evidence location and hash:

1. the exact pristine Linux 6.6.142 archive or an identified Git commit/tag;
2. the exact Arm GNU 14.3.Rel1 toolchain and host-tool bundle;
3. the board DTS at the applicable historical state and every patch in application order;
4. exact build environment variables and command line, excluding private/unit identifiers from Git;
5. a clean build whose zImage and DTB hashes match the active artifacts, or a documented explanation of every non-reproducible byte.

Until then, the saved configs are exact, the binaries are exact, the historical source fragments are candidates, and the source provenance remains **blocked**.
