#!/usr/bin/env python3
"""Run bounded offline R06 evidence in a fresh directory outside Git."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import signal
import shutil
import subprocess
import sys
import tempfile
import time
from audit_writes import audit, within_budget

ROOT = Path(__file__).resolve().parents[3]
CASES = {
    "FM": ["t4b-uart-contract", "fm-scan-cancel-contract", "fm-scan-pty-contract",
           "fm-integration-contract", "fm-sequence-contract"],
    "DAB": ["dab-catalog-contract", "dab-scan-contract", "fm-catalog-runner-contract",
            "station-cache-contract", "fm-integration-contract", "fm-scan-pty-contract",
            "application-runtime-contract"],
    "CD": ["cd-audio-contract", "simulator-cd-controls", "application-runner-contract"],
    "Web": ["web-stream-contract", "web-audio-contract", "network-runner-contract",
            "cd-audio-contract", "sd-audio-contract"],
    "SD": ["sd-storage-contract", "sd-audio-contract", "simulator-sd-controls"],
    "Camera": ["camera-service-contract", "camera-preview-client", "capture-archive-contract",
               "sd-audio-contract"],
    "Microfono": ["microphone-contract", "microphone-hardware-contract",
                  "simulator-microphone", "capture-archive-contract", "shutdown-audio-fault",
                  "sd-audio-contract"],
    "Browser": ["browser-session-contract", "browser-pipe-contract", "browser-audio-ownership",
                "sd-audio-contract"],
}
BUDGETS = json.loads((Path(__file__).with_name("budgets.json")).read_text())

def parse_resource(value):
    parts = dict(re.findall(r"(user_s|system_s|max_rss_kib|fs_out)=([0-9.]+)",value))
    if len(parts) != 4:
        raise ValueError("resource measurement incomplete")
    return {key: float(number) for key,number in parts.items()}

def tool_version(command):
    try:
        result=subprocess.run(command, capture_output=True, text=True,
                              timeout=10, check=True)
        return (result.stdout or result.stderr).splitlines()[0]
    except (OSError, subprocess.SubprocessError, IndexError):
        return "unavailable"

def build_config(build):
    cache=build / "CMakeCache.txt"
    if not cache.exists():
        return {"cache": "missing"}
    keys={"CMAKE_BUILD_TYPE", "CMAKE_C_COMPILER", "RADIO_DEVICE_CID",
          "RADIO_MEDIA_UUID", "RADIO_STORAGE_LAYOUT"}
    settings={}
    for line in cache.read_text(errors="replace").splitlines():
        if not line or line[0] in "/#" or "=" not in line or ":" not in line:
            continue
        name=line.split(":",1)[0]
        if name in keys:
            settings[name]=line.split("=",1)[1]
    return settings

def app_metrics(log):
    samples=[]
    for line in log.read_text().splitlines():
        if "R06_APP_METRICS " not in line:
            continue
        fields=dict((key,int(value)) for key,value in
                    re.findall(r"([a-z0-9_]+)=([0-9]+)",line))
        samples.append(fields)
    return samples

def run(args, output, timeout, env=None):
    start = time.monotonic()
    with output.open("w") as log:
        process = subprocess.Popen(args, cwd=ROOT, env=env, stdout=log,
                                   stderr=subprocess.STDOUT, start_new_session=True)
        try:
            result = process.wait(timeout=timeout)
        except subprocess.TimeoutExpired:
            os.killpg(process.pid, signal.SIGKILL)
            process.wait()
            result = "timeout"
    if result != "timeout":
        try:
            os.killpg(process.pid, 0)
        except ProcessLookupError:
            pass
        else:
            os.killpg(process.pid, signal.SIGKILL)
            result = "process-group-leak"
    return {"exit": result, "wall_s": round(time.monotonic()-start, 3)}

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="new evidence directory outside Git")
    parser.add_argument("--build", type=Path, help="existing completed host build")
    parser.add_argument("--chromium", type=Path, help="verified host chrome-headless-shell")
    parser.add_argument("--strace", type=Path,
                        help="strace with ptrace permission for child-service write audit")
    parser.add_argument("--arm-a", type=Path, help="first independent ARM build")
    parser.add_argument("--arm-b", type=Path, help="second independent ARM build")
    parser.add_argument("--payload-a", type=Path, help="first packaged payload")
    parser.add_argument("--payload-b", type=Path, help="second packaged payload")
    parser.add_argument("--qemu-dir", type=Path,
                        help="directory with six ARM contracts including DAB scanner and identity")
    args = parser.parse_args()
    output = args.output.resolve()
    if ROOT == output or ROOT in output.parents or output.exists():
        parser.error("output must be a new directory outside the repository")
    output.mkdir(parents=True)
    build = args.build.resolve() if args.build else output / "host"
    env = os.environ.copy()
    env["RADIO_UI_BUILD_DIR"] = str(build)
    evidence = {"schema": "radio4g-r06-local-v1", "budgets": BUDGETS,
                "environment": {
        "platform": platform.platform(), "python": sys.version.split()[0],
        "build": str(build), "build_config": build_config(build), "seed": 606,
        "load_at_start": os.getloadavg(), "diagnostics_active": False,
        "tools": {name: tool_version(command) for name,command in {
            "cmake": ["cmake", "--version"], "ctest": ["ctest", "--version"],
            "qemu-arm": ["qemu-arm", "--version"],
            "gcc": ["gcc", "--version"], "clang": ["clang", "--version"],
        }.items()},
    }, "matrix": CASES, "results": {}}
    with (output / "revision.txt").open("w") as f:
        subprocess.run(["git", "rev-parse", "HEAD"], cwd=ROOT, stdout=f, check=True)
        # Restrict status to app/docs: WSL may lack git-lfs for hardware files.
        subprocess.run(["git", "-c", "filter.lfs.required=false",
                        "-c", "filter.lfs.process=", "status", "--short", "--",
                        "tools/prototype-ui", "docs/research"], cwd=ROOT,
                       stdout=f, check=True)
    if not args.build:
        evidence["results"]["build"] = run(["bash", "tools/prototype-ui/build.sh"],
                                               output / "build.log", 3600, env)
    if evidence["results"].get("build", {"exit": 0})["exit"] == 0:
        checks = sorted(set(sum(CASES.values(), [])) | {
            "application-coordinator-contract", "resources-contract",
            "shutdown-runner-contract", "r01-domain-boundaries",
            "source-matrix-contract", "persist-recovery-contract",
            "persistent-state-contract", "preferences-writer-contract",
            "time-runner-contract", "simulator-ui-intentions",
            "simulator-r06-app-budget"})
        inventory = subprocess.run(["ctest", "--test-dir", str(build),
                                    "--show-only=json-v1"], cwd=ROOT,
                                   capture_output=True, text=True, check=True)
        available = {test["name"] for test in json.loads(inventory.stdout)["tests"]}
        for name in checks:
            if name not in available:
                evidence["results"][name] = {"exit": "missing", "wall_s": 0}
                continue
            command = ["ctest", "--test-dir", str(build), "-R", f"^{name}$",
                       "--output-on-failure"]
            if name=="simulator-r06-app-budget":
                command += ["--repeat", "until-fail:3", "-V"]
            if shutil.which("/usr/bin/time"):
                command = ["/usr/bin/time", "-f", "user_s=%U system_s=%S max_rss_kib=%M fs_out=%O",
                           "-o", str(output / f"{name}.time")] + command
            evidence["results"][name] = run(command,output / f"{name}.log",120)
            metric = output / f"{name}.time"
            if metric.exists():
                evidence["results"][name]["resource"] = metric.read_text().strip()
        host_metrics=[]
        for name in checks:
            result=evidence["results"][name]
            if result["exit"]==0 and "resource" in result:
                host_metrics.append((name,result["wall_s"],parse_resource(result["resource"])))
        limits=BUDGETS["host_ctest"]
        over=[]
        if sum(wall for _,wall,_ in host_metrics)>limits["sum_wall_s"]:
            over.append("sum_wall_s")
        for name,wall,metric in host_metrics:
            if wall>limits["max_test_wall_s"]: over.append(f"{name}:wall")
            if metric["max_rss_kib"]>limits["max_rss_kib"]: over.append(f"{name}:rss")
            if metric["user_s"]+metric["system_s"]>limits["max_cpu_s"]:
                over.append(f"{name}:cpu")
            if metric["fs_out"]>limits["max_fs_out"]: over.append(f"{name}:fs_out")
        evidence["results"]["host-budget"] = {"exit": 0 if len(host_metrics)==len(checks) and not over else "budget",
                                                  "over": over, "measured": len(host_metrics)}
        app_log=output / "simulator-r06-app-budget.log"
        if app_log.exists():
            samples=app_metrics(app_log)
            lifecycle_writes=[int(value) for value in re.findall(
                r"R06_APP_IO lifecycle_write_bytes=([0-9]+)",app_log.read_text())]
            limits=BUDGETS["simulator_app"]
            fields={"step_p99_us": "max_step_p99_us", "step_max_us": "max_step_us",
                    "accept_max_us": "max_accept_us", "stop_max_us": "max_stop_us",
                    "release_max_us": "max_release_us",
                    "process_write_bytes": "max_process_write_bytes",
                    "cpu_us": "max_cpu_us", "peak_rss_kib": "max_peak_rss_kib"}
            app_over=[]
            if len(samples)!=3: app_over.append("sample_count")
            if len(lifecycle_writes)!=3 or any(lifecycle_writes):
                app_over.append("lifecycle_write_bytes")
            for sample in samples:
                if sample.get("steps",0)<limits["min_steps"]: app_over.append("steps")
                if sample.get("sources")!=limits["sources"]: app_over.append("sources")
                for field,limit in fields.items():
                    if field not in sample or sample[field]>limits[limit]:
                        app_over.append(field)
            evidence["results"]["app-budget"]={"exit":0 if not app_over else "budget",
                                                 "over":sorted(set(app_over)),"samples":samples,
                                                 "lifecycle_write_bytes":lifecycle_writes}
        else:
            evidence["results"]["app-budget"]={"exit":"missing metrics log"}
        syscall_set="clone,clone3,fork,vfork,openat,openat2,creat,write,writev,pwrite64,pwritev,pwritev2,rename,renameat,renameat2,unlink,unlinkat,truncate,ftruncate,fsync,fdatasync,execve"
        if args.chromium:
            executable = args.chromium.resolve()
            for name in ("test_chromium_crash.py", "test_bridge.py", "test_frame_flow.py"):
                evidence["results"][name] = run(
                    [sys.executable,str(ROOT / "tools/prototype-ui/browser" / name),
                     "--executable",str(executable)],output / f"{name}.log",90)
            browser_ui=output / "browser-ui"
            browser_ui.mkdir()
            browser_env=os.environ.copy()
            browser_env.update({"RADIO_BROWSER_EXECUTABLE":str(executable),
                                "RADIO_BROWSER_TEST_AUDIO_LEASE":"1",
                                "SDL_VIDEODRIVER":"dummy",
                                "SDL_RENDER_DRIVER":"software"})
            browser_command=[str(build / "radio4g-sim"),"--browser-test",str(browser_ui)]
            if args.strace:
                browser_command=[str(args.strace.resolve()),"-ff","-yy","-e",
                                 f"trace={syscall_set}","-o",
                                 str(output / "browser-writes.trace")] + browser_command
            browser_result=run(browser_command,output / "browser-ui-chromium.log",100,browser_env)
            if args.strace and browser_result["exit"]==0:
                measurement=audit(output / "browser-writes.trace","chrome-headless-shell",
                                  "/tmp/radio4g-browser-sim/")
                browser_result["writes"]=measurement
                if not within_budget(measurement,BUDGETS["child_service_writes"]["chrome-headless-shell"]):
                    browser_result["exit"]="write-budget"
            evidence["results"]["browser-ui-chromium"]=browser_result
            sd_command=next(test["command"] for test in json.loads(inventory.stdout)["tests"]
                            if test["name"]=="sd-audio-contract")
            cycle_command=sd_command+["--chromium",str(executable)]
            cycle_trace=output / "integrated-browser.trace"
            if args.strace:
                cycle_command=[str(args.strace.resolve()),"-ff","-yy","-e",
                               f"trace={syscall_set}","-o",str(cycle_trace)]+cycle_command
            cycle_result=run(cycle_command,output / "integrated-browser-cycle.log",150,browser_env)
            if args.strace and cycle_result["exit"]==0:
                chrome_measurement=audit(cycle_trace,"chrome-headless-shell","/chromium/")
                cycle_result["writes"]=chrome_measurement
                if not within_budget(chrome_measurement,
                                     BUDGETS["child_service_writes"]["chrome-headless-shell"]):
                    cycle_result["exit"]="write-budget"
            evidence["results"]["integrated-browser-cycle"]=cycle_result
        if args.strace:
            trace_tool=str(args.strace.resolve())
            for name,service,marker,command,timeout in (
                ("camera-writes","radio4g-camera","/gallery/",
                 [sys.executable,str(ROOT / "tools/prototype-ui/camera/offline-test.py"),
                  str(build / "radio4g-camera"),str(build / "camera-client-test")],120),
                ("microphone-writes","microphone-test","/radio-mic-",
                 [str(build / "microphone-test")],60),
                ("web-writes","web-linux-test","/tmp/radio4g-ca-",
                 [sys.executable,str(ROOT / "tools/prototype-ui/tests/web_stream_test.py"),
                  str(build / "web-decode-probe"),str(build / "web-linux-test")],150),
                ("sd-web-writes","sd-audio-test","/tmp/radio4g-ca-",
                 ["ctest","--test-dir",str(build),"-R","^sd-audio-contract$",
                  "--output-on-failure"],90),
                ("cd-web-writes","cd-audio-test","/tmp/radio4g-ca-",
                 ["ctest","--test-dir",str(build),"-R","^cd-audio-contract$",
                  "--output-on-failure"],60),
            ):
                prefix=output / (name + ".trace")
                trace_env=None
                if name=="web-writes":
                    trace_env=os.environ.copy()
                    trace_env["RADIO_R06_TRACE_WRITES"]="1"
                result=run([trace_tool,"-ff","-yy","-e",f"trace={syscall_set}",
                            "-o",str(prefix)] + command,output / (name + ".log"),timeout,trace_env)
                if result["exit"]==0:
                    try:
                        measurement=audit(prefix,service,marker)
                        result["writes"]=measurement
                        if name in ("web-writes","sd-web-writes","cd-web-writes"):
                            result["residual_files"]=[relative for relative in measurement["files"]
                                                      if Path(marker+relative).exists()]
                        if name=="sd-web-writes":
                            roots={re.match(r"/tmp/radio-r06-mic-[^/]+",path).group(0)
                                   for path in measurement["other_tmp_or_persist_writes"]
                                   if re.match(r"/tmp/radio-r06-mic-[^/]+",path)}
                            result["residual_files"] += [root for root in roots if Path(root).exists()]
                        if not within_budget(measurement,BUDGETS["child_service_writes"][service]):
                            result["exit"]="write-budget"
                        if result.get("residual_files"):
                            result["exit"]="residual-ca-files"
                    except (OSError,ValueError) as error:
                        result["exit"]=f"write-audit: {error}"
                evidence["results"][name]=result
                if name=="sd-web-writes" and result["exit"]==0:
                    camera_measurement=audit(prefix,"radio4g-camera","/gallery/")
                    camera_result={"exit":0,"writes":camera_measurement}
                    if not within_budget(camera_measurement,BUDGETS["integrated_camera_writes"]):
                        camera_result["exit"]="write-budget"
                    roots={re.match(r"/tmp/r06-audio-camera-[^/]+",path).group(0)
                           for path in camera_measurement["other_tmp_or_persist_mutations"]
                           if re.match(r"/tmp/r06-audio-camera-[^/]+",path)}
                    camera_result["residual_roots"]=[root for root in roots if Path(root).exists()]
                    if camera_result["residual_roots"]:
                        camera_result["exit"]="residual-camera-fixture"
                    evidence["results"]["sd-camera-writes"]=camera_result
    if args.qemu_dir:
        limits=BUDGETS["qemu_contract"]
        for name in ("coordinator-arm", "source-matrix-arm", "uart-arm",
                     "fm-scan-pty-arm", "dab-scan-arm", "dab-identity-arm"):
            wall_limit=limits["max_scan_wall_s"] if name=="fm-scan-pty-arm" else limits["max_test_wall_s"]
            metric_file=output / f"{name}.time"
            command=["/usr/bin/time", "-f", "user_s=%U system_s=%S max_rss_kib=%M fs_out=%O",
                     "-o", str(metric_file), "qemu-arm",str(args.qemu_dir.resolve() / name)]
            if name in ("dab-scan-arm", "dab-identity-arm"):
                # Diagnostic console/trace persistence is harness I/O, not the
                # application's storage budget. Keep all evidence, copying it
                # after measurement; identical to the reviewed R07 procedure.
                with tempfile.TemporaryDirectory(prefix="radio4g-r06-", dir="/dev/shm") as scratch:
                    scratch=Path(scratch)
                    trace_dir=scratch / "traces"
                    trace_dir.mkdir()
                    measured_env=dict(os.environ, RADIO_DAB_TRACE_DIR=str(trace_dir))
                    result=run(command,scratch / "console.log",wall_limit+5,measured_env)
                    shutil.copyfile(scratch / "console.log",output / f"{name}.log")
                    shutil.copytree(trace_dir,output / f"{name}-traces")
                    result["diagnostic_capture"]="tmpfs; console and traces copied after measurement"
            else:
                result=run(command,output / f"{name}.log",wall_limit+5)
            if result["exit"]==0 and metric_file.exists():
                metric=parse_resource(metric_file.read_text())
                result["resource"]=metric
                if (result["wall_s"]>wall_limit or
                    metric["max_rss_kib"]>limits["max_rss_kib"] or
                    metric["user_s"]+metric["system_s"]>(
                        limits["max_scan_cpu_s"] if name=="fm-scan-pty-arm" else limits["max_cpu_s"]) or
                    metric["fs_out"]>limits["max_fs_out"]):
                    result["exit"]="budget"
            evidence["results"][name]=result
    for label,left,right,component in (
        ("arm-repro",args.arm_a,args.arm_b,"radio4g-ui"),
        ("payload-repro",args.payload_a,args.payload_b,"payload.tar.gz"),
    ):
        if bool(left) != bool(right):
            evidence["results"][label] = {"exit": "one input missing"}
        elif left:
            paths = [path.resolve() / component for path in (left,right)]
            try:
                hashes = [hashlib.sha256(path.read_bytes()).hexdigest() for path in paths]
                evidence["results"][label] = {"exit": 0 if hashes[0] == hashes[1] else "different",
                                               "sha256": hashes}
            except OSError as error:
                evidence["results"][label] = {"exit": str(error)}
    (output / "report.json").write_text(json.dumps(evidence, indent=2) + "\n")
    failures = [name for name, result in evidence["results"].items() if result["exit"] != 0]
    print(f"R06 evidence: {output / 'report.json'}; failures: {failures}")
    return bool(failures)

if __name__ == "__main__":
    raise SystemExit(main())
