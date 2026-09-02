# Radio4G runtime baseline

## Snapshot 1 - serial cold boot, 2026-09-02

### Scope and provenance

This is the first runtime snapshot of photographed unit `RDNBOARDV4G 000160`. It was captured through J62 with a Prolific USB-TTL cable on Windows COM8 at 115200 8N1 with no flow control. The capture began at power-on and contains U-Boot, a custom rescue kernel, and the beginning of a second custom kernel entered with `kexec`.

Both captured Linux kernels and their DTBs are experimental bring-up artifacts previously installed for Wi-Fi/module-path debugging. They may be faulty, incomplete or internally inconsistent. They are not the original production software, not an authoritative hardware description, and not the final Linux setup selected by this project. Their successful detections are useful runtime evidence; their failures must be separated into possible software-description defects versus possible hardware behavior before any conclusion is promoted.

The user reports that the second system continued to start normally, but the supplied capture ends during its kernel initialization at 1.961 seconds. This snapshot therefore does not independently verify completion of the second boot, a login prompt, userspace services, or an interactive root shell.

The raw PuTTY capture remains outside Git and was not copied into the repository. Its evidence identity is:

| Property | Value |
| --- | --- |
| PuTTY capture time | 2026-09-02 18:00:05 local time |
| Raw size | 52,782 bytes |
| Raw line count as received | 810 |
| SHA-256 | `5FAF6A593AC37753464882847AF370E879F95030B0245D7DCD6610C067028E50` |
| Capture completeness | complete through rescue-to-normal `kexec`; truncated during the second kernel at 1.961 s |

The SoC serial printed by U-Boot and the second root filesystem UUID are intentionally omitted here as unit-specific identifiers. The raw capture contains both and must remain private evidence.

### Boot sequence

```text
power-on reset
  -> development U-Boot on eMMC
  -> rescue Linux 6.6.142 + built-in initramfs (2 GiB visible)
  -> mounts eMMC partition /dev/mmcblk2p4 read-only
  -> loads normal kernel and DTB
  -> unmounts p4, offlines CPU1, kexec
  -> normal Linux 6.6.142 with /dev/mmcblk2p4 as read-write root
     (capture ends during driver probing)
```

No storage write is visible in the captured rescue-first path. It mounted partition 4 read-only, loaded the normal artifacts, unmounted it and used `kexec`. This is a single observed boot, not yet the three-repeat acceptance required by [evidence_to_linux_plan.md](evidence_to_linux_plan.md).

## Bootloader facts

| Observation | State | Confidence / qualification |
| --- | --- | --- |
| U-Boot version | `2015.04_LNK001-R3-LLAD00A1-devel-md_d455535600`, built 2018-10-31 16:26:59 | runtime-detected, high |
| Bootloader provenance | development build, not the retained production `LLAD0061-prod` build described in [access-paths.md](access-paths.md) | contradiction, high |
| CPU | Freescale i.MX6DL revision 1.3 at 792 MHz | runtime-detected, high |
| DRAM | 2 GiB | runtime-detected by U-Boot and independently matched by the rescue kernel, high |
| Reset | power-on reset (`POR`) | runtime-detected for this boot only |
| Initial medium | eMMC | runtime-detected, high |
| Board identity | `LINK` | runtime-detected U-Boot string; meaning/revision mapping unknown |
| PMIC | PFUZE100, U-Boot device ID 10/revision 21 | runtime-detected, high |
| Console | serial input/output/error | runtime-detected, high |
| MMC controllers | `FSL_SDHC: 0` and `FSL_SDHC: 1` | runtime-detected; U-Boot/Linux numbering differs |
| Network default | FEC marked prime | firmware/runtime configuration only; no physical Ethernet link was demonstrated |

U-Boot reported successful LVDS power-up, 1.8-V enable, 5-V USB enable, and enablement of both USB hubs. It deliberately reported `DAB_EN: DISABLE`, `DVD_EN: DISABLE`, forced the LE910-EU V2 modem off, and forced the Cleo camera module off. These messages establish bootloader intent, not measured rail or peripheral state.

U-Boot also printed `unsupported panel tania`, `Recovery key pressed`, `Button USB Recovery State: 0`, and `Fastboot: Recovery command file found!`, then selected `Normal Boot`. The apparently conflicting recovery messages are not yet explained. No recovery or flashing action is visible in this capture.

The normal U-Boot path selected `mmc1(part 0)` and loaded three artifacts:

- 10,496,976-byte kernel image;
- 6,217,348-byte initramfs;
- 44,745-byte flattened device tree.

Hashes and exact eMMC paths were not captured.

## Rescue Linux facts

| Property | Observation |
| --- | --- |
| Kernel | Linux 6.6.142, custom build `#3`, SMP, built 2026-07-13 |
| Toolchain | Arm GNU 14.3.1 / binutils 2.44 |
| Machine model | `TANIA/LEILA i.MX6DL Radio4G rescue` |
| Command line | `console=ttymxc3,115200n8 rdinit=/init` |
| CPU topology | two Cortex-A9-class ARMv7 CPUs activated |
| Memory | 2,097,152 KiB physical; 1,983,936 KiB available after reservations; 64 MiB CMA |
| Console | UART at `0x021f0000` enumerated as `ttymxc3` and became the kernel console |
| Root | built-in initramfs; `/init` starts `radio4g-rescue` |

The rescue environment mounted `/dev/mmcblk2p4` read-only at approximately 14.05 seconds, loaded the second kernel and DTB, unmounted the filesystem, offlined CPU1 and invoked `kexec` at approximately 14.55 seconds.

## Normal Linux facts and device-tree discrepancies

| Property | Observation | Assessment |
| --- | --- | --- |
| Kernel | Linux 6.6.142, custom build `#5`, SMP, built 2026-08-04 | runtime-detected |
| Machine model | `MAS TANIA/LNK001 Radio4G production (Linux 6.6 port)` | custom Linux-port identity, not proof of an original production image |
| Command line | `console=ttymxc3,115200 earlycon root=/dev/mmcblk2p4 rootwait rw` | runtime-detected |
| Root target | eMMC partition 4, requested read-write | mount completion is beyond the supplied capture |
| CPU topology | two CPUs activated | runtime-detected |
| Memory described | 1,048,576 KiB physical; 951,588 KiB available; 64 MiB CMA | contradicts U-Boot and rescue kernel's 2 GiB |
| UART alias | physical UART at `0x021f0000` enumerated as `ttymxc0` | contradicts the `console=ttymxc3` argument and authoritative UART4/`serial3` mapping |

The normal DTB/kernel exposes only 1 GiB even though U-Boot and the rescue DTB report 2 GiB. The simplest current explanation is an incorrect normal-DTB memory node or an intentional limit; this is not evidence that half the installed RAM is absent. A memory test has not yet independently validated every address in the reported 2-GiB range.

The same J62 UART appears as `ttymxc3` in rescue but `ttymxc0` in the normal kernel. Because its MMIO address remains `0x021f0000`, the hardware UART did not change. The normal DTB's aliases are missing or different. Its command line still requests `console=ttymxc3`, and the log does not show that console being enabled after earlycon. This may cause loss of the interactive serial console later in the normal boot and should be corrected in the test DTB rather than worked around in hardware.

## Storage

The eMMC was runtime-detected in both kernels as:

| Property | Value |
| --- | --- |
| Linux device | `mmcblk2` |
| CID name displayed by kernel | `8GSD4R` |
| User capacity | 7.28 GiB |
| Boot partitions | `mmcblk2boot0` and `mmcblk2boot1`, 31.9 MiB each |
| RPMB | `mmcblk2rpmb`, 512 KiB |
| Partition discovery | `p1 p2 p3 <p5 p6 p7 p8 p9 p10> p4` |
| Observed normal root | partition 4 |

This promotes the approximately read Samsung storage marking in [unit-photo-inspection-2026-09-02.md](unit-photo-inspection-2026-09-02.md) to `runtime-detected` as an approximately 8-GB eMMC device. Filesystem types, partition offsets, labels and hashes remain uncollected.

## Peripheral snapshot

| Peripheral/path | Runtime evidence | State after snapshot 1 |
| --- | --- | --- |
| J62 UART4 | complete U-Boot and kernel output received at 115200; rescue attached `ttymxc3` | functionally-verified for receive; interactive TX not yet captured |
| USB controller 1 | EHCI host controller started | driver-bound |
| USB controller 2 | EHCI host controller started | driver-bound |
| USB2514B U13/U19 | rescue kernel enumerated two `0424:2514` four-port hubs, one on each root bus | runtime-detected and driver-bound; physical downstream port mapping remains unknown |
| eMMC | 7.28-GiB `8GSD4R`, boot areas, RPMB and partitions enumerated | runtime-detected and driver-bound |
| Wi-Fi SDIO | normal kernel detected a high-speed SDIO card on `mmc0`; wl18xx/wlcore attempted initialization | runtime-detected; not functionally verified |
| Touch, normal DTB | `edt_ft5x06` at I2C2 address `0x38` registered an input device | driver-bound; touch events not tested |
| Touch, rescue DTB | `egalax_ts` at I2C1 address `0x04` failed to read its firmware version | failed probe; conflicts with normal DTB |
| LVDS/display | normal and rescue DRM/IPU/LDB components bound and framebuffer consoles appeared | driver-bound; correct timing and visible image not documented in the log |
| GPU | Vivante GC880 and GC320 bound to etnaviv | driver-bound; rendering not tested |
| Camera/media | IPU CSI and processing nodes registered `/dev/video0` through `/dev/video4` | driver-bound SoC blocks only; no camera sensor was proven |
| GPIO keys | rescue registered a `gpio-keys` input device | driver-bound; no button event tested |
| RTC, normal DTB | PCF85063 at I2C0 `0x51` registered as rtc0 but reported power loss and invalid time; SNVS registered as rtc1 | driver-bound with fault/invalid-state indication |
| Power monitors | INA226 devices responded/bound at I2C0 `0x40` and `0x44` | driver-bound; readings not captured |
| PMIC, normal DTB | PFUZE100 driver found the PMIC | driver-bound |
| PMIC, rescue DTB | PFUZE100 probe reported unrecognized ID and failed with `-11` | rescue-only failure/contradiction |
| Ethernet/FEC | rescue created `eth0` and registered a PTP hardware clock | controller driver-bound only; no PHY, carrier, packets or physical interface proven |
| PCIe | host bridge initialized but PHY link never came up | no endpoint/link detected |
| Bluetooth | protocol stack and HCI UART protocols registered | software support only; no HCI device/controller attachment proven |
| Audio, rescue DTB | CS42xx8 probe failed, ESAI DMA setup failed, ALSA reported no soundcards | blocked; also inconsistent with the carrier's MAX98089 design |
| DAB | U-Boot reported DAB disabled | not runtime-detected by Linux in this capture |
| Cellular | U-Boot forced LE910-EU V2 off | not runtime-detected by Linux in this capture |
| Optical drive | U-Boot reported DVD disabled | not runtime-detected by Linux in this capture |

Device-tree presence, controller registration and creation of `/dev/video*` or `eth0` are not treated as proof that the corresponding off-chip peripheral works.

## Wi-Fi debug result

The normal kernel progressed far enough to prove the SDIO transport is not wholly absent:

1. `mmc0` registered an SDHCI controller with an MMC power sequence.
2. A high-speed SDIO card appeared at address `0001`.
3. The wl18xx driver requested `ti-connectivity/wl1271-nvs.bin`; it was absent (`-2`).
4. It requested `ti-connectivity/wl18xx-conf.bin`; it was absent (`-2`) and wlcore fell back to default configuration.
5. `wl1271_sdio` then timed out in `wl12xx_sdio_power_on` with `get_sync(-110)`.

The log confirms that the experimental images did not supply the requested NVS, configuration and regulatory-database files at those paths. It does not yet prove that every absent file is mandatory for successful operation: wlcore explicitly falls back after the missing configuration file. The `-110` synchronization timeout is a separate failure and could involve other firmware availability later in the truncated boot, power/reset sequencing, interrupt configuration, SDIO communication or DT pin/GPIO definitions. This single log does not prove a defective WL1837 module.

## Other warnings requiring triage

- The normal DTB's PCA9685 PWM device at I2C2 `0x70` returned `-ENXIO` during register access.
- The rescue DTB's PCA953x devices at I2C-mux bus 4 addresses `0x30`, `0x32` and `0x34` failed register writes.
- The rescue DTB's ISL29018 at bus 4 address `0x44` failed with `-6`.
- The rescue DTB could not claim `MX6DL_PAD_NANDF_ALE` for GPMI NAND because the pin was already owned. Since the unit boots from eMMC, the enabled NAND node may be stale or generic.
- Both kernels report several fixed device-tree dependency cycles and regulator GPIO polarity warnings.
- Both kernels report an LDB/IPU device-link warning, although DRM and a framebuffer still initialize.
- `regulatory.db` is absent in both captured kernels.

Many rescue-only failures are consistent with a broad or inherited rescue DTB rather than confirmed missing hardware. They must be checked against the v4 schematic and the normal DTB before changes are proposed.

## Contradictions and confidence

### Confirmed contradictions

1. Running development U-Boot versus the retained production U-Boot artifact.
2. Physical/U-Boot/rescue 2-GiB RAM versus normal DTB's 1-GiB memory map.
3. Authoritative/rescue `ttymxc3` console alias versus normal DTB's `ttymxc0` enumeration at the same UART address.
4. Rescue CS42xx8 audio expectation versus the v4 carrier's documented MAX98089 audio hardware.
5. Rescue Egalax touch expectation versus the normal DTB's responding FT5x06-compatible touch controller.

### Confidence

- **High:** serial path works for reception; CPU model/revision; consistent 2-GiB U-Boot/rescue RAM report; 7.28-GiB eMMC; partition count; rescue-to-normal kexec design; two USB2514B hubs; normal SDIO enumeration. This is not a full RAM or storage integrity test.
- **Medium:** normal-DTB memory and alias defects are the cause of the 1-GiB/console discrepancies. The evidence strongly points there, but the active DTBs have not yet been extracted and decompiled.
- **Low/unknown:** peripheral functional health, completed normal boot, root access, Wi-Fi timeout root cause, recovery-key meaning and downstream USB topology.

## Next non-destructive capture

Repeat two more cold boots with PuTTY logging to test stability. On a separate boot, interrupt U-Boot during the three-second countdown and capture only:

```text
version
printenv
help
bdinfo
```

Do not run `saveenv`, recovery/update variables, erase/write commands, partitioning commands or fastboot. The environment will reveal the exact rescue load path and may explain the recovery messages without changing persistent state.

If the normal kernel retains an interactive shell despite the alias mismatch, the next read-only Linux snapshot should collect `/proc/cmdline`, `/proc/meminfo`, `/proc/device-tree/model`, `dmesg`, `lsblk`, `mount`, `/proc/partitions`, `/sys/kernel/debug/mmc*` where available, `lsusb -t`, `ip link`, `rfkill`, `iw dev`, `/sys/bus/sdio/devices`, `/sys/bus/platform/drivers`, `/proc/interrupts`, and hashes of the active kernel/DTB. Exact commands should be adapted to the tools present in that custom root filesystem.
