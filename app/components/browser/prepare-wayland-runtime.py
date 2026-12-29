#!/usr/bin/env python3
"""Combine the pinned browser cache with reviewed Weston ARM archives."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def validate(path, entries):
    for entry in entries:
        archive = path / entry["archive"]
        if digest(archive) != entry["sha256"]:
            raise ValueError(f"Changed archive: {archive}")
        metadata = subprocess.check_output(
            ["dpkg-deb", "-f", str(archive), "Package", "Version", "Architecture"],
            text=True,
        )
        fields = dict(line.split(": ", 1) for line in metadata.splitlines())
        if any(fields[key] != entry[key] for key in ("Package", "Version", "Architecture")):
            raise ValueError(f"Changed package metadata: {archive}")


def check_wayland_pair(base, extra):
    # Weston loads both libraries in one process. A mismatched wl_shm_interface
    # can prevent wl_global_create from publishing wl_shm on the panel.
    versions = {item["Package"]: item["Version"] for item in base + extra}
    if versions["libwayland-client0"] != versions["libwayland-server0"]:
        raise ValueError("Wayland client and server must use the same release for wl_shm")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--base", type=Path, required=True)
    parser.add_argument("--weston", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    source = Path(__file__).resolve().parent
    base = json.loads((source / "runtime-packages.json").read_text())
    extra = json.loads((source / "wayland-runtime-packages.json").read_text())
    if {entry["Package"] for entry in base} & {entry["Package"] for entry in extra}:
        raise ValueError("Wayland packages overlap the browser base")
    check_wayland_pair(base, extra)
    validate(args.base / "debs", base)
    validate(args.weston / "debs", extra)
    args.output.mkdir()
    (args.output / "debs").mkdir()
    for entry in base + extra:
        origin = (args.base if entry in base else args.weston) / "debs" / entry["archive"]
        os.link(origin, args.output / "debs" / entry["archive"])
    (args.output / "SHA256SUMS.debs").write_text("".join(
        f"{entry['sha256']}  {entry['archive']}\n" for entry in base + extra
    ))
    for name in ("cacert-2026-09-25.pem", "MPL-2.0.txt"):
        shutil.copyfile(args.base / name, args.output / name)
    print(f"Prepared {len(base)} browser and {len(extra)} Weston archives")


if __name__ == "__main__":
    main()
