# Inert RAM-rescue environment requirements

## Purpose and boundary

This document specifies a future RAM-only investigation environment. It does not select a distribution/build system, does not implement an initramfs, and does not authorize a radio boot. The environment's purpose is to obtain an uninterrupted UART4 root shell while preventing automatic writes to internal storage or unintended peripheral activation.

The installed rescue environment is explicitly unsuitable: its exact `/init` scans and mounts USB VFAT media read-write, may invoke an installer, mounts eMMC p4 to obtain artifacts and then kexecs a normal kernel requesting p4 read-write. See [runtime-baseline.md](runtime-baseline.md#subsequent-offline-artifact-correlation---2026-09-02).

## Safety invariants

The future environment shall satisfy all of these invariants before it is considered bootable:

1. Root is the built-in initramfs and writable runtime state is tmpfs only.
2. UART4 at `0x021f0000` remains `serial3`/`ttymxc3` from early console through an interactive UID 0 shell.
3. No internal or external block filesystem is mounted automatically.
4. No filesystem check, journal replay, swap activation, installer, updater, recovery action, kexec or reboot-to-another-OS action runs automatically.
5. No daemon writes persistent logs, random seeds, machine identity, timestamps, crash records or state databases.
6. Networking, USB gadget networking, Wi-Fi, Bluetooth, cellular and other transmitters remain disabled by default.
7. The eMMC user area, every discovered partition and both boot partitions are placed in block-layer read-only state before any filesystem or partition inspection.
8. The environment verifies that protection and fails closed if it cannot prove it.
9. RPMB is never written and no key-programming/authenticated-write command is available in the default workflow.
10. Evidence is exported only after an operator explicitly selects one unambiguous external destination and passes a reviewed preflight.

## Boot and root-shell requirements

| Requirement | Acceptance evidence |
| --- | --- |
| Built-in initramfs | `/` is `rootfs`/tmpfs-backed and no `root=/dev/...` appears in `/proc/cmdline`. `findmnt` shows no internal block-backed mount. |
| Deterministic init | A small auditable PID 1 performs only virtual-filesystem setup, safety locking, manifest display and console-shell launch. No service manager generators, udev automount rules or distribution recovery hooks run. |
| UART continuity | Earlycon and the final console both use `ttymxc3`; `/proc/consoles` contains the intended writable console; input/output remains interactive after PID 1 completes. |
| Shell behavior | A local UART root shell is available without network authentication. Shell startup files do not scan/mount media or write history. `HISTFILE` is disabled or points to tmpfs. |
| Failure behavior | A failed safety step prints a concise UART error and enters a restricted RAM-only shell with internal block devices unmounted. It never falls through to an installer, kexec or installed root. |
| Exit behavior | Only explicit reviewed `poweroff`/`reboot` commands are available. No automatic reboot loop; panic behavior must preserve the UART error long enough for capture. |

## Virtual filesystems and logging

The init sequence may mount only `proc`, `sysfs`, `devtmpfs`, `devpts`, tmpfs runtime directories and, when needed for read-only inventory, `debugfs`. All are memory/kernel virtual filesystems. `pstore`, persistent journal directories and firmware-variable filesystems shall remain unmounted unless a later review proves they cannot write this platform.

`/run`, `/tmp`, `/var`, `/var/log`, `/root` and tool scratch space shall be tmpfs or initramfs-backed. No syslog daemon, journald persistence, logrotate, audit persistence, hardware-clock synchronization, time-save service, random-seed save, package manager, update timer or first-boot provisioning may run. Kernel messages may be captured in RAM and exported later.

## Automatic-action prohibitions

The image shall contain no automatic path that invokes:

- `mount -a`, automount/udisks rules, hotplug mount helpers or USB-media scanning;
- `fsck`, filesystem repair/scrub, journal replay, `tune2fs`, resize or label tools;
- `swapon`, hibernation resume or zram backed by a persistent device;
- an installer, updater, recovery request parser, bootloader updater or raw-write hook;
- `kexec`, fastboot, USB mass-storage export of internal media or network block export;
- indiscriminate I2C probing, GPIO writes, regulator changes, LED/backlight/audio activity or radio enablement.

The presence of a tool in the image does not authorize its use. Any later write-capable tool must be invoked only through a separately reviewed command and exact-target preflight.

## Radio and network default-off policy

The first UART-only DTB omits or disables USDHC1/WL1837, Bluetooth transport, Telit controls, Keystone controls, FEC and USB. A later storage/export DTB may add only the controller required for that approved session.

The root filesystem shall not start DHCP, IPv6 autoconfiguration, mDNS, SSH, NTP, Wi-Fi supplicants, Bluetooth daemons, ModemManager or USB gadget functions. If a network interface appears unexpectedly, init shall administratively set it down where that action is non-transmitting, record the event and stop normal preflight. RF enable GPIOs and regulators must not be requested by the rescue DTB.

## eMMC read-only enforcement

### Protection layers

| Layer | Requirement and limit | Status |
| --- | --- | --- |
| No mount/use | Do not name eMMC as root, swap, resume or log destination. Do not mount any partition during initial inventory. | `required and confirmed` as policy. |
| Linux block-layer disk RO | After positively identifying the eMMC whole-disk node by sysfs topology/type, issue `BLKROSET` through a reviewed tool such as `blockdev --setro` on the whole user-area disk, then on each exposed partition node as defense in depth. Verify with `blockdev --getro` and `/sys/class/block/<node>/ro`. | Available in Linux block layer; exact Linux 6.6 source reacquisition is required for source-level citation/validation. A privileged process can clear this flag, so it is not hardware write protection. |
| Boot partition `force_ro` | For both `mmcblkXboot0` and `mmcblkXboot1`, require `/sys/block/<boot-node>/force_ro` to be `1`; explicitly write `1` only if the reviewed kernel interface exists, then also apply/check block-layer RO. Stop if either node is absent unexpectedly or cannot be proven RO. | Linux MMC block commonly creates boot partitions forced read-only by default. This must be verified against the exact 6.6.142 source (`drivers/mmc/core/block.c`) and at runtime, not assumed from a generic kernel. |
| Partition RO visibility | Every eMMC partition must report read-only after the whole disk is locked. If any partition reports writable, retry only the reviewed RO operation; otherwise stop before inspection. | Required runtime gate. |
| eMMC hardware write protect | Do not modify CSD/EXT_CSD user-area write-protect groups, permanent/power-on WP bits or boot-area WP fields. Some operations may be persistent or irreversible. | Capability depends on the exact eMMC and SoM wiring/configuration. Missing Leila documentation blocks using it as the initial safety mechanism. |
| Physical WP | Do not assume an SD-style mechanical write-protect input exists for soldered eMMC. | Unverified/likely inapplicable; Leila schematic is missing. |
| RPMB | Do not provision a key, increment the counter or send authenticated write frames. Keep the RPMB node unopened by default; omit/disable write workflows and clearly label any `mmc` subcommands that can mutate it. | RPMB was not captured in the existing acquisition. Block-layer RO of the user area is not proof of RPMB protection. |

### Required lock sequence

The implementation shall express the following logic without hard-coding the observed `mmcblk2` name:

The only pre-lock observation permitted is the minimum sysfs/block metadata needed to identify the correct device and set protection. No partition-sector, filesystem, EXT_CSD or content read occurs before the lock is verified.

1. enumerate MMC hosts and block nodes from sysfs;
2. identify exactly one expected soldered eMMC using non-secret properties such as device type, removable flag, capacity and host/controller path; do not print CID/serial/private identifiers into the public log;
3. fail closed if zero or more than one candidate matches;
4. confirm the candidate and all child nodes are unmounted and are not swap/resume targets;
5. set the whole user-area disk read-only;
6. set every partition node read-only as defense in depth;
7. require boot0 and boot1 `force_ro=1`, then require their block-layer RO state;
8. enumerate RPMB but do not open it for write or run an RPMB command;
9. re-read all RO indicators and print a redacted table to UART;
10. only after every gate passes, expose read-only inventory commands.

Any unexpected node name, topology change, missing boot area, mounted partition, writable flag or tool failure is a stop condition. The environment must not guess the correct device from Linux enumeration order.

### Verification report

The UART and exported manifest shall record, without exact unit identifiers:

- kernel block node, sysfs controller path and removable/type classification;
- capacity rounded or otherwise non-identifying as appropriate;
- mount/swap status before and after locking;
- whole disk and per-partition `blockdev --getro` result;
- user/boot `ro` attributes and both boot `force_ro` values;
- RPMB node presence and the statement `not accessed for write`;
- command/tool versions and exit status;
- a hash of the redacted report.

## Mount policy after locking

No mount is part of initial preflight. A later mount requires an exact, reviewed source partition and a RAM-only mount point.

| Filesystem | Initial permitted options | Qualification |
| --- | --- | --- |
| ext4 | `ro,noload` | Prevents journal loading/replay. Do not use plain `ro` as the preservation default. |
| ext2 | `ro` | No journal; still require block-layer RO. |
| FAT/VFAT | `ro` | No journal; block-layer RO remains mandatory. Disable metadata/time-writing helpers. |
| XFS | `ro,norecovery` | Only if XFS is actually identified and the exact kernel/tool behavior is reviewed. |
| Btrfs | `ro,nologreplay` | Only after exact kernel support/options are verified. |
| Unknown or unsupported | none | Do not mount. Use only bounded raw read/metadata tools. |

If the kernel rejects the preservation option, stop. Do not retry with weaker options. Never mount the installed p4 root merely to obtain tools or artifacts.

## Required investigation tools

The image/manifests shall provide pinned, hash-recorded versions of tools sufficient for:

- hashing: `sha256sum` and a manifest verifier;
- block/partition inventory: `lsblk`, `findmnt`, `blkid` in read-only probe mode, `fdisk -l` or `sfdisk --dump`, `blockdev`, `stat`, `readlink` and `hexdump`/`xxd`;
- MMC metadata: a reviewed `mmc-utils` build for `extcsd read` and non-mutating status only; mutation subcommands remain prohibited;
- DT inspection: `dtc`, `fdtdump`, `fdtget` or equivalent plus access to `/sys/firmware/fdt` and `/proc/device-tree`;
- kernel/driver inventory: `uname`, `dmesg`, `modinfo`, `lsmod`, `lspci` if applicable, sysfs traversal, `/proc/interrupts`, debugfs clock/regulator/pinctrl/MMC views where the exact kernel exposes them;
- bus inventory: `lsusb -t` only in a later USB-enabled export candidate; no indiscriminate I2C scan;
- evidence packaging: deterministic `tar` plus hashing, with output constrained to the selected external destination.

The tool manifest shall record package/source identity, build configuration, license/source-offer requirements, file size and SHA-256. Shell built-ins and BusyBox applets must be enumerated because one multicall binary can expose write-capable commands.

## Evidence export

### Destination selection

Export is a separate, explicit operator action. The environment shall:

1. detect external destinations without mounting them;
2. reject zero candidates and reject more than one candidate;
3. display a redacted identity (transport path, filesystem type, label if non-sensitive, capacity and destination manifest hash);
4. require an explicit reviewed selection token tied to that identity;
5. mount only the selected external filesystem at a dedicated export mount point;
6. verify that the target is not the eMMC and is not an existing evidence source that should remain immutable;
7. write only a new uniquely named evidence directory or archive, never overwrite an existing path;
8. sync, hash, re-read/verify the exported files, unmount and report completion.

If destination identity is absent, ambiguous, changes after selection, is already mounted elsewhere or lacks sufficient free space, export fails closed and the evidence remains in RAM. Automatic fallback to the first USB disk is prohibited.

### Public/private split

The raw export remains in the authorized evidence location. A public research summary may contain artifact/report hashes and redacted findings, but not raw logs, CID/serial/MAC values, private network settings, credentials, keys or exact unit identifiers.

## Reproducibility requirements

An offline reviewer must be able to reconstruct the bytes from declared inputs. The build record shall include:

- exact kernel source archive/Git identity and SHA-256;
- exact DT source/include graph and patch order;
- exact initramfs source tree and file manifest, including modes, owners, links and timestamps policy;
- kernel `.config`, initramfs/tool configs and compiler/binutils/host-tool identities;
- locale, timezone, build user/host normalization and `SOURCE_DATE_EPOCH` or equivalent;
- kernel, DTB, initramfs and combined-image names, sizes and SHA-256 values;
- a machine-readable manifest signed only if a reviewed offline key process exists;
- two clean builds in independent empty directories producing identical hashes, or a documented byte-level explanation for differences.

No build is reproducible while the Linux 6.6.142 source/toolchain inputs identified as missing in [kernel-source-provenance.md](kernel-source-provenance.md) remain absent.

## Offline review gates

1. Source/provenance gate: exact kernel source, toolchain, host tools and initramfs sources are present and hashed.
2. DT gate: the minimal DTB satisfies [minimal-dtb-requirements.md](minimal-dtb-requirements.md), compiles/decompiles semantically and passes exact-tree schema checks.
3. Static init gate: reviewers trace every PID 1 branch, hotplug action, shell profile and failure path; none can mount/write/install/kexec automatically.
4. Artifact inspection gate: unpack the final initramfs and verify its manifest, device tables, permissions, symlinks, startup files and absence of secrets.
5. Emulated/loopback gate: test init logic against zero, one and multiple mock block destinations; test every RO failure and ambiguity path without a radio.
6. Disposable-media gate: prove RO locking, mount options, export non-overwrite and verification on disposable media, never on retained evidence.
7. Command gate: separately review the exact non-persistent U-Boot load/boot commands and expected addresses; do not save the environment.
8. On-unit authorization gate: only after all prior gates pass may a future session be proposed. This document itself grants no authorization.

## Preflight checklist

- [ ] Exact kernel/DTB/initramfs/toolchain/manifest hashes are recorded and independently verified.
- [ ] No secret, raw unit identifier or private value exists in the image or public manifest.
- [ ] Effective boot command uses UART4 `ttymxc3` and initramfs only; no installed root, `rw`, resume or kexec argument.
- [ ] PID 1 and hotplug paths have no automount, fsck, journal, swap, installer, updater, recovery or network action.
- [ ] RF/network nodes and services are disabled.
- [ ] Internal eMMC is not required for boot or tools.
- [ ] User-area and partition RO operations plus boot0/boot1 `force_ro` checks are implemented and tested on disposable media/mocks.
- [ ] RPMB write/key commands are absent from the default workflow and explicitly prohibited.
- [ ] Filesystem mount wrapper permits only reviewed read-only/no-replay options.
- [ ] Export rejects absent/ambiguous destinations and never overwrites.
- [ ] Final image was unpacked and compared to its source manifest.
- [ ] Two clean offline builds meet the reproducibility criterion.
- [ ] Exact U-Boot RAM addresses have been checked for overlap with kernel, DTB, initramfs and provisional 2-GiB memory/reservations.
- [ ] A UART-visible safe-stop path exists for every failure.

## Explicit stop conditions

Stop the boot/session before inspection or export if any of the following occurs:

- UART output does not remain on `ttymxc3`, the shell is not interactive, or the effective command line differs from review;
- any internal filesystem is mounted, any swap/resume target is active, or an fsck/journal message appears;
- eMMC identity is ambiguous or differs from the reviewed non-secret topology/capacity criteria;
- the user-area disk, any partition, boot0 or boot1 cannot be proven read-only;
- `force_ro` is absent/unexpected for a boot partition and exact-source review has not explained it;
- RPMB is opened for a write-capable operation or any command proposes key/counter mutation;
- a network/RF interface powers or transmits unexpectedly;
- an unreviewed GPIO/regulator/clock is driven, or a driver probes a deliberately disabled peripheral;
- an external destination is absent, ambiguous, changes identity, is internal storage or contains a conflicting output path;
- any tool/version/hash differs from the manifest;
- kernel panic, bus error, upper-memory error, unexplained reservation overlap or storage I/O error occurs.

The safe response is to preserve the UART capture in RAM/host capture, perform no fallback action and power down only through the separately reviewed mechanism.
