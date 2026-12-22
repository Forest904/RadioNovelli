"""Build the Camera maintenance candidate from the installed LTE slot, offline."""
import argparse
import copy
import gzip
import hashlib
import io
import json
from pathlib import Path
import re
import runpy
import shutil
import subprocess
import tarfile
import uuid

APP = Path(__file__).resolve().parents[2]
ROOT = APP.parent
BASE = ROOT / "firmware/ui-prototype/lte-20261123-final/persistent-system/delivery"
BASE_MANIFEST = "89e638c6dccadfa87cbe0d108402fc43d85c3eb4121e09e1b5fcfdf6f380ce4c"
BASE_STAGE = "9bd2b53914e2def18644d4b4fac5d0c9a839e620a8a0af16487ea14784e9073b"


def sha(data):
    return hashlib.sha256(data).hexdigest()


def write_json(path, value):
    path.write_text(json.dumps(value, indent=2, sort_keys=True) + "\n")


def checksums(folder):
    members = sorted(p for p in folder.rglob("*") if p.is_file())
    (folder / "SHA256SUMS").write_text("".join(
        f"{sha(p.read_bytes())}  {p.relative_to(folder).as_posix()}\n" for p in members))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("arm_a", "arm_b", "output"):
        parser.add_argument(arg, type=Path)
    parser.add_argument("--baseline", type=Path, default=BASE,
                        help="location of the pinned LTE delivery")
    parser.add_argument("--previous-app", type=Path,
                        help="verified current ELF if updated since the LTE delivery")
    args = parser.parse_args()
    base = args.baseline
    out = args.output
    if out.exists():
        parser.error("use a new output directory")
    old_manifest = base / "release-manifest.json"
    template = base / "stage-p10.sh"
    if sha(old_manifest.read_bytes()) != BASE_MANIFEST or sha(template.read_bytes()) != BASE_STAGE:
        raise ValueError("installed reference mismatch")
    subprocess.run(["sha256sum", "--quiet", "-c", "SHA256SUMS"], cwd=base, check=True)
    old = json.loads(old_manifest.read_bytes())
    incoming = copy.deepcopy(old)
    parse = runpy.run_path(str(APP / "packaging/package-persistent.py"))["entries"]
    archive = runpy.run_path(str(APP / "components/microphone/package.py"))["archive"]
    entries = parse(base / "system/initramfs.cpio.gz")
    delta = {}
    for name in ("radio4g-ui", "radio4g-camera", "radio4g-camera-preview"):
        data = (args.arm_a / name).read_bytes()
        if data != (args.arm_b / name).read_bytes():
            raise ValueError("ARM build mismatch: " + name)
        delta[name] = data
    delta["radio4g-camera-hardware"] = (APP / "components/camera/hardware.sh").read_bytes().replace(b"\r\n", b"\n")
    previous_app = (args.previous_app or base / "app/radio4g-ui").read_bytes()
    identity = old["identity"]
    for program in (previous_app, delta["radio4g-ui"], delta["radio4g-camera"]):
        if (program[:4] != b"\x7fELF" or program[18:20] != b"\x28\x00" or
                identity["cid"].encode() not in program or uuid.UUID(identity["p4_uuid"]).bytes not in program):
            raise ValueError("app or Camera daemon does not match the pinned ARM target")
    prior_app = sha(previous_app)
    bid = "p4-" + sha((BASE_MANIFEST + prior_app + "".join(sha(delta[n]) for n in sorted(delta))).encode())[:16]
    boot = entries["usr/bin/radio4g-boot"][1]
    if old["id"].encode() not in boot:
        raise ValueError("installed boot helper identity mismatch")
    delta["radio4g-boot"] = boot.replace(old["id"].encode(), bid.encode())
    for name, data in delta.items():
        key = "usr/bin/" + name
        mode, _, major, minor = entries[key]
        entries[key] = mode, data, major, minor
    out.mkdir(parents=True)
    for name in ("system", "browser", "app", "rollback-app"):
        (out / name).mkdir()
    for name in ("zImage", "board.dtb"):
        shutil.copyfile(base / "system" / name, out / "system" / name)
    init = out / "system/initramfs.cpio.gz"
    init.write_bytes(archive(entries))
    if parse(init) != entries or init.stat().st_size >= 0x18000000 - 0x12c00000:
        raise ValueError("invalid initramfs")
    (out / "app/radio4g-ui").write_bytes(delta["radio4g-ui"])
    (out / "rollback-app/radio4g-ui").write_bytes(previous_app)
    for name in ("app", "rollback-app"):
        checksums(out / name)
    prior_root = "/persist/bundles/" + old["id"]
    runtime = json.loads((base / "browser/runtime-reference.json").read_bytes())
    old_reuse = runtime["verified_installed_reuse"].split("/")[3]
    runtime["verified_installed_reuse"] = prior_root + "/browser/runtime.squashfs"
    write_json(out / "browser/runtime-reference.json", runtime)
    incoming.update(id=bid, predecessor=old["id"])
    for name in ("boot/initramfs.cpio.gz", "app/radio4g-ui"):
        path = out / name.replace("boot/", "system/")
        incoming["components"][name] = dict(bytes=path.stat().st_size, sha256=sha(path.read_bytes()))
    new_init = sha(init.read_bytes())
    incoming["system"]["initramfs.cpio.gz"] = new_init
    store = runpy.run_path(str(APP / "packaging/persistent/releases/manager.py"))["Store"]
    store.validate_manifest(None, incoming, {"identity": old["identity"], "layout": old["layout"]})
    store.compatible(old, incoming)
    manifest = out / "release-manifest.json"
    write_json(manifest, incoming)
    baseline_app = old["components"]["app/radio4g-ui"]["sha256"]
    pins = {old["id"]: bid, old_reuse: old["id"], BASE_MANIFEST: sha(manifest.read_bytes()),
            old["system"]["initramfs.cpio.gz"]: new_init,
            baseline_app: sha(delta["radio4g-ui"]),
            sha((base / "rollback-app/radio4g-ui").read_bytes()): prior_app}
    stage = re.sub("|".join(map(re.escape, pins)), lambda m: pins[m[0]], template.read_text())
    start = stage.index("oldroot=")
    end = stage.index('echo "', start)
    preflight = [f'oldroot={prior_root}/app', '[ "$(cat /run/radio4g-app-root)" = "$oldroot" ]']
    for name, value in old["system"].items():
        preflight.append(f"echo '{value}  {prior_root}/boot/{name}' | sha256sum -c -")
    stage = stage[:start] + "\n".join(preflight) + "\n" + stage[end:]
    stage = stage.replace("previous=/bundles/p4-e49c0872ee18733a/boot", "previous=/bundles/" + old["id"] + "/boot")
    (out / "stage-p10.sh").write_text(stage)
    write_json(out / "preservation.json", dict(bundle_id=bid, predecessor=old["id"], qualification="offline"))
    write_json(out / "target.json", dict(previous_app_sha256=prior_app, previous_system=old["system"],
                                          previous_slot=old["id"]))
    checksums(out)
    members = sorted(p for p in out.rglob("*") if p.is_file())
    with (out / "payload.tar.gz").open("wb") as raw:
        with gzip.GzipFile(filename="", mode="wb", fileobj=raw, mtime=0) as zipped:
            with tarfile.open(fileobj=zipped, mode="w") as tar:
                for member in members:
                    data = member.read_bytes()
                    info = tarfile.TarInfo(member.relative_to(out).as_posix())
                    info.size = len(data)
                    info.mode = 0o644
                    tar.addfile(info, io.BytesIO(data))
    print(bid, sha((out / "payload.tar.gz").read_bytes()))


if __name__ == "__main__":
    main()
