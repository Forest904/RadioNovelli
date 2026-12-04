"""Assemble the gated 2.5 GiB slot pair and the independent RAM recovery delivery."""
import argparse
import errno
import hashlib
import json
import os
from pathlib import Path
import runpy
import shlex
import shutil
import stat
import struct
import subprocess
import zlib

from storage25_lan import OLD_TABLE, SECTORS

HERE = Path(__file__).resolve().parent
APP = HERE.parents[1] / "prototype-ui"
pack = runpy.run_path(str(APP / "persistent/releases/package_storage_25gib.py"))
MANAGER = runpy.run_path(str(APP / "persistent/releases/manager.py"))["Store"]
CID = "150100384753443452137d1358903400"
OLD_SLOT = "p4-bb4720d565220646"
CHANGES = (
    (0, 2, (81920, 7393280), (81920, 8441856)),
    (0, 3, (7475200, 7405568), (8523776, 6356992)),
    (3264512, 1, (3188736, 4196352), (3188736, 5244928)),
    (3270656, 0, (2048, 4194304), (2048, 5242880)),
)


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def json_bytes(data):
    return pack["encode"](data)


def table(capture):
    original = {lba: (capture / f"partition-lba-{lba:08d}.bin").read_bytes() for lba in SECTORS}
    if any(len(data) != 512 or data[-2:] != b"\x55\xaa" for data in original.values()):
        raise ValueError("Incomplete audited partition sectors")
    if pack["sha"](b"".join(original.values())) != OLD_TABLE:
        raise ValueError("Unexpected audited partition table")
    updated = {lba: bytearray(data) for lba, data in original.items()}
    for lba, entry, old, new in CHANGES:
        offset = 446 + entry * 16 + 8
        if struct.unpack_from("<II", original[lba], offset) != old:
            raise ValueError("Unexpected old partition bounds")
        struct.pack_into("<II", updated[lba], offset, *new)
    return {lba: bytes(updated[lba]) for lba in SECTORS}


def gated(gate, kind):
    report = json.loads((gate / "report.json").read_bytes())
    payload = gate / "payload-a"
    if (report["status"] != "PASS" or report["failures"] or
            report["storage_layout"] != pack["LAYOUT"]["layout"] or
            digest(payload / "payload.tar.gz") != report["hashes"]["payload-a/payload.tar.gz"]):
        raise ValueError("Missing or mismatched 2.5 GiB gate")
    release = json.loads((payload / "release-manifest.json").read_bytes())
    if release["components"]["browser/runtime.squashfs"] != pack["RUNTIMES"][kind]:
        raise ValueError("Incorrect runtime for " + kind)
    return payload, release


def link_or_copy(source, target):
    try:
        os.link(source, target)
    except OSError as error:
        if error.errno != errno.EXDEV:
            raise
        shutil.copyfile(source, target)


def transfer_slot(output, label, payload, release):
    files = {name: (payload / name).read_bytes() for name in release["components"]
             if name != "browser/runtime.squashfs"}
    for name, data in files.items():
        if pack["descriptor"](data) != release["components"][name]:
            raise ValueError("Slot component mismatch: " + name)
    files["release-manifest.json"] = json_bytes(release)
    files["SHA256SUMS"] = "".join(f'{pack["sha"](value)}  {name}\n'
                                  for name, value in sorted(files.items())).encode()
    archive = runpy.run_path(str(APP / "package-v1.py"))["tar_bytes"]
    (output / (label + ".tar.gz")).write_bytes(archive(files))


def rescue(output, baseline, transport, ext4, config):
    expected = json.loads((baseline / "release-manifest.json").read_bytes())
    if digest(baseline / "release-manifest.json") != pack["BASELINE_SHA"]:
        raise ValueError("Unexpected LTE system")
    for name in ("board.dtb", "zImage", "initramfs.cpio.gz"):
        if digest(baseline / "system" / name) != expected["system"][name]:
            raise ValueError("Rescue baseline mismatch")
    unpack = runpy.run_path(str(APP / "package-persistent.py"))["entries"]
    archive = runpy.run_path(str(APP / "microphone/package.py"))["archive"]
    all_entries = unpack(baseline / "system/initramfs.cpio.gz")
    required = ("init", "bin", "bin/busybox", "bin/sh", "dev", "dev/console",
                "proc", "sys", "tmp", "lib", "lib/libc.so", "lib/ld-musl-armhf.so.1",
                "etc", "usr", "usr/bin", "usr/bin/boardctl", "usr/bin/wifi-probe.sh",
                "usr/bin/wifi-cleanup.sh", "usr/bin/wpa_supplicant", "usr/bin/wpa_cli",
                "modules", "modules/wlcore.ko", "modules/wl18xx.ko", "modules/wlcore_sdio.ko")
    entries = {name: all_entries[name] for name in required}
    entries.update({name: entry for name, entry in all_entries.items()
                    if name == "lib/firmware" or name.startswith("lib/firmware/")})
    # Use the verified hardware and Wi-Fi RAM init; omit the persistent boot entry point.
    mode, init, uid, gid = entries["init"]
    line = b'radio4g-boot || echo "U28A_BOOT_FAILED: recovery console available"\n'
    if init.count(line) != 1:
        raise ValueError("Unexpected persistent init")
    entries["init"] = mode, init.replace(line, b"echo RADIO4G_STORAGE_RESCUE_RAM_ONLY\n"), uid, gid
    for name, source in {"curl": transport / "curl", "storage25-reread": transport / "storage25-reread",
                         "storage25-cache": transport / "storage25-cache",
                         **{name: ext4 / name for name in ("e2fsck", "mke2fs", "resize2fs", "dumpe2fs")}}.items():
        data = source.read_bytes()
        if data[:6] != b"\x7fELF\x01\x01" or data[18:20] != b"\x28\x00":
            raise ValueError("Rescue tool is not ARM ELF: " + name)
        headers = subprocess.check_output(["readelf", "-l", str(source)], text=True)
        if "INTERP" in headers:
            raise ValueError("Rescue tool must use static linkage: " + name)
        entries["usr/bin/" + name] = (stat.S_IFREG | 0o755, data, 0, 0)
    if (ext4 / "mke2fs.conf").is_file():
        entries["etc/mke2fs.conf"] = (stat.S_IFREG | 0o644, (ext4 / "mke2fs.conf").read_bytes(), 0, 0)
    for name in ("storage25-maintenance", "storage25-wifi", "storage25-lease"):
        entries["usr/bin/" + name] = (stat.S_IFREG | 0o755, (HERE / (name + ".sh")).read_bytes(), 0, 0)
    entries["etc/storage25-delivery.conf"] = (stat.S_IFREG | 0o644, config, 0, 0)
    path = output / "rescue"
    path.mkdir()
    for name in ("board.dtb", "zImage"):
        link_or_copy(baseline / "system" / name, path / name)
    (path / "initramfs.cpio.gz").write_bytes(archive(entries))
    if unpack(path / "initramfs.cpio.gz") != entries:
        raise ValueError("Rescue initramfs roundtrip failed")
    addresses = {"zImage": "0x12000000", "initramfs.cpio.gz": "0x12c00000", "board.dtb": "0x18000000"}
    manifest = {}
    for name, address in addresses.items():
        data = (path / name).read_bytes()
        manifest[name] = {**pack["descriptor"](data), "address": address, "crc32": f"{zlib.crc32(data):08x}"}
    if manifest["initramfs.cpio.gz"]["bytes"] >= 0x18000000 - 0x12c00000:
        raise ValueError("Rescue overlaps the DTB load address")
    (path / "manifest.json").write_bytes(json_bytes(manifest))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("capture", "baseline", "fallback-gate", "video-gate", "video-runtime",
                 "transport", "ext4", "output"):
        parser.add_argument("--" + name, required=True, type=Path)
    args = parser.parse_args()
    output = args.output.resolve()
    build_root = Path(os.environ["RADIONOVELLI_BUILD_ROOT"]).resolve()
    if build_root not in output.parents or output.exists():
        parser.error("Choose a new delivery directory under RADIONOVELLI_BUILD_ROOT")
    table_plan = table(args.capture)
    fallback, previous = gated(args.fallback_gate, "browser")
    video, current = gated(args.video_gate, "video")
    current["predecessor"] = previous["id"]
    MANAGER.compatible(previous, current)
    if current["id"] == previous["id"] or current["identity"] != previous["identity"] or current["identity"]["cid"] != CID:
        raise ValueError("Invalid pair")
    info = current["components"]["browser/runtime.squashfs"]
    if args.video_runtime.stat().st_size != info["bytes"] or digest(args.video_runtime) != info["sha256"]:
        raise ValueError("Video runtime hash mismatch")
    output.mkdir()
    transfer_slot(output, "fallback", fallback, previous)
    transfer_slot(output, "video", video, current)
    (output / "slots.json").write_bytes(json_bytes({"fallback": previous, "video": current}))
    (output / "layout.json").write_bytes(json_bytes(pack["LAYOUT"]))
    link_or_copy(args.video_runtime, output / "video-runtime.squashfs")
    new_table = pack["sha"](b"".join(table_plan.values()))
    files = ["fallback.tar.gz", "video.tar.gz", "video-runtime.squashfs"]
    for lba in (0, 3264512, 3270656):
        name = f"table-after-{lba}.bin"
        (output / name).write_bytes(table_plan[lba])
        files.append(name)
    (output / "lan-artifacts.json").write_bytes(json_bytes({name: str(output / name) for name in files}))
    (output / "radio-artifacts.sha256").write_text("".join(f"{digest(output / name)}  {name}\n" for name in files))
    free_needed = sum(part["bytes"] for name, part in previous["components"].items()
                      if name in ("app/radio4g-ui", "boot/initramfs.cpio.gz"))
    free_needed += sum(part["bytes"] for name, part in current["components"].items()
                       if name not in ("boot/zImage", "boot/board.dtb"))
    free_needed += sum(part["bytes"] for part in current["components"].values()) + 129 * 1024**2
    fields = {"CID": CID, "OLD_SLOT": OLD_SLOT, "OLD_TABLE": OLD_TABLE, "NEW_TABLE": new_table,
              "FALLBACK_SLOT": previous["id"], "VIDEO_SLOT": current["id"],
              "LAYOUT_MARKER": pack["MARKER"], "STAGING_MIN_KIB": (free_needed + 1023) // 1024}
    for prefix, release in (("FALLBACK", previous), ("VIDEO", current)):
        for name, key in (("app/radio4g-ui", "APP"), ("boot/zImage", "KERNEL"),
                          ("boot/board.dtb", "DTB"), ("boot/initramfs.cpio.gz", "INIT"),
                          ("browser/runtime.squashfs", "RUNTIME")):
            fields[f"{prefix}_{key}_SHA"] = release["components"][name]["sha256"]
    conf = "\n".join(f"{key}={shlex.quote(str(value))}" for key, value in fields.items()) + "\n"
    conf += "artifact_hashes() {\ncat <<'CHECKSUMS'\n"
    conf += (output / "radio-artifacts.sha256").read_text() + "CHECKSUMS\n}\n"
    rescue(output, args.baseline, args.transport, args.ext4, conf.encode())
    for name in ("fallback", "video"):
        gate = args.fallback_gate if name == "fallback" else args.video_gate
        shutil.copyfile(gate / "report.json", output / f"gate-{name}.json")
    checked = sorted(file for file in output.rglob("*") if file.is_file())
    (output / "SHA256SUMS").write_text("".join(f"{digest(file)}  {file.relative_to(output)}\n" for file in checked))
    print(f"{output}: video={current['id']} fallback={previous['id']} minimum initial KiB={fields['STAGING_MIN_KIB']}")


if __name__ == "__main__":
    main()
