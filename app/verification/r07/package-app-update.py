#!/usr/bin/env python3
"""Package only the UI ELF from a completed, reproducible offline R07 gate."""
import argparse
import gzip
import hashlib
import io
import json
import os
from pathlib import Path
import re
import tarfile
from verify import source_files

ROOT = Path(__file__).resolve().parents[3]
R07_BOOT = "p4-3f959fb2970a4564"
LTE_BOOT = "p4-bb4720d565220646"
EQ2_ELF = "4244b133cec55307ab61999fbdda1da27f5ccd326bbb3bd5152afb621960048a"


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("gate", type=Path)
    parser.add_argument("--expected-installed-sha256", required=True)
    parser.add_argument("--expected-boot", choices=(R07_BOOT, LTE_BOOT), default=R07_BOOT)
    args = parser.parse_args()
    if not re.fullmatch(r"[0-9a-f]{64}", args.expected_installed_sha256):
        parser.error("expected installed SHA-256 must have 64 lowercase hex digits")
    if args.expected_installed_sha256 == EQ2_ELF and args.expected_boot != LTE_BOOT:
        parser.error("the installed EQ2 baseline requires --expected-boot " + LTE_BOOT)
    base = Path(os.environ["RADIONOVELLI_BUILD_ROOT"]).resolve()
    gate = args.gate.resolve()
    if base not in gate.parents or ROOT in gate.parents:
        parser.error("gate must be outside Git under RADIONOVELLI_BUILD_ROOT")
    report_path = gate / "report.json"
    report = json.loads(report_path.read_text())
    if (report.get("schema") != "radio4g-r07-offline-v1" or
            report.get("status") != "PASS" or report.get("failures") or
            any(step["exit"] != 0 for step in report["steps"].values())):
        parser.error("a complete PASS report is required")
    for required in ("layout", "compiled-inventory", "source-stable", "arm-repro", "payload-repro", "r06-full",
                     "app-manager-contract"):
        if report["steps"].get(required, {}).get("exit") != 0:
            parser.error("missing gate: " + required)
    if sha(gate / "sources.tar.gz") != report["hashes"]["sources.tar.gz"]:
        parser.error("source archive changed after the gate")
    sources = json.loads((gate / "source-hashes.json").read_text())
    expected_names = {name for name in sources if name.startswith(("app/", "tools/prototype-ui/"))}
    current_names = {p.relative_to(ROOT).as_posix() for p in source_files()
                     if p.relative_to(ROOT).as_posix().startswith(("app/", "tools/prototype-ui/"))}
    if expected_names != current_names:
        parser.error("application source inventory changed after the gate")
    for name, expected in sources.items():
        if name.startswith(("app/", "tools/prototype-ui/")) and sha(ROOT / name) != expected:
            parser.error("application source changed after the gate: " + name)
    for name in ("radio4g-ui", "radio4g-camera", "radio4g-microphone", "radio4g-recover"):
        left, right = gate / "arm-a" / name, gate / "arm-b" / name
        if (sha(left) != sha(right) or sha(left) != report["hashes"]["arm-a/" + name] or
                sha(right) != report["hashes"]["arm-b/" + name]):
            parser.error("ARM outputs changed or differ: " + name)
    output = gate / "app-update"
    output.mkdir()  # Never overwrite a previous candidate.
    binary = output / "radio4g-ui"
    binary.write_bytes((gate / "arm-a/radio4g-ui").read_bytes())
    binary.chmod(0o755)
    manager = output / "radio4g-app"
    manager.write_text((ROOT / "app/packaging/persistent/app.sh").read_text())
    manager.chmod(0o755)
    manifest = {
        "schema": "radio4g-r07-app-only-v1", "status": "OFFLINE_DIAGNOSTIC",
        "gate": gate.name, "gate_report_sha256": sha(report_path),
        "source_archive_sha256": report["hashes"]["sources.tar.gz"],
        "app_sha256": sha(binary), "app_bytes": binary.stat().st_size,
        "ram_manager_sha256": sha(manager), "manager_installation": "RAM only; no initramfs replacement",
        "expected_installed_sha256": args.expected_installed_sha256,
        "expected_boot": args.expected_boot,
        "device_identity": json.loads((gate / "arm-a/device-identity.json").read_text()),
        "system_update": False, "live_verified": False,
        "preserve": ["hardware", "kernel", "initramfs", "DTB", "bootloader",
                     "golden audio", "p6", "media archives", "scroll7 rollback"],
        "live_preflight_required": ["actual app and radio state", "CID and UUIDs",
            "p10 2 GiB / p4 3616 MiB layout", "installed ELF hash and current/previous",
            "free space", "p4/p10 read-only", "tainted=0", "independent RAM recovery"],
        "limitations": ["DAB Play requires fresh enumeration and identity revalidation; new-unit RF/audio remains unqualified",
            "RDS PS names require live same-tune PI/PS evidence",
            "offline tests do not qualify hardware, shutdown timing or eMMC durability"],
    }
    (output / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    (output / "README.txt").write_text(
        "R07 app-only candidate; no live action performed or authorized by this archive.\n"
        "Read docs/research/linux-6.18/application.md before live testing.\n"
        "Recheck every manifest preflight item on the actual unit. A mismatch blocks update.\n"
        "radio4g-app in this archive is a RAM-only manager with early failed-exit reporting.\n"
        "Do NOT replace /usr/bin/radio4g-app or change the initramfs.\n"
        "The RAM manager requires the matching radio4g-recover sync-app helper for writes.\n"
        "A failed exit returns early but retains its lock and refuses update.\n"
        "The installed manager remains unchanged and can still wait six minutes on failure.\n"
        f"Verify boot {args.expected_boot} and installed ELF {args.expected_installed_sha256}.\n"
        "Record current and previous before activation. Preserve the previous release for manual rollback.\n"
        "Linux app transfer may use 460800 baud; kernel/initramfs/DTB use 115200.\n"
        "No POR, ClearDB, saveenv, partition changes or implicit eMMC writes.\n"
    )
    files = sorted(output.iterdir())
    (output / "SHA256SUMS").write_text("".join(f"{sha(p)}  {p.name}\n" for p in files))
    archive = gate / "app-update.tar.gz"
    with archive.open("xb") as raw:
        with gzip.GzipFile(filename="", fileobj=raw, mode="wb", mtime=0) as zipped:
            with tarfile.open(fileobj=zipped, mode="w") as tar:
                for path in sorted(output.iterdir()):
                    data = path.read_bytes()
                    info = tarfile.TarInfo("app-update/" + path.name)
                    info.size = len(data)
                    info.mode = 0o755 if path.name in ("radio4g-ui", "radio4g-app") else 0o644
                    tar.addfile(info, io.BytesIO(data))
    (gate / "app-update.sha256").write_text(f"{sha(archive)}  {archive.name}\n")
    print(json.dumps({"archive": str(archive), "sha256": sha(archive),
                      "app_sha256": sha(binary)}, indent=2))


if __name__ == "__main__":
    main()
