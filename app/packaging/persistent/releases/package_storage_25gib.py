"""Build and verify 2.5 GiB system payloads offline, with a pinned runtime reference."""
import argparse
import hashlib
import json
from pathlib import Path
import runpy
import subprocess
import tarfile
import tempfile

APP = Path(__file__).resolve().parents[3]
BASELINE_SHA = "89e638c6dccadfa87cbe0d108402fc43d85c3eb4121e09e1b5fcfdf6f380ce4c"
LAYOUT = {"layout": "proposed-2p5gib", "p10_start": 3272704, "p10_sectors": 5242880,
          "p4_start": 8523776, "p4_sectors": 6356992}
OLD_LAYOUT = {**LAYOUT, "layout": "proposed-2gib", "p10_sectors": 4194304,
              "p4_start": 7475200, "p4_sectors": 7405568}
MARKER = "radio4g-u28a-v3-2p5gib"
RUNTIMES = {
    "browser": {"sha256": "7687a1f2906e2cd5d638703323d70b24db733d302b8ebb6a5a511d5bbf5d9f56", "bytes": 194609152},
    "video": {"sha256": "dfa64c76c92e55cbf0aee1927eec7234d9740578ec307bea73da9b9f0b3129a0", "bytes": 278904832},
}
SCRIPTS = ("radio4g-boot", "radio4g-install", "radio4g-inventory-p4",
           "radio4g-media-mount", "radio4g-v1-check")
PROGRAMS = ("radio4g-ui", "radio4g-camera", "radio4g-microphone", "radio4g-recover")
SYSTEM = ("zImage", "board.dtb", "initramfs.cpio.gz")


def sha(data):
    return hashlib.sha256(data).hexdigest()


def descriptor(data):
    return {"bytes": len(data), "sha256": sha(data)}


def encode(data):
    return (json.dumps(data, indent=2, sort_keys=True) + "\n").encode()


def replace_slot(data, old, new):
    if data.count(old) != 2:
        raise ValueError("Unexpected boot slot references")
    return data.replace(old, new)


def build(baseline, runtime, arm, repro, output):
    if output.exists():
        raise ValueError("Output must be new")
    manifest = (baseline / "release-manifest.json").read_bytes()
    if sha(manifest) != BASELINE_SHA:
        raise ValueError("Unexpected LTE baseline")
    release = json.loads(manifest)
    identity = json.loads((arm / "device-identity.json").read_bytes())
    if identity["cid"] not in ("150100384753443452137d1358903400",
                               "150100384753443452137c5b58fd3400") or \
            identity["p4_uuid"] != release["identity"]["p4_uuid"]:
        raise ValueError("Unexpected target identity")
    release["identity"]["cid"] = identity["cid"]
    for path in (arm, repro):
        if (json.loads((path / "storage-layout.json").read_bytes()) != LAYOUT or
                json.loads((path / "device-identity.json").read_bytes()) != identity):
            raise ValueError("Build identity or geometry mismatch")
    system = {name: (baseline / "system" / name).read_bytes() for name in SYSTEM}
    for name, content in system.items():
        if sha(content) != release["system"][name]:
            raise ValueError("LTE component mismatch: " + name)
    unpack = runpy.run_path(str(APP / "packaging/package-persistent.py"))["entries"]
    archive = runpy.run_path(str(APP / "components/microphone/package.py"))["archive"]
    entries = unpack(baseline / "system/initramfs.cpio.gz")

    def change(name, content):
        mode, _, uid, gid = entries[name]
        entries[name] = (mode, content, uid, gid)

    change("etc/radio4g-device-identity",
           f"radio4g-device-v1 {identity['cid']} {identity['p4_uuid']}\n".encode())
    for name in SCRIPTS:
        path = "usr/bin/" + name
        original = entries[path][1]
        updated = original.replace(b"radio4g-u28a-v2-2gib", MARKER.encode())
        for field in ("p10_sectors", "p4_start", "p4_sectors"):
            updated = updated.replace(str(OLD_LAYOUT[field]).encode(), str(LAYOUT[field]).encode())
        updated = updated.replace(b"150100384753443452137d1358903400", identity["cid"].encode())
        if original == updated:
            raise ValueError("Missing script geometry guard: " + name)
        change(path, updated)
    for name in PROGRAMS:
        content = (arm / name).read_bytes()
        if content[0:4] != b"\x7fELF" or content[18:20] != b"\x28\x00" or content != (repro / name).read_bytes():
            raise ValueError("Invalid or non-reproducible ARM program: " + name)
        if any(value.encode() + b"\0" not in content for value in (MARKER, "8523776", "6356992", "5242880")):
            raise ValueError("ARM program lacks the new storage contract: " + name)
        change("usr/bin/" + name, content)
    for name in ("radio4g-camera-preview", "radio4g-browser-launch"):
        content = (arm / name).read_bytes()
        if content != (repro / name).read_bytes():
            raise ValueError("Non-reproducible helper " + name)
        change("usr/bin/" + name, content)
    change("usr/bin/radio4g-camera-hardware", (APP / "components/camera/hardware.sh").read_bytes())
    change("usr/bin/radio4g-app", (APP / "packaging/persistent/app.sh").read_bytes())
    info = RUNTIMES[runtime]
    change("etc/radio4g-browser.sha256", (info["sha256"] + "\n").encode())
    boot = "usr/bin/radio4g-boot"
    slot = "p4-" + sha(archive(entries))[:16]
    change(boot, replace_slot(entries[boot][1], release["id"].encode(), slot.encode()))
    system["initramfs.cpio.gz"] = archive(entries)
    files = {"app/radio4g-ui": entries["usr/bin/radio4g-ui"][1],
             **{"boot/" + name: content for name, content in system.items()}}
    descriptors = {name: descriptor(content) for name, content in files.items()}
    release.update(id=slot, predecessor=None, layout=LAYOUT["layout"],
                   components={**descriptors, "browser/runtime.squashfs": info},
                   system={name: descriptors["boot/" + name]["sha256"] for name in SYSTEM})
    manager = runpy.run_path(str(APP / "packaging/persistent/releases/manager.py"))["Store"]
    manager.validate_manifest(None, release, release)
    files["release-manifest.json"] = encode(release)
    files["storage-layout.json"] = encode(LAYOUT)
    files["SHA256SUMS"] = "".join(f"{sha(content)}  {name}\n"
                                  for name, content in sorted(files.items())).encode()
    output.mkdir()
    for name, data in files.items():
        path = output / name
        path.parent.mkdir(exist_ok=True)
        path.write_bytes(data)
    tar_bytes = runpy.run_path(str(APP / "packaging/package-v1.py"))["tar_bytes"]
    (output / "payload.tar.gz").write_bytes(tar_bytes(files))
    if unpack(output / "boot/initramfs.cpio.gz") != entries:
        raise ValueError("Initramfs roundtrip failed")
    print(slot)


def verify(output):
    release = json.loads((output / "release-manifest.json").read_bytes())
    manager = runpy.run_path(str(APP / "packaging/persistent/releases/manager.py"))["Store"]
    manager.validate_manifest(None, release, release)
    assert release["layout"] == LAYOUT["layout"]
    assert json.loads((output / "storage-layout.json").read_bytes()) == LAYOUT
    listed = (output / "SHA256SUMS").read_text().splitlines()
    files = {}
    for line in listed:
        digest, name = line.split("  ", 1)
        assert not Path(name).is_absolute() and ".." not in Path(name).parts and name not in files
        files[name] = (output / name).read_bytes()
        assert sha(files[name]) == digest
    with tarfile.open(output / "payload.tar.gz") as payload:
        assert set(payload.getnames()) == set(files) | {"SHA256SUMS"}
        for item in payload:
            expected = (output / "SHA256SUMS").read_bytes() if item.name == "SHA256SUMS" else files[item.name]
            assert item.isfile() and payload.extractfile(item).read() == expected
    for name, info in release["components"].items():
        if name != "browser/runtime.squashfs":
            assert info == descriptor(files[name])
    assert release["components"]["browser/runtime.squashfs"] in RUNTIMES.values()
    entries = runpy.run_path(str(APP / "packaging/package-persistent.py"))["entries"](
        output / "boot/initramfs.cpio.gz")
    assert entries["usr/bin/radio4g-ui"][1] == files["app/radio4g-ui"]
    assert entries["etc/radio4g-browser.sha256"][1].strip().decode() == release["components"]["browser/runtime.squashfs"]["sha256"]
    assert entries["usr/bin/radio4g-boot"][1].count(release["id"].encode()) == 2
    for name in SCRIPTS:
        subprocess.run(["sh", "-n"], input=entries["usr/bin/" + name][1], check=True)
    identity = release["identity"]
    assert entries["etc/radio4g-device-identity"][1] == (
        f"radio4g-device-v1 {identity['cid']} {identity['p4_uuid']}\n".encode())
    with tempfile.TemporaryDirectory() as temp:
        for name in PROGRAMS[:-1]:
            path = Path(temp) / name
            path.write_bytes(entries["usr/bin/" + name][1])
            path.chmod(0o700)
            result = subprocess.check_output(["qemu-arm", str(path), "--device-identity"], text=True).strip()
            assert result == f"radio4g-device-v1 {identity['cid']} {identity['p4_uuid']}", (name, result)
            if name == "radio4g-ui":
                assert subprocess.check_output(["qemu-arm", str(path), "--browser-api"], text=True).strip() == release["browser_api"]
    print("STORAGE_25GIB_PAYLOAD_PASS", release["id"])


def test(output):
    """Run the actual boot gate against matched, old, and mixed geometry."""
    release = json.loads((output / "release-manifest.json").read_bytes())
    identity = release["identity"]
    entries = runpy.run_path(str(APP / "packaging/package-persistent.py"))["entries"](
        output / "boot/initramfs.cpio.gz")
    boot = entries["usr/bin/radio4g-boot"][1].decode()
    with tempfile.TemporaryDirectory() as temp:
        root = Path(temp)
        for name in ("bin", "dev", "proc", "persist", "run"):
            (root / name).mkdir()
        (root / "dev/mmcblk2p10").touch()
        (root / "proc/cmdline").write_text("radio4g.uuid=" + identity["p10_uuid"])
        (root / "persist/radio4g-layout").write_text(MARKER)
        commands = {"blkid": f"""echo 'UUID="{identity["p10_uuid"]}"'""",
                    "mount": "echo TEST_MOUNT", "radio4g-app": "echo TEST_APP"}
        for name, body in commands.items():
            dest = root / "bin" / name
            dest.write_text("#!/bin/sh\n" + body + "\n")
            dest.chmod(0o700)
        boot = boot.replace("[ -b", "[ -f")
        for prefix in ("/proc/", "/sys/", "/dev/mmcblk", "/persist", "/run/"):
            boot = boot.replace(prefix, temp + prefix)
        disk = root / "sys/class/block/mmcblk2"
        (disk / "device").mkdir(parents=True)
        (disk / "device/cid").write_text(identity["cid"])
        for n in (4, 10):
            Path(f"{disk}p{n}").mkdir()
        for geometry, expected in ((LAYOUT, True), (OLD_LAYOUT, False),
                                   ({**LAYOUT, "p4_start": OLD_LAYOUT["p4_start"]}, False)):
            for n in (4, 10):
                for name, key in (("start", "start"), ("size", "sectors")):
                    Path(f"{disk}p{n}/{name}").write_text(str(geometry[f"p{n}_{key}"]))
            result = subprocess.run(["sh"], input=boot, text=True, capture_output=True,
                                    env={"PATH": temp + "/bin:/usr/bin:/bin"})
            assert (result.returncode == 0) == expected, result
            assert ("TEST_MOUNT" in result.stdout) == expected, result.stdout
            assert ("TEST_APP" in result.stdout) == expected, result.stdout
    print("STORAGE_25GIB_BOOT_GEOMETRY_PASS")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_subparsers(dest="mode", required=True)
    build_args = modes.add_parser("build")
    build_args.add_argument("baseline", type=Path)
    build_args.add_argument("runtime", choices=RUNTIMES)
    for field in ("arm", "repro", "output"):
        build_args.add_argument(field, type=Path)
    for mode in ("verify", "test"):
        modes.add_parser(mode).add_argument("output", type=Path)
    args = vars(parser.parse_args())
    mode = args.pop("mode")
    {"build": build, "verify": verify, "test": test}[mode](**args)


if __name__ == "__main__":
    main()
