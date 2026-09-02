# Minimal DTB requirements for offline review

## Purpose and boundary

This document specifies evidence gates for a future minimal device tree. It is not a DTS, does not select `P`, `W`, `R` or `N` as a base, and does not authorize a build or boot. Every inherited node starts disabled or absent unless this document identifies a boot-critical reason to include it.

The exact Linux 6.6.142 source tree is unavailable. Binding paths and active-kernel Kconfig evidence are catalogued in [kernel-source-provenance.md](kernel-source-provenance.md); no `dtbs_check` result may be claimed until that source is reacquired.

## Classification vocabulary

| Classification | Meaning |
| --- | --- |
| `required and confirmed` | Independent evidence establishes the hardware/semantic requirement and it is necessary for the first RAM-only UART boot. |
| `provisionally required` | Needed for the proposed boot path, but one electrical, schema or runtime detail remains unresolved. |
| `deliberately omitted/disabled` | Not needed for the first candidate or unsafe to own before evidence is stronger. |
| `blocked by missing evidence` | Inclusion would require missing SoM documentation, a component identity, schema source or runtime observation. |
| `rejected from inherited DTBs` | An inherited value conflicts with stronger evidence and must not be copied. |

## First-candidate scope

The first future candidate shall describe only:

1. the i.MX6 DualLite SoC and its architecture-required CPU, interrupt-controller and timer services;
2. a **provisional** 2-GiB RAM range beginning at `0x10000000`, with explicit validation and stop conditions;
3. UART4 at `0x021f0000`, with exactly `serial3`/`ttymxc3`, as early and final console;
4. only a SoM PMIC dependency proven necessary to keep that boot alive.

It shall not enable eMMC, USB, display, touch, I2C clients, radios, audio, camera, FEC or driven carrier GPIOs. Loading a kernel/DTB/initramfs into RAM is a U-Boot operation performed before Linux; Linux does not need to own the loading medium in this first candidate.

## Boot-critical requirement matrix

| Node/property or behavior | Classification | Source evidence | `P/W/R/N` comparison | Semantic/schema requirement | Power/reset/regulator ownership | Promotion observation | Cold boot versus kexec |
| --- | --- | --- | --- | --- | --- | --- | --- |
| SoC identity: i.MX6 DualLite | `required and confirmed` | Installed U-Boot and both captured kernels identify i.MX6DL rev 1.3 and two CPUs; [runtime baseline](runtime-baseline.md#bootloader-facts). Carrier confirms a Leila SoM but not its internal design; [hardware map](hardware-map.md#imx6-som). | All four describe i.MX6DL-compatible SoC content. | Use the Linux 6.6 i.MX6DL SoC description and board compatibility no broader than the evidence. A custom model string is informational, not proof of a production identity. | No carrier GPIO/regulator ownership is implied. | Capture model/compatible, CPU count and revision from the RAM-only boot. | Must succeed from cold boot. Kexec cannot prove reset defaults or the SoC description's cold-start sufficiency. |
| CPU nodes | `required and confirmed` | Rescue and normal kernels activate two CPUs; [runtime baseline](runtime-baseline.md#rescue-linux-facts). | All inherit two i.MX6DL CPU nodes. | Retain architecture CPU topology from the exact upstream i.MX6DL source; do not copy board-specific OPP/voltage constraints until PMIC ownership is known. | CPU rail mapping is SoM-local and unknown. | Both CPUs start without regulator or clock errors; record `/sys/devices/system/cpu`, clocks and thermal state read-only. | Cold boot required for final acceptance; kexec may inherit clock/rail setup. |
| GIC and architecture timer | `required and confirmed` for function; exact source definition pending | Both Linux kernels start interrupts/timers and SMP. These are SoC-internal, not carrier peripherals. | Present through SoC descriptions in all four. | Use unmodified architecture nodes from the exact Linux 6.6 i.MX6DL include graph. Do not restate interrupt tuples or clocks in the board file. | None at carrier level. | No early timer/GIC errors; monotonic clock and interrupts progress through an uninterrupted UART shell. | Cold boot is required; kexec is supporting evidence only. |
| RAM base `0x10000000` | `required and confirmed` | Installed U-Boot `bdinfo` reports one bank at `0x10000000`; rescue Linux uses the same base; [runtime baseline](runtime-baseline.md#snapshot-2---interactive-u-boot-inventory-2026-09-02). | `P/W/R/N` agree on the base. | Root memory node must use the parent address/size cell format and describe only RAM intended for Linux. | DRAM rails/routing are SoM-local and unknown. | `/proc/iomem` and early memory log agree on the base. | Cold boot preferred; kexec may pass a different map and reservations. |
| Provisional RAM size 2 GiB, ending at `0x90000000` exclusive | `provisionally required` | Installed U-Boot and rescue Linux independently report 2 GiB; normal Linux reports 1 GiB because `N` describes only 1 GiB; [DTB matrix](dtb-evidence-matrix.md#functional-block-matrix). No full-range test or Leila memory design exists. | `R` says 2 GiB. `P/W/N` say 1 GiB and conflict with live firmware/rescue evidence. | Candidate semantics may describe 2 GiB only with a review note that usable RAM excludes verified reservations. Do not infer that every address is safe merely from capacity reporting. | No regulator ownership. | Before wider use, capture `/proc/iomem`, memblock/reserved-memory/CMA logs and perform a bounded non-destructive upper-GiB RAM test from RAM. Stop on ECC/bus fault, corruption, unexplained reservation overlap or reset. | Must ultimately be validated from cold boot. A kexec boot can inherit altered reservations and is insufficient alone. |
| `/reserved-memory` and CMA | `blocked by missing evidence` except architecture-required reservations | Rescue reports 64 MiB CMA; exact firmware/SoM reservations have not been reconciled. Exact Linux source/schema is absent. | Values and enabled multimedia nodes differ among inherited DTBs. | First candidate shall not copy multimedia/GPU/VPU/CMA carveouts. Include only a reservation required by the exact SoC/kernel/initramfs boot and justified by address-range evidence. Any default CMA must be recorded explicitly at review. | None. | Compare U-Boot load addresses, FDT/initramfs placement, early memblock log and `/proc/iomem`; prove no overlap. | Cold boot required because U-Boot placement and kexec placement differ. |
| UART hardware at `0x021f0000` | `required and confirmed` | Current schematic p. 23 routes UART4 to J62/J52; J62 is physically populated and bidirectionally verified; [access paths](access-paths.md#recommended-first-access-j62-console). | All four enable this UART and select it as stdout. | Use the i.MX UART binding/driver requirements from exact Linux 6.6 source: compatible, address, interrupt, clocks, pinctrl and enabled status. Baud/format remains `115200n8` in the boot command/console configuration. | No enable GPIO or peripheral regulator. | Capture earlycon, console hand-off, `/proc/consoles`, driver binding and an uninterrupted root shell. | Must be proven from cold boot; the first kernel must not depend on a previous kernel's pinctrl. |
| Alias exactly `serial3 = UART4` | `required and confirmed` | `P/W/R` expose UART4 as `serial3`; rescue uses `ttymxc3`. `N` aliases the same UART as `serial0` and `serial3`, and the kernel enumerates it as `ttymxc0`, losing the requested console; [runtime baseline](runtime-baseline.md#normal-linux-facts-and-device-tree-discrepancies). | `P/W/R` agree. `N` conflicts and is rejected. | `/aliases` shall contain exactly one serial alias for this UART: index 3. No alias may map UART4 to `serial0`, and no other enabled UART may take `serial3`. | None. | UART appears only as `ttymxc3`; early and final console both remain interactive. | Cold boot acceptance mandatory. Kexec may preserve an early console and conceal alias errors. |
| `/chosen/stdout-path` to UART4 | `required and confirmed` | All four select the UART; runtime proves rescue console. | Agreement on hardware target, conflict in `N` alias behavior. | Resolve to UART4/`serial3`, with console options supplied once and consistently. Bootloader command line must not override it with a conflicting suffix. | None. | Record effective `/chosen`, `/proc/cmdline`, `/proc/consoles` and system console link. | Cold boot mandatory. |
| UART4 pinctrl mux | `provisionally required` | All four contain a working UART4 pinctrl; J62 runtime proves at least the rescue tuple works. The carrier package proves UART4 nets but the missing SoM design limits pad/electrical certainty. | Functional agreement exists, but exact pad-control values have not been audited against the unavailable schema/source. | Use one traceable pinctrl group whose mux routes UART4 RX/TX only. Do not include unrelated flow control or supply pins. | None. | Compare exact tuples across `P/W/R/N`, carrier netlist and cold-boot pinctrl owner/debug output before promotion. | Cold boot required to prove Linux establishes mux/pad state itself. |
| PMIC controller/client | `deliberately omitted/disabled` in the first candidate unless dependency analysis proves otherwise | Normal Linux binds PFUZE100; rescue reports an ID/probe failure yet still reaches initramfs, showing that a successful PMIC probe is not currently proven boot-critical; [runtime baseline](runtime-baseline.md#peripheral-snapshot). | All four describe PFUZE at I2C2 `0x08`, but rail constraints/consumers differ. | Do not enable I2C2/PMIC merely because inherited DTBs contain it. If exact-source dependency analysis proves it necessary, include only compatible/address and regulator children/consumers required for CPU/SoC survival. | Bootloader-established rails must remain unchanged. No voltage writes, always-on claims or consumer reassignment without Leila evidence. | Obtain Leila schematic/BOM or capture read-only PMIC identity/consumer links and prove the candidate does not change voltage/state. | Cold boot is necessary to detect dependence on bootloader-initialized rails; kexec is especially weak evidence here. |
| Boot arguments | `required and confirmed` semantically | Existing rescue proves `console=ttymxc3,115200n8 rdinit=/init`; current normal `root=... rw` is unsafe; [runtime baseline](runtime-baseline.md#boot-sequence). | DTB bootargs differ by role and are not hardware truth. | First candidate must request UART4 console and RAM init only. It must contain no `root=/dev/mmc*`, `rw`, `resume`, installer, recovery or automatic kexec instruction. Prefer a reviewed one-shot U-Boot command line over persistent environment changes. | No device power ownership. | Capture exact effective command line and confirm the root filesystem is initramfs/tmpfs only. | Cold boot required. |

## Explicitly disabled first-candidate blocks

| Block | Classification | Reason and evidence gate |
| --- | --- | --- |
| USDHC3/eMMC | `deliberately omitted/disabled` | Not required to reach a RAM root shell. It becomes the next candidate only after the RAM environment can force user, boot0 and boot1 devices read-only and verify that state; see [RAM-rescue requirements](ram-rescue-requirements.md). |
| USDHC1/WL1837, Bluetooth and RF | `deliberately omitted/disabled` | RF must remain disabled by default. GPIO polarity/IRQ/firmware remain unresolved. |
| USB controllers and hubs | `deliberately omitted/disabled` | Not needed for the first UART-only proof. Reset/VBUS polarity and root-to-hub mapping remain unresolved. A later evidence-export candidate may enable one reviewed host path at a time. |
| I2C1/I2C3 and all carrier clients | `deliberately omitted/disabled` | No sensor, RTC, gauge, touch, codec or PWM client is boot-critical. This also prevents probe side effects. |
| LVDS, PWM/backlight, GPU/VPU and touch | `deliberately omitted/disabled` | Panel identity/timing and cold-init behavior are unverified; these blocks also introduce memory reservations and driven power controls. |
| Audio, SSI/AUDMUX, MAX98089 and TPA3116D2 controls | `deliberately omitted/disabled` | Not boot-critical; clock/routing/amplifier ownership is unresolved. |
| GPIO keys/rotaries/PCA9685 LEDs | `deliberately omitted/disabled` | UART is the only first-candidate input/output path. Active config lacks the in-tree rotary encoder driver, and PCA9685 inherited address `0x70` is rejected. |
| Telit, Keystone and camera | `deliberately omitted/disabled` | Population/protocol/power sequencing is incomplete; no guessed commands or rail changes. |
| FEC, PCIe, NAND, HDMI and unrelated inherited nodes | `rejected from inherited DTBs` | They are unnecessary for the RAM shell and include generic/obsolete carrier content. FEC MAC registration does not prove a usable PHY/port; the radio boots from eMMC, not GPMI NAND. |

## Requirements for the later read-only eMMC candidate

These requirements do not expand the first candidate:

| Item | Classification | Requirement |
| --- | --- | --- |
| USDHC3 address and role | `provisionally required` | Use controller `0x02198000`, eight-bit bus and non-removable semantics, supported by `P/W/N` and both kernel detections. |
| Card-detect/write-protect GPIOs | `rejected from inherited DTBs` | Do not copy `R`'s removable-media CD/WP description. |
| `vmmc-supply`/`vqmmc-supply` | `blocked by missing evidence` | Do not translate `P/W` legacy properties or invent fixed rails until Leila regulator routing/consumer evidence exists. |
| Timing modes | `blocked by missing evidence` | Begin at the least demanding mode supported by exact source and runtime evidence; do not claim HS200/DDR capability from device identity alone. |
| Block-device protection | `required and confirmed` as an environment policy | Linux must set and verify block-layer read-only state before partition/filesystem inspection; separate boot-device controls and hardware WP limits are specified in the RAM-rescue document. |

## Rejected inherited properties

1. `P/W/N` 1-GiB memory length as a final capacity statement. It may be retained only as conflicting historical software evidence.
2. `N`'s `serial0` alias for UART4 and every command line that requests a nonexistent `ttymxc3` after that aliasing.
3. `R`'s four-bit/removable USDHC3 properties.
4. `P/W` obsolete `vmmc`/`vqmmc` spelling or inherited regulator ownership without schema/electrical proof.
5. USB fixed-regulator nodes whose GPIO polarity specifier conflicts with `enable-active-high`.
6. `R`'s Egalax touch, CS42888 audio, broad I2C mux/client population and unrelated automotive nodes.
7. `P` SGTL5000/old monitor addresses and `W/N` PCA9685 `reg = 0x70`.
8. Any enabled node justified only by an old-repository comment, success label, driver presence or DTB presence.

## Offline review and promotion gates

Before creating a deployable DTS:

1. reacquire/hash the exact Linux 6.6.142 source and toolchain per [the provenance audit](kernel-source-provenance.md#reproducibility-gate);
2. resolve the complete upstream include graph and record every board override;
3. run schema validation against that exact tree, with no unexplained warning;
4. compile and decompile the candidate, then compare semantic properties to this requirements document;
5. review load addresses, 2-GiB range and every reservation for overlap;
6. prove the initramfs policy in offline tests before any radio boot;
7. approve a non-persistent U-Boot command separately; do not save environment changes.

Stop if a requirement would enable an unreviewed regulator/GPIO, if UART4 is not the uninterrupted console, if the effective command line names an installed root filesystem, or if the candidate contains an unexplained enabled node.
