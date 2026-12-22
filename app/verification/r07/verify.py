#!/usr/bin/env python3
"""Run the offline R07 gate in a new directory under RADIONOVELLI_BUILD_ROOT."""
import argparse
import gzip
import hashlib
import io
import json
import os
from pathlib import Path
import platform
import signal
import subprocess
import sys
import tarfile
import time

ROOT = Path(__file__).resolve().parents[3]
APP = ROOT / "app"
CID = os.environ.get("RADIO_R07_CID", "150100384753443452137d1358903400")
if CID not in ("150100384753443452137d1358903400",
               "150100384753443452137c5b58fd3400"):
    raise ValueError("Unsupported R07 target CID")
P4_UUID = "436b6660-170a-4ad0-b345-cf950b83b59f"


def digest(path):
    h = hashlib.sha256()
    with path.open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def version(*command):
    try:
        result = subprocess.run(command, cwd=ROOT, capture_output=True,
                                text=True, timeout=10, check=True)
        return (result.stdout or result.stderr).splitlines()[0]
    except (OSError, subprocess.SubprocessError, IndexError):
        return "unavailable"


def source_files():
    command = ["git", "-c", "filter.lfs.required=false", "-c", "filter.lfs.process=",
               "ls-files", "--cached", "--others", "--exclude-standard", "-z", "--",
               "README.md", "app", "tools/prototype-ui", "docs/research"]
    names = subprocess.check_output(command, cwd=ROOT).split(b"\0")
    return [ROOT / os.fsdecode(name) for name in sorted(set(names)) if name and
            (ROOT / os.fsdecode(name)).is_file()]


def snapshot(output):
    files = source_files()
    hashes = {path.relative_to(ROOT).as_posix(): digest(path) for path in files}
    with (output / "sources.tar.gz").open("wb") as raw:
        with gzip.GzipFile(filename="", mode="wb", fileobj=raw, mtime=0) as zipped:
            with tarfile.open(fileobj=zipped, mode="w") as archive:
                for path in files:
                    data = path.read_bytes()
                    info = tarfile.TarInfo(path.relative_to(ROOT).as_posix())
                    info.size = len(data)
                    info.mtime = 0
                    info.mode = 0o644
                    archive.addfile(info, io.BytesIO(data))
    (output / "source-hashes.json").write_text(json.dumps(hashes, indent=2) + "\n")
    return hashes


def command_step(report, label, command, output, timeout=3600, env=None):
    start = time.monotonic()
    with (output / (label + ".log")).open("w") as log:
        try:
            process = subprocess.Popen(command, cwd=ROOT, env=env,
                                       stdout=log, stderr=subprocess.STDOUT,
                                       start_new_session=True)
            try:
                code = process.wait(timeout=timeout)
            except subprocess.TimeoutExpired:
                os.killpg(process.pid, signal.SIGKILL)
                process.wait()
                code = "timeout"
            except BaseException:
                os.killpg(process.pid, signal.SIGKILL)
                process.wait()
                raise
        except OSError as error:
            code = str(error)
    report["steps"][label] = {"command": command, "exit": code,
                              "seconds": round(time.monotonic() - start, 2)}
    return code == 0


def required_step(report, label, reason):
    report["steps"][label] = {"exit": "missing", "reason": reason}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--chromium", type=Path, required=True,
                        help="existing verified host chrome-headless-shell")
    parser.add_argument("--strace", type=Path,
                        help="existing offline strace binary; defaults to the R06 tool cache")
    parser.add_argument("--app-version", help="app version advertised to server sync")
    parser.add_argument("--wifi-prefix", type=Path,
                        help="ARM Wi-Fi TLS prefix for both reproducible builds")
    parser.add_argument("--migration-baseline", type=Path, help="pinned LTE delivery for the 2.5 GiB gate")
    parser.add_argument("--migration-runtime", choices=("browser", "video"))
    args = parser.parse_args()
    if bool(args.migration_baseline) != bool(args.migration_runtime):
        parser.error("--migration-baseline and --migration-runtime are required together")
    layout = "proposed-2p5gib" if args.migration_baseline else "proposed-2gib"
    build_root = os.environ.get("RADIONOVELLI_BUILD_ROOT")
    if not build_root:
        parser.error("RADIONOVELLI_BUILD_ROOT is required")
    base = Path(build_root).resolve()
    output = args.output.resolve()
    if base not in output.parents or ROOT in output.parents or output.exists():
        parser.error("output must be new, outside Git and under RADIONOVELLI_BUILD_ROOT")
    output.mkdir(parents=True)
    env = os.environ.copy()
    app_version_args = ([f"-DRADIO_CONNECTED_VERSION={args.app_version}"]
                        if args.app_version is not None else [])
    arm_tls_args = ([f"-DRADIO_WIFI_PREFIX={args.wifi_prefix.resolve()}"]
                    if args.wifi_prefix is not None else [])
    report = {"schema": "radio4g-r07-offline-v1", "status": "OPEN",
              "revision": subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT,
                                                  text=True).strip(),
              "storage_layout": layout,
              "environment": {"platform": platform.platform(), "python": sys.version,
                              "build_root": str(base),
                              "ubuntu": version("lsb_release", "-ds"),
                              "tools": {name: version(*command) for name, command in {
                                  "cmake": ("cmake", "--version"),
                                  "gcc": ("gcc", "--version"),
                                  "arm_gcc": ("arm-linux-gnueabihf-gcc", "--version"),
                                  "qemu": ("qemu-arm", "--version"),
                                  "strace": ("strace", "--version"),
                              }.items()}}, "steps": {}, "hashes": {}}
    status = subprocess.check_output(["git", "-c", "filter.lfs.required=false",
                                      "-c", "filter.lfs.process=", "status", "--short", "--",
                                      "README.md", "app", "tools/prototype-ui", "docs/research"],
                                     cwd=ROOT, text=True)
    (output / "git-status.txt").write_text(status)
    report["source_dirty"] = bool(status)
    initial = snapshot(output)
    report["hashes"]["sources.tar.gz"] = digest(output / "sources.tar.gz")
    chrome = args.chromium.resolve()
    if chrome.is_file():
        report["hashes"]["chromium-host"] = digest(chrome)
    else:
        required_step(report, "chromium-host", "executable absent")
    trace_tool = (args.strace or base / "firmware/ui-prototype/r06-work/strace-tool/usr/bin/strace").resolve()
    trace_ok = trace_tool.is_file()
    if trace_ok:
        report["hashes"]["strace"] = digest(trace_tool)
        report["environment"]["strace_version"] = version(str(trace_tool), "--version")
    else:
        required_step(report, "strace", "offline binary absent")
    if not report["environment"]["ubuntu"].startswith("Ubuntu 24.04"):
        required_step(report, "ubuntu-24.04", "Ubuntu 24.04 environment not verified")
    try:
        if args.wifi_prefix is not None:
            for name in ("libssl.a", "libcrypto.a"):
                archive = args.wifi_prefix.resolve() / "lib" / name
                if archive.is_file():
                    report["hashes"]["arm-tls/" + name] = digest(archive)
                else:
                    required_step(report, "arm-tls/" + name, "archive absent")
        command_step(report, "layout", [sys.executable,
                     str(APP / "verification/check-layout.py")], output, 120, env)
        command_step(report, "boundaries", [sys.executable,
                     str(APP / "verification/boundaries/check-boundaries.py")], output, 120, env)
        host = output / "host"
        app_version_args.append("-DCMAKE_EXPORT_COMPILE_COMMANDS=ON")
        host_env = dict(env, RADIO_UI_BUILD_DIR=str(host))
        host_ok = command_step(report, "host-suite",
                               ["bash", str(APP / "scripts/build/build.sh"), *app_version_args,
                                *([f"-DRADIO_STORAGE_LAYOUT={layout}", "-DRADIO_DEVICE_CID=" + CID,
                                   "-DRADIO_MEDIA_UUID=" + P4_UUID] if args.migration_baseline else [])],
                               output, 3600, host_env)
        arm_ok = {}
        for variant in ("a", "b"):
            arm = output / ("arm-" + variant)
            arm_env = dict(env, RADIO_UI_BUILD_DIR=str(arm))
            arm_ok[variant] = command_step(report, "arm-" + variant,
                ["bash", str(APP / "scripts/build/build-linux.sh"),
                 "-DRADIO_DEVICE_CID=" + CID, "-DRADIO_MEDIA_UUID=" + P4_UUID,
                 "-DRADIO_STORAGE_LAYOUT=" + layout, *app_version_args, *arm_tls_args],
                output, 3600, arm_env)
            if arm_ok[variant]:
                lock_check = "arm-" + variant + "-openssl-lock"
                if command_step(report, lock_check,
                    ["arm-linux-gnueabihf-objdump", "-d", "--disassemble=CRYPTO_THREAD_lock_new",
                     str(arm / "radio4g-ui")], output, 60, arm_env):
                    if "pthread_rwlock_init>" not in (output / (lock_check + ".log")).read_text():
                        report["steps"][lock_check]["exit"] = "pthread-lock-missing"
                for name in ("radio4g-ui", "radio4g-camera", "radio4g-microphone",
                             "radio4g-recover"):
                    path = arm / name
                    if path.is_file():
                        report["hashes"][f"arm-{variant}/{name}"] = digest(path)
                    else:
                        required_step(report, f"arm-{variant}-{name}", "component absent")
        if all(arm_ok.values()):
            arm_a = output / "arm-a"
            arm_b = output / "arm-b"
            components = ("radio4g-ui", "radio4g-camera", "radio4g-microphone",
                          "radio4g-recover")
            equal = all((arm_a / name).is_file() and (arm_b / name).is_file() and
                        digest(arm_a / name) == digest(arm_b / name) for name in components)
            report["steps"]["arm-repro"] = {"exit": 0 if equal else "different"}
            if args.migration_baseline:
                migration = [sys.executable, str(APP / "packaging/persistent/releases/package_storage_25gib.py")]
                package = migration + ["build", str(args.migration_baseline.resolve()),
                                       args.migration_runtime, str(arm_a), str(arm_b)]
                verify_payload = migration + ["verify"]
                transactions = migration + ["test"]
            else:
                package = [sys.executable, str(APP / "components/browser/package-triage8.py"),
                           "--build", str(arm_a), "--repro", str(arm_b), "--output"]
                verify_payload = [sys.executable, str(APP / "components/browser/verify-triage8.py")]
                transactions = [sys.executable, str(APP / "components/browser/test_triage8_bundle.py")]
            for variant in ("a", "b"):
                command_step(report, "package-" + variant,
                    package + [str(output / ("payload-" + variant))], output, 1800, env)
            for variant in ("a", "b"):
                payload = output / ("payload-" + variant)
                if (payload / "payload.tar.gz").is_file():
                    report["hashes"][f"payload-{variant}/payload.tar.gz"] = digest(payload / "payload.tar.gz")
                    command_step(report, "verify-payload-" + variant,
                        verify_payload + [str(payload)], output, 300, env)
                else:
                    required_step(report, "verify-payload-" + variant, "payload absent")
            left = report["hashes"].get("payload-a/payload.tar.gz")
            right = report["hashes"].get("payload-b/payload.tar.gz")
            report["steps"]["payload-repro"] = {"exit": 0 if left and left == right else "different"}
            if left:
                command_step(report, "bundle-transactions",
                    transactions + [str(output / "payload-a")], output, 300, env)
        else:
            for label in ("arm-repro", "package-a", "package-b", "payload-repro",
                          "verify-payload-a", "verify-payload-b", "bundle-transactions"):
                required_step(report, label, "ARM build failed")
        command_step(report, "manager-transactions",
                     [sys.executable, str(APP / "packaging/persistent/releases/test_releases.py")],
                     output, 300, env)
        command_step(report, "app-manager-contract",
                     [sys.executable, str(APP / "tests/contracts/persistent_test.py")],
                     output, 60, env)
        qemu = output / "qemu"
        qemu_ok = command_step(report, "qemu-build",
            ["bash", str(APP / "verification/r07/build-qemu.sh"), str(qemu)], output, 300, env)
        command_step(report, "asan-ubsan",
            ["bash", str(APP / "verification/r07/sanitizers.sh"), str(output / "sanitizers")],
            output, 300, env)
        if qemu_ok:
            for name in ('bt-pending-arm','mic-writer-arm','pcm-equalizer-arm','tuner-pcm-arm','personal-arm'):
                command_step(report,name,['qemu-arm',str(qemu/name)],output,60,env)
            for name in ("coordinator-arm", "source-matrix-arm", "uart-arm", "fm-scan-pty-arm",
                         "dab-scan-arm", "dab-identity-arm", "bt-pending-arm", "mic-writer-arm", "personal-arm"):
                binary = qemu / name
                if binary.is_file():
                    report["hashes"][f"qemu/{name}"] = digest(binary)
                else:
                    required_step(report, f"qemu-{name}", "contract binary absent")
        if host_ok and all(arm_ok.values()):
            command_step(report, "compiled-inventory", [sys.executable,
                         str(APP / "verification/boundaries/check-boundaries.py"),
                         "--contracts-only", "--compiled", str(host), str(output / "arm-a")],
                         output, 120, env)
        if host_ok and all(arm_ok.values()) and qemu_ok and trace_ok and chrome.is_file() and report["steps"].get("payload-repro", {}).get("exit") == 0:
            command_step(report, "r06-full",
                [sys.executable, str(APP / "verification/r06/verify.py"), str(output / "r06"),
                 "--build", str(host), "--chromium", str(args.chromium.resolve()),
                 "--strace", str(trace_tool), "--qemu-dir", str(qemu),
                 "--arm-a", str(output / "arm-a"), "--arm-b", str(output / "arm-b"),
                 "--payload-a", str(output / "payload-a"),
                 "--payload-b", str(output / "payload-b")], output, 3600, env)
        else:
            required_step(report, "r06-full", "host, ARM, QEMU, strace, Chromium or payload prerequisite failed")
        report["steps"]["source-stable"] = {
            "exit": 0 if initial == {path.relative_to(ROOT).as_posix(): digest(path)
                                      for path in source_files()} else "changed-during-run"}
    except BaseException as error:
        required_step(report, "gate-interrupted", type(error).__name__)
        raise
    finally:
        failures = [name for name, result in report["steps"].items() if result["exit"] != 0]
        report["status"] = "PASS" if not failures else "OPEN"
        report["failures"] = failures
        (output / "report.json").write_text(json.dumps(report, indent=2) + "\n")
    print(f"R07 {report['status']} {output / 'report.json'} failures={report['failures']}")
    return bool(report["failures"])


if __name__ == "__main__":
    raise SystemExit(main())
