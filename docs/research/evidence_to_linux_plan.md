
# Radio4G Evidence-to-Linux Control Plan

## Current progress - 2026-09-02

- Phase 1 is partially complete for the inspected unit: J62 pin 1 was identified by its physical dot; a prior successful three-wire cable photograph established the black/green/white mapping; and cold-boot receive plus interactive U-Boot captures were made at 115200 8N1 on Windows COM8.
- The raw logs remain outside Git. Their SHA-256 values and scrubbed findings are recorded in [runtime-baseline.md](runtime-baseline.md).
- The installed bootloader is a clearly identified development replacement, not the retained production build. The observed path is development U-Boot -> custom rescue Linux -> `kexec` -> custom normal Linux. The two custom kernels/DTBs are experimental Wi-Fi bring-up artifacts that may be faulty; they are evidence to diagnose, not a final stack or authoritative hardware description.
- Phase 1 is not accepted yet: the three-repeat cold-boot criterion is not complete, and no Linux login or root shell is captured. A missed-interrupt attempt did visibly reach a working display and responding touchscreen, but its serial stream again ended early because of the normal DTB console mismatch.
- Phase 2 is partially complete: Snapshot 2 records an interactive U-Boot prompt and successful `version`, `printenv`, `help` and `bdinfo` commands. The installed build has a two-second delay and defaults to a custom rescue loader from eMMC device 1, partition 6. No MMC/USB inventory, Linux root shell or persisted change was attempted; the unit then powered off normally using its established long-press hardware control while idle at the prompt.
- The initial offline artifact audit is complete. Exact off-unit copies were located for the three rescue artifacts, the active normal Linux 6.6.142 kernel/DTB and the p4 installation payload. The installed rescue `/init` was extracted read-only and found to mount p4 read-only only long enough to load the normal artifacts, then `kexec` a normal kernel which requests p4 read-write; it is not an inert preservation shell.
- The preserved working-radio eMMC acquisition was independently checked offline: the 7,818,182,656-byte concatenated user-area image matches SHA-256 `33ae1e8d6d3d8b4e342f638a2a20e9696243a24e2da2811a174472900ae6e777`, contains the disk beginning and expected MBR/EBR partition set, and has separate all-zero boot0/boot1 captures. RPMB was not captured. This establishes a captured and structurally inspectable image, not a tested restoration.
- Four exact DTB binaries have now been decompiled and compared in [the DTB evidence matrix](dtb-evidence-matrix.md). No existing DTB is accepted wholesale. [The peripheral matrix](peripheral-matrix.md) records the independent design, physical, detection, binding, functional and control stages.
- The authorized-location Linux 6.6.142 source audit is complete. Exact rescue/normal zImages and DTBs are retained off-unit, and each zImage's embedded `IKCONFIG` hashes exactly to its saved config. No complete Linux source tree/archive, toolchain binary set or host-tool bundle exists in scope, so neither active kernel is currently reproducible from source. See [kernel-source-provenance.md](kernel-source-provenance.md).
- Requirements now exist for a future [minimal DTB](minimal-dtb-requirements.md) and [inert RAM-rescue environment](ram-rescue-requirements.md). They are review specifications only; no DTS, initramfs or deployable image has been created.
- Hold further boots of the installed normal system: its command line requests p4 read-write, so an observational boot can change the filesystem automatically. Continue offline architecture work and prepare a reviewed RAM-only path before the next Linux session.

## Summary and trust model

The audit can be trusted at these levels:

- **High confidence — documented design truth:** v4 schematic topology, revision identity, J62 console mapping, U-Boot settings, USB routing, RN_CB design population, cable definitions, and firmware contents. These support safe observation plans.
- **Medium confidence — strong inference:** onboard SoM Ethernet PHY, eMMC attachment, Ethernet-adapter feasibility, and some peripheral identities inferred from interfaces.
- **Partially verified - actual-unit/runtime truth:** the inspected unit reports i.MX6DL revision 1.3, 2 GiB RAM and a 7.28-GiB `8GSD4R` eMMC; its J62 orientation, first boot path, two USB2514B hubs and SDIO Wi-Fi enumeration are captured. Exact package variants, active artifact hashes, completed normal boot and most functional peripheral behavior remain unverified.
- The RN_BOARD `BOM_R&D` quantity column is unsuitable as a complete placement count. Reference-level `BOM_XY` resolves intended manufacturing population for the disputed MOSFET and resistor groups, but only physical evidence can establish actual-unit population.

A fact becomes authoritative for the v4 radio only when its applicable evidence agrees. Record the layers separately:

1. **design intent:** current schematic and netlist;
2. **manufacturing placement:** reference-level BOM/placement output;
3. **actual-unit population:** photographs, labels or direct inspection;
4. **runtime behavior:** captured command/kernel output for the observed path.

The old `VSC Repository\Radio4G` remains untrusted as a source of hardware truth. Its ignored/off-unit artifacts may be used to establish what experimental bytes were built or installed when hashes, returned captures or installation records agree. Its source comments, architectural claims, credentials and success labels are not imported as conclusions. Every claim from that repository remains `legacy-unverified` until corroborated by RadioNovelli design evidence, preserved working-radio evidence, direct physical inspection or captured runtime behavior.

## Phase 1 — Establish safe J62 visibility

- Photograph the complete v4 RN_BOARD, RN_CB, SoM, labels, connector silkscreen, and both ends of J62 before connecting anything.
- Identify the USB-serial cable by host USB VID/PID and exact chipset/model documentation. It must explicitly support 3.3-V TTL.
- Identify J62 pin 1 from the physical square pad or unambiguous silkscreen. If orientation remains ambiguous, stop; serial-only tooling is insufficient and a continuity meter becomes mandatory.
- Begin receive-only:
  - adapter GND → J62 pin 1;
  - adapter RX → J62 pin 5 (`UART4_TX`);
  - adapter TX and every VCC/supply wire disconnected;
  - 115200 baud, 8 data bits, no parity, one stop bit, no flow control.
- Capture a complete cold boot from power-on through U-Boot, kernel startup, and login/shell state. Preserve the raw log outside Git and record its hash and a scrubbed summary in the knowledge base.
- Repeat three cold boots. Acceptance requires stable readable output, the expected production U-Boot identity or a clearly identified replacement, kernel command line, console device, and terminal state.
- Do not swap pins blindly, connect a supply lead, interrupt boot, or transmit if passive capture fails.

**Serial-only boundary:** passive capture can proceed with the selected tooling. Interactive U-Boot or Linux access requires the cable’s TX voltage to be established as 3.3-V TTL from authoritative product documentation; if that cannot be proven, obtain a meter before continuing.

## Phase 2 — Obtain an interactive, non-persistent root shell

- After the TX-level gate passes, connect adapter TX → J62 pin 4 (`UART4_RX`); keep the supply wire disconnected.
- Interrupt U-Boot during its captured two-second delay (the retained production build uses three seconds) and capture only read-only state first:
  - version and build identity;
  - `printenv`;
  - board/DRAM information;
  - MMC and USB controller inventory without saving the environment.
- Never run `saveenv`, the production updater, partitioning commands, erase/write commands, or an undocumented recovery command.
- **Superseded by the offline preservation gate:** do not boot the current installed normal Linux to test its login. Its captured command line requests p4 read-write, so observation can modify evidence. Any future Linux root-shell test must use the reviewed RAM-only environment and a separately approved non-persistent boot command.
- Acceptance requires:
  - an interactive U-Boot prompt;
  - an interactive Linux root shell on the physical J62 UART with a consistent DT alias and command line (production/rescue use `ttymxc3`; the current custom normal DTB incorrectly enumerates it as `ttymxc0` while requesting `ttymxc3`);
  - a normal reboot afterward with unchanged persistent U-Boot environment and storage layout.

## Phase 3 — Capture the actual v4 runtime baseline

From the root shell, collect a read-only, redacted baseline:

- kernel version/configuration, command line, boot log and machine model;
- running DTB and hashes of the active kernel/DTB;
- CPU count, memory map, SoM identifiers exposed by firmware, MMC geometry and partition table;
- mounted filesystems and boot/root-device relationships;
- driver bindings, modaliases, interrupts, clocks/regulators where readable, and pinctrl ownership;
- USB topology, MMC/SDIO state, input devices, framebuffer/DRM, touch, ALSA, network, UART, camera/video and block devices;
- U-Boot environment and boot artifact hashes compared with the dump and authoritative firmware artifacts.

Do not run indiscriminate I²C scans, GPIO writes, regulator changes, modem commands, tuner commands, audio playback, or storage write tests during this phase.

Maintain four durable knowledge artifacts:

- `unit-photo-inspection-2026-09-02.md`: as-built v4 markings, photo-derived observations and exact inspected-unit identity;
- `runtime-baseline.md`: scrubbed observations with raw-capture hashes and reproduction commands;
- `dtb-evidence-matrix.md`: exact DTB properties compared with design, physical and runtime evidence, including the observation required to resolve each conflict;
- `peripheral-matrix.md`: one row per peripheral with design, population, runtime, driver, control and functional-test status.

Use only these states:

- `design-confirmed`;
- `physically-confirmed`;
- `runtime-detected`;
- `driver-bound`;
- `functionally-verified`;
- `controllable`;
- `blocked`;
- `absent`.

A DTB node alone cannot advance a peripheral beyond `design-confirmed`.

## Phase 4 — Resolve physical and BOM uncertainties

- Treat the intended manufacturing population of Q49, Q66, Q69, Q71 and Q74 as resolved: `BOM_XY` assigns a fitted FDN336P to all five despite `BOM_R&D` row 126 saying Qty 4. Photographs remain useful only to establish the population on the inspected unit, especially because the group includes switched peripheral-power paths.
- Treat all 51 references in `BOM_R&D` row 137 as intended fitted 10 kΩ parts because `BOM_XY` assigns each a part despite Qty 41. Use macro photographs only where actual-unit population matters; do not infer an unphotographed unit from manufacturing data.
- Record exact labels for the SoM, display, touch controller, camera, DVD drive, speakers, antennas, modem and Keystone module.
- Preserve the verified metadata for the working-radio acquisition. The user-area image size/hash, disk beginning, MBR/EBR partitions and filesystem identities have been checked offline. Keep its status `captured/structurally inspectable`, not `restorable`, until a credible procedure is reviewed and tested on disposable media; boot0/boot1 are separate all-zero captures and RPMB is absent.
- Preserve the working U-Boot until an independent replacement/recovery boot path has been proven, even though the Android application itself need not be preserved.

## Device-tree research track

The DTB is a hardware contract, but it is not the only prerequisite for working peripherals. A correct node still depends on the selected kernel's driver and binding, pinctrl, clocks/DMA, regulators, firmware and a validated userspace control path. The project therefore does not select one of the four existing DTBs as a base.

Use [the DTB evidence matrix](dtb-evidence-matrix.md) as the property-level source of truth and proceed in this order:

1. Minimal cold-boot description: i.MX6DL, a provisional 2-GiB memory map with upper-memory/reservation validation gates, interrupt/timer essentials, UART4 at `0x021f0000`, and exactly the `serial3`/`ttymxc3` console mapping.
2. Read-only storage: USDHC3 as 8-bit non-removable eMMC, without assigning unverified regulator control.
3. USB topology: both host controllers and one independently checked reset/power control at a time, followed by physical port mapping.
4. Human interface: panel identity/timing, LVDS, backlight, touch and passive rotary/button input.
5. Low-risk I2C inventory: RTC, current monitors, battery gauge and LED controller, separating probe/bind from control.
6. WL1837 in layers: SDIO enumeration, firmware boot, IRQ/power sequence, Wi-Fi function, then Bluetooth UART and audio.
7. Audio in layers: MAX98089 identity, MCLK/SSI/AUDMUX/DMA, codec routes, mute/amplifier controls, then bounded playback/capture.
8. Keep Telit, Keystone, camera and remaining driven GPIOs disabled until their fitted identities and power/reset sequences are proven.

For every candidate: retain source and toolchain identity; compile; decompile the result and compare semantics; run `dtbs_check` against the exact kernel tree; reject unexplained enabled nodes and warnings; test one functional block at a time; and record whether the observation came from cold boot or kexec. Kexec evidence cannot by itself validate reset defaults, boot-time sequencing or a cold display/radio initialization.

An exhaustive authorized-location audit found no Linux 6.6 top-level source tree and no `linux-6.6.142` source archive. Exact embedded configs, wrapper commands and historical DTS/patch fragments are preserved, but the source/tool binaries are not reproducible inputs. Reacquire and hash them before schema validation or reproducible DTB work is claimed; see [the provenance audit](kernel-source-provenance.md).

## Phase 5 — Validate peripherals in risk order

For every peripheral, use the same gate:

1. prove the schematic path;
2. confirm v4 population;
3. observe enumeration without driving it;
4. identify the responsible kernel subsystem and driver;
5. define the minimal control interface;
6. perform one bounded functional test;
7. test removal/failure/reboot behavior;
8. promote to `controllable` only with captured evidence.

Validation order:

1. **Boot, eMMC and console** — reproducible cold boot, partition identity and recovery access.
2. **Display, backlight, touch, buttons and encoders** — passive input/event capture before LED, PWM or backlight changes.
3. **USB hubs and media** — map actual enumeration to both USB2514B hubs, external USB-A ports, connector-board microSD bridge and DVD drive; use disposable read-only media first.
4. **Wi-Fi/SDIO and Bluetooth** — establish WL1837 power, enable, SDIO enumeration, firmware request and driver binding separately. Treat every old-repository Wi-Fi result as unverified.
5. **MAX98089 and audio amplifiers** — distinguish codec enumeration, PCM availability, clocking, routing, mute/amplifier enable and audible output. Begin with minimum-volume bounded tones only after control paths are proven.
6. **Telit cellular modem and SIM** — confirm USB enumeration and read-only identity before AT commands or network registration.
7. **Keystone DAB/FM/RDS** — resolve power rails, `DAB_EN`, reset/pinctrl and UART5 first. Do not probe the unpopulated I²C option or send guessed protocol commands.
8. **Camera** — confirm physical module and V4L2/media topology before enabling its switched rails.
9. **LEDs and remaining controlled outputs** — map each GPIO/PWM through schematic and runtime pinctrl before driving.
10. **Ethernet** — keep optional. First identify the SoM PHY; only then design a controlled-impedance MagJack adapter. Do not use loose wires as a Gigabit link.

The selected serial-only tooling can complete enumeration and many software observations. Any phase requiring continuity, rail voltage, clock/data activity or ambiguous pin orientation moves to `blocked-tooling`; it is not guessed. A meter and logic analyzer can be added later without changing the evidence model.

## Linux-stack decision gate

Do not choose or rebuild the final Linux stack until the matrix establishes:

- exact SoM/CPU and storage identity;
- verified boot and recovery route;
- running DTB versus physical v4 differences;
- required drivers and missing upstream support;
- display/touch timing;
- USB topology;
- audio codec/clock/routing requirements;
- Wi-Fi/BT power and SDIO/UART behavior;
- modem and Keystone control transports;
- all safety-critical GPIO and regulator ownership.

At that point, evaluate candidate kernel/rootfs approaches against the verified matrix. The chosen system must boot without altering U-Boot initially, expose J62 throughout boot, and enable peripherals incrementally rather than enabling every inherited DTB node.

## Acceptance criteria

The knowledge base is strong enough for Linux implementation when:

- every v4 peripheral is classified, with no undocumented edge in the system map;
- every claimed populated component is supported by BOM or physical evidence;
- current kernel, DTB, U-Boot and storage identities are hashed and reproducible;
- J62 provides repeatable U-Boot and root Linux access;
- every peripheral has a known bus, power/reset path, kernel owner, userspace interface and bounded test;
- contradictions remain explicitly marked rather than silently resolved;
- the old repository contributes only a traceable retest queue;
- no secret, raw dump or device capture is committed;
- no final distribution, kernel configuration or device tree is selected before this gate passes.
