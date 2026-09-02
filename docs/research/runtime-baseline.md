# Radio4G runtime baseline

## Snapshot 1 - serial cold boot, 2026-09-02

### Scope and provenance

This is the first runtime snapshot of the photographed unit. It was captured through J62 with a Prolific USB-TTL cable on Windows COM8 at 115200 8N1 with no flow control. The capture began at power-on and contains U-Boot, a custom rescue kernel, and the beginning of a second custom kernel entered with `kexec`.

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

Hashes were not captured from the radio during this boot. Subsequent offline correlation located exact copies and installation/audit provenance; those results are recorded below. The boot capture itself still does not prove the U-Boot-to-Linux device-number mapping.

## Subsequent offline artifact correlation - 2026-09-02

Read-only inspection of the two explicitly authorized off-unit locations established the following identities. These binaries remain outside Git:

| Active role | Size (bytes) | SHA-256 | Qualification |
| --- | ---: | --- | --- |
| rescue kernel | 10,496,976 | `af1e3cdf2712a4caf511f6386c0f23053bac16470cec09a169b6b2f3dcc34875` | exact copy of the rescue installation artifact |
| rescue initramfs | 6,217,348 | `709ba0290fba022e7590c6ab4ddaac3dcc05e1213586add62ff6189f96a4f400` | exact installed archive; `/init` was inspected read-only |
| rescue DTB | 44,745 | `cda83dc0a23ed144e9d9dc4d0db3baec4c869483c08940803b7bdb846c5f6df1` | exact copy used for DTB comparison |
| normal kernel | 9,434,496 | `54ae5867286c776d341d2b3cd85dc32b5373598948da10fc9284aa3230511217` | exact copies exist in returned/off-unit install evidence |
| normal DTB | 38,309 | `b3bce8497e017a1b08c32e3377d91be90aba578ef4ab88d675f2dd19329cbec2` | exact copies exist in returned/off-unit install evidence |
| normal p4 installation payload | 57,876,931 | `c31b471ec0bfd9ce3242d3604dcef713b139279bad64bd375d467203e1e40ea4` | gzip/tar integrity passed; this is the install payload, not a current post-boot p4 image |

The exact initramfs `/init` mounts `proc`, `sysfs`, `devtmpfs` and a tmpfs `/run`; scans USB and mounts candidate VFAT media read-write; can export diagnostics and hold only when a special backup marker is present; can invoke a write-capable installer for a recognized recovery request; otherwise mounts `/dev/mmcblk2p4` read-only, loads the normal kernel/DTB, unmounts p4, offlines CPU1 and calls `kexec` with `root=/dev/mmcblk2p4 rootwait rw`. It provides neither a general serial shell nor a general pause and does not force the eMMC block device read-only. It must not be treated as an inert preservation environment.

The retained production DTB, recovered working-radio DTB, rescue DTB and active normal DTB are compared property by property in [dtb-evidence-matrix.md](dtb-evidence-matrix.md). The custom build repository establishes provenance only; its source claims are not hardware truth.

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

| Peripheral/path | Runtime evidence | State after snapshots 1-2 |
| --- | --- | --- |
| J62 UART4 | complete U-Boot and kernel output received at 115200; rescue attached `ttymxc3`; Snapshot 2 accepted four interactive commands | functionally-verified for U-Boot receive and transmit |
| USB controller 1 | EHCI host controller started | driver-bound |
| USB controller 2 | EHCI host controller started | driver-bound |
| USB2514B U13/U19 | rescue kernel enumerated two `0424:2514` four-port hubs, one on each root bus | runtime-detected and driver-bound; physical downstream port mapping remains unknown |
| eMMC | 7.28-GiB `8GSD4R`, boot areas, RPMB and partitions enumerated | runtime-detected and driver-bound |
| Wi-Fi SDIO | normal kernel detected a high-speed SDIO card on `mmc0`; wl18xx/wlcore attempted initialization | runtime-detected; not functionally verified |
| Touch, normal DTB | `edt_ft5x06` at I2C2 address `0x38` registered an input device; during a missed-interrupt boot the user directly observed the touchscreen responding | functionally-verified at user-interface level; event mapping and calibration not captured |
| Touch, rescue DTB | `egalax_ts` at I2C1 address `0x04` failed to read its firmware version | failed probe; conflicts with normal DTB |
| LVDS/display | normal and rescue DRM/IPU/LDB components bound and framebuffer consoles appeared; during a missed-interrupt boot the user directly observed the working display | functionally-verified for visible output; timing, modes and image quality not captured |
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
- Subsequent schematic/BOM comparison establishes U44's strap-selected individual address as `0x60`; `0x70` is the PCA9685 all-call address. The active DTB's address is therefore wrong, although a future targeted `0x60` probe is still needed to prove live response.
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

- **High:** serial path works bidirectionally in U-Boot; CPU model/revision; consistent 2-GiB U-Boot/rescue RAM report; 7.28-GiB eMMC; partition count; rescue-to-normal kexec design; two USB2514B hubs; normal SDIO enumeration. This is not a full RAM or storage integrity test.
- **High:** the normal-DTB memory and alias defects are present in the exact active binary. It describes only `0x40000000` bytes at `0x10000000` and aliases UART `0x021f0000` as both `serial0` and `serial3`; the kernel therefore enumerated it as `ttymxc0` while the command line requested `ttymxc3`.
- **Low/unknown:** serially captured normal-boot completion and login, root access, most peripheral functional health, Wi-Fi timeout root cause, recovery-key meaning and downstream USB topology. A working display and responding touchscreen were directly observed during a missed-interrupt boot, but not through the serial log.

## Snapshot 2 - interactive U-Boot inventory, 2026-09-02

### Scope and provenance

This cold boot used the same established J62 wiring and COM8 settings as Snapshot 1. Autoboot was interrupted, and the installed development U-Boot accepted exactly the planned read-only inventory commands: `version`, `printenv`, `help` and `bdinfo`. Each command returned to `LNK001#`; no MMC/USB command, environment save, recovery/update path, boot command, erase/write/copy command, partitioning command or fastboot operation was run. After the log was finalized at the idle prompt, the user used the established long press on the left rotary on/off switch and confirmed that the unit powered off normally; no U-Boot exit command was issued.

The PuTTY capture includes terminal editing/control characters and `<INTERRUPT>` markers generated while copying from the live terminal. They occurred at the prompt and did not invoke a named U-Boot command. The executed `version` line was corrected with backspace before Enter. No persistent-state change is visible, although storage bytes and persistent-environment contents were not independently compared before and after.

The original raw PuTTY log remains outside Git:

| Property | Value |
| --- | --- |
| PuTTY capture time | 2026-09-02 19:03:03 local time |
| Raw size | 9,379 bytes |
| Raw LF count | 222 |
| SHA-256 | `BEB3BAD960C9F16817D1645C68D890C69C1A9BE01226A216535CEC5155784863` |
| Capture completeness | complete from power-on through the returned prompt after `bdinfo` |

An attachment wrapper created when the log was shared is 9,811 bytes with SHA-256 `AB4C0301A9D5185DB4688CCADD04E197C9D3F927DB8A4D43E495B84DE423696D`; it is not used as the canonical raw-log identity. The raw log contains the SoC serial, MAC address and configured private network values. Those are intentionally omitted here and the raw file must remain private evidence outside Git.

### Confirmed installed U-Boot state

| Observation | Captured result | Assessment |
| --- | --- | --- |
| Version | `2015.04_LNK001-R3-LLAD00A1-devel-md_d455535600`, built 2018-10-31 16:26:59 | confirms Snapshot 1 identity |
| Toolchain | Linaro GCC 4.9.3 prerelease (2015.04-era), GNU binutils 2.24.0.20141017 | runtime-detected from `version` |
| Interactive console | `version`, `printenv`, `help` and `bdinfo` all returned to `LNK001#` | J62 transmit and receive functionally verified in U-Boot |
| Boot delay | `bootdelay=2`; capture visibly counted from 2 | contradicts the earlier three-second assumption derived from the retained production artifact |
| Default command | `bootcmd=run bootcmd_rescue` | installed environment differs from the retained production baseline |
| Rescue source | eMMC device 1, partition 6, using `ext2load` | configuration captured; filesystem type was not independently probed |
| Rescue artifacts | `/boot/rescue-zImage`, `/boot/rescue.cpio.gz`, `/boot/rescue.dtb` | exact installed paths confirmed by `printenv`; matching off-unit artifact hashes and initramfs behavior are now recorded above |
| Rescue arguments | `console=ttymxc3,115200n8 rdinit=/init` | agrees with Snapshot 1 rescue command line |
| DRAM bank | starts at `0x10000000`, size `0x80000000` | `bdinfo` describes one 2-GiB bank; this is not a RAM integrity test |
| Architecture number | `0x00000F8C` | captured board-info value; its board mapping was not independently interpreted |
| Environment usage | 4,101 of 8,188 bytes | captured from `printenv` |

The default rescue script selects eMMC device 1; loads the kernel, compressed initramfs and DTB from partition 6; records the initramfs size; sets the rescue console/init command line; and calls `bootz`. If the conditional load chain fails or returns, the script ends in `reset`. This configuration explains the rescue stage observed in Snapshot 1. It does not by itself identify U-Boot's device 1 with Linux `mmcblk2`; that numbering relationship remains an inference supported by the observed boot, not a direct mapping command.

### USB, recovery and destructive variables

The installed environment retains the production-like USB alternate-boot structure: kernel and DTB loads from USB device 0, partition 2, an EXT4 filesystem, and `/dev/sdb2` as the requested root. `recovery_cmd` calls `usb_test`, which starts USB and either invokes that USB boot path when storage is found or falls back to Android recovery on `mmc1`. This promotes the path from production-artifact-only evidence to confirmed installed configuration.

It does **not** verify that USB initializes, which socket maps to device 0, that partition 2 is readable, that `/dev/sdb2` is the correct Linux root device, or that either recovery branch boots safely. No USB command or recovery variable was executed.

The live environment also contains three `update_emmc_*` entry points which eventually issue a raw `mmc write` after loading a U-Boot image. Their presence confirms that dangerous bootloader-update variables exist on the installed unit. They were not executed and remain prohibited. The help inventory likewise confirms availability of write-capable commands including `saveenv`, `erase`, `ext4write`, memory-write commands, fuse handling, USB mass-storage exposure and fastboot; command availability is not evidence of use.

### Supplemental direct observation during a missed interrupt

Before the successful inventory boot, one controlled missed-interrupt attempt followed the previously observed rescue-to-normal sequence. Serial output again stopped near 1.96 seconds in the normal kernel, while the user directly observed that the display was working and the touchscreen responded. This confirms that this attempt reached a functioning graphical userspace despite loss of the requested serial console. It does not verify a Linux login, root access, display timing/mode, touch calibration, application completeness or peripheral health.

### Contradictions, inferences and unknowns after Snapshot 2

- **Confirmed contradiction:** the installed `bootdelay=2` differs from the retained production environment's `bootdelay=3` and corrects the earlier live-countdown description.
- **Confirmed resolution:** the installed default path is the custom eMMC-partition-6 rescue loader, accounting for Snapshot 1's rescue kernel and initramfs.
- **Confirmed resolution:** the installed environment does retain production-like USB alternate-boot variables, but only as configuration.
- **Inference:** U-Boot eMMC device 1 is the device Linux later exposes as `mmcblk2`; no U-Boot MMC inventory was taken to prove the numbering map.
- **Unknown:** the reason for the simultaneous recovery-related startup messages remains unresolved. Capturing variables shows the branch definitions but not why those messages appear before `Normal Boot`.
- **Unknown:** whether the persistent environment or eMMC bytes are unchanged cannot be established by the log alone; no command capable of saving or writing them was executed.
- **Confirmed session exit:** the unit powered off normally through its established long-press hardware control while idle at the prompt. This verifies the bounded procedure used for this session, not a general U-Boot-controlled shutdown mechanism.

### Not verified in Snapshot 2

- MMC inventory, partition table, filesystem reads or U-Boot/Linux device-number mapping.
- USB initialization, storage enumeration, physical-port mapping or alternate boot.
- Recovery, fastboot, manufacturing, update or raw-write behavior.
- Hashes read directly from the radio. Exact off-unit copies and installation/audit provenance are now available, but no on-unit hashing command was executed in Snapshot 2.
- Persistent-environment byte-for-byte comparison before and after the session.
- Linux serial login or root access.

## Next capture gate

Snapshot 2 completes the initial interactive U-Boot inventory. Stop before MMC/USB commands; any later command set must be reviewed separately. Do not boot the installed normal system again merely to collect an inventory: its command line requests p4 read-write and can change the filesystem automatically. The three-repeat complete-boot criterion is deferred until a non-persistent Linux path exists.

The next Linux capture should come from a reviewed external/RAM-only environment which provides the UART4 console, does not automatically mount internal filesystems, and forces the eMMC user and boot block devices read-only before inspection. From that environment, collect `/proc/cmdline`, `/proc/meminfo`, `/proc/device-tree/model`, `dmesg`, `lsblk`, `mount`, `/proc/partitions`, `/sys/kernel/debug/mmc*` where available, `lsusb -t`, network/rfkill/SDIO state, platform-driver bindings, `/proc/interrupts`, clocks/regulators/pinctrl and active artifact hashes. Exact commands must be adapted to the tools included in the reviewed image.
