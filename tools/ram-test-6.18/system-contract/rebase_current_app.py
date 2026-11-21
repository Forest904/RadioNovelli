#!/usr/bin/env python3
"""Reissue a verified system bundle against the currently installed app."""

import argparse
import gzip
import hashlib
import io
import json
from pathlib import Path
import shutil
import tarfile


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def encoded(value):
    return (json.dumps(value, indent=2, sort_keys=True) + "\n").encode()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("current_app", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--expected-source-current", required=True)
    parser.add_argument("--expected-current", required=True)
    args = parser.parse_args()
    source = args.source.resolve(strict=True)
    current = args.current_app.resolve(strict=True)
    output = args.output.resolve()
    if output.exists() or source in output.parents or output in source.parents:
        parser.error("output must be new and separate from source")
    for checksum in ("SHA256SUMS", "TRANSFER-SHA256SUMS"):
        import subprocess
        subprocess.run(["sha256sum", "-c", checksum], cwd=source, check=True,
                       stdout=subprocess.DEVNULL)
    target = json.loads((source / "target.json").read_text())
    old = target["previous_app_sha256"]
    if old != args.expected_source_current or digest(source / "rollback-app/radio4g-ui") != old:
        raise ValueError("source predecessor mismatch")
    new = digest(current)
    if new != args.expected_current or new == old:
        raise ValueError("new installed app mismatch")
    stage = (source / "stage-p10.sh").read_text()
    if stage.count(old) < 3 or new in stage:
        raise ValueError("unexpected staging script pins")
    shutil.copytree(source, output)
    (output / "rollback-app/radio4g-ui").write_bytes(current.read_bytes())
    (output / "rollback-app/SHA256SUMS").write_text(f"{new}  radio4g-ui\n")
    target["previous_app_sha256"] = new
    (output / "target.json").write_bytes(encoded(target))
    rollback = json.loads((output / "rollback-contract.json").read_text())
    if rollback["current_app_sha256"] != old:
        raise ValueError("rollback contract mismatch")
    rollback["current_app_sha256"] = new
    (output / "rollback-contract.json").write_bytes(encoded(rollback))
    preservation = json.loads((output / "preservation.json").read_text())
    if preservation["installed_current"] != old or preservation["deployable"]:
        raise ValueError("unexpected preservation contract")
    preservation["installed_current"] = new
    (output / "preservation.json").write_bytes(encoded(preservation))
    (output / "stage-p10.sh").write_text(stage.replace(old, new))
    (output / "rebase-current-app.json").write_bytes(encoded(dict(
        schema="radio4g-current-app-rebase-v1",
        source_bundle_id=json.loads((source / "release-manifest.json").read_text())["id"],
        source_app_sha256=old, installed_app_sha256=new,
        system_manifest_sha256=digest(output / "system-manifest.json"),
        app_manifest_sha256=digest(output / "app-manifest.json"),
        live_qualification="NOT_RUN", deployable=False)))
    for name in ("SHA256SUMS", "TRANSFER-SHA256SUMS", "payload.tar.gz"):
        (output / name).unlink()
    files = sorted(p for p in output.rglob("*") if p.is_file())
    (output / "SHA256SUMS").write_text("".join(
        f"{digest(p)}  {p.relative_to(output).as_posix()}\n" for p in files))
    files = sorted(p for p in output.rglob("*") if p.is_file())
    with (output / "payload.tar.gz").open("wb") as raw:
        with gzip.GzipFile(filename="", mode="wb", fileobj=raw, mtime=0) as zipped:
            with tarfile.open(fileobj=zipped, mode="w") as archive:
                for path in files:
                    data = path.read_bytes()
                    info = tarfile.TarInfo(path.relative_to(output).as_posix())
                    info.size = len(data)
                    info.mtime = 0
                    info.mode = 0o644
                    archive.addfile(info, io.BytesIO(data))
    (output / "TRANSFER-SHA256SUMS").write_text(
        f"{digest(output / 'payload.tar.gz')}  payload.tar.gz\n")
    print(f"{output} {digest(output / 'payload.tar.gz')}")


if __name__ == "__main__":
    main()
