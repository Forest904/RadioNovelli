#!/usr/bin/env python3
"""Bundle a gated app, its read-only runtime and local test media."""
import argparse
import hashlib
import json
import os
import runpy
from pathlib import Path
import subprocess
import tempfile
import zipfile

RUNTIME_SHA256 = "fdfc5576e3907255afba5b527909f56af0a7e49aae1445cea001f24849ea92fa"
APP = Path(__file__).resolve().parents[2] / "prototype-ui"
CSS_RUNTIME = "dfa64c76c92e55cbf0aee1927eec7234d9740578ec307bea73da9b9f0b3129a0"


def css_system(temp, binary, baseline):
    manifest = baseline / "release-manifest.json"
    if digest(manifest) != "89e638c6dccadfa87cbe0d108402fc43d85c3eb4121e09e1b5fcfdf6f380ce4c":
        raise ValueError("unexpected predecessor manifest")
    predecessor = json.loads(manifest.read_text())
    release = json.loads(manifest.read_text())
    files = {"app/radio4g-ui": binary}
    for name, checksum in release["system"].items():
        path = baseline / "system" / name
        if digest(path) != checksum:
            raise ValueError("unexpected predecessor " + name)
        files["boot/" + name] = path
    unpack = runpy.run_path(str(APP / "package-persistent.py"))["entries"]
    pack = runpy.run_path(str(APP / "microphone/package.py"))["archive"]
    init = "boot/initramfs.cpio.gz"
    entries = unpack(files[init])
    old = release["id"]
    slot = "p4-" + hashlib.sha256((old + digest(binary) + CSS_RUNTIME).encode()).hexdigest()[:16]
    boot = entries["usr/bin/radio4g-boot"][1]
    if boot.count(old.encode()) != 2:
        raise ValueError("unexpected boot slot references")
    for name, data in {"usr/bin/radio4g-boot": boot.replace(old.encode(), slot.encode()),
                       "etc/radio4g-browser.sha256": (CSS_RUNTIME + "\n").encode(),
                       "usr/bin/radio4g-ui": binary.read_bytes()}.items():
        mode, _, major, minor = entries[name]
        entries[name] = (mode, data, major, minor)
    files[init] = temp / "initramfs.cpio.gz"
    files[init].write_bytes(pack(entries))
    if unpack(files[init]) != entries:
        raise ValueError("candidate initramfs roundtrip failed")
    release.update(id=slot, predecessor=old)
    release["system"]["initramfs.cpio.gz"] = digest(files[init])
    store = runpy.run_path(str(APP / "persistent/releases/manager.py"))["Store"]
    store.compatible(predecessor, release)
    return files, release


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def verify_css(player, image):
    qemu = ["qemu-arm", "-L", str(player), "-E", "LD_DEBUG=libs", "-E", "DVDCSS_CACHE=off"]
    probe = [player / "usr/bin/python3", "-I", "-B", APP / "platform/dvd_title.py", image]
    movie = [player / "usr/bin/mpv", "--no-config", "--vo=null", "--ao=null",
             "--demuxer=lavf", "--demuxer-lavf-format=dvdvideo", "--demuxer-lavf-o=title=2", image]
    for command, expected in ((probe, 102), (movie, 0)):
        result = subprocess.run(qemu + command, capture_output=True, timeout=60)
        if result.returncode != expected or not any(
                b"calling init:" in line and b"/libdvdcss.so.2" in line
                for line in result.stderr.splitlines()):
            raise ValueError(f"CSS load failed in {command[0]} (status {result.returncode})")
    soname = player / "usr/lib/arm-linux-gnueabihf/libdvdcss.so.2"
    hidden = soname.with_suffix(".missing")
    soname.rename(hidden)
    try:
        if subprocess.run(qemu + probe, capture_output=True, timeout=30).returncode != 200:
            raise ValueError("DVD probe failed to report the missing CSS runtime")
    finally:
        hidden.rename(soname)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("gate", type=Path)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("author_root", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--css", action="store_true", help="build the development system with DVD CSS")
    parser.add_argument("--baseline", type=Path, help="override the LTE predecessor delivery for --css")
    args = parser.parse_args()
    if args.baseline and not args.css:
        parser.error("--baseline requires --css")
    gate, runtime, output = (p.resolve() for p in (args.gate, args.runtime, args.output))
    work = Path(os.environ["RADIONOVELLI_BUILD_ROOT"]).resolve()
    if work not in output.parents or output.exists():
        parser.error("select a new archive under RADIONOVELLI_BUILD_ROOT")
    if digest(runtime) != (CSS_RUNTIME if args.css else RUNTIME_SHA256):
        parser.error("different ARM player runtime")
    report = json.loads((gate / "report.json").read_text())
    binary = gate / "arm-a/radio4g-ui"
    checksum = digest(binary)
    if (report["status"] != "PASS" or report["failures"] or
            checksum != report["hashes"].get("arm-a/radio4g-ui") or
            checksum != report["hashes"].get("arm-b/radio4g-ui") or
            checksum != digest(gate / "arm-b/radio4g-ui")):
        parser.error("mismatched R07 gate or ARM builds")
    if not args.css:
        manifest = json.loads((gate / "app-update/manifest.json").read_text())
        app_archive = gate / "app-update.tar.gz"
        archive_checksum = (gate / "app-update.sha256").read_text().split()[0]
        if (archive_checksum != digest(app_archive) or
                manifest["gate_report_sha256"] != digest(gate / "report.json") or
                manifest["app_sha256"] != checksum):
            parser.error("mismatched app-only candidate")
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        temp = Path(tmp)
        subprocess.run(["unsquashfs", "-no-progress", "-processors", "4", "-d",
                        temp / "runtime", runtime, "opt/player"], check=True)
        player = temp / "runtime/opt/player"
        tests = runpy.run_path(str(APP / "tests/local_video_runtime.py"))
        clip = temp / "test-microSD.mp4"
        subprocess.run(["ffmpeg", "-nostdin", "-loglevel", "error", "-f", "lavfi", "-i",
                        "testsrc2=size=320x240:rate=15", "-f", "lavfi", "-i",
                        "sine=frequency=440:sample_rate=48000", "-t", "18", "-c:v", "libx264",
                        "-profile:v", "baseline", "-pix_fmt", "yuv420p", "-c:a", "aac",
                        "-movflags", "+faststart", clip], check=True)
        tests["playback"](player, clip, True, audio=True, controls=True)
        tests["dvd_test"](player, temp, args.author_root.resolve())
        if args.css:
            verify_css(player, temp / "film.iso")
        controls = temp / "controlli-video.png"
        tests["fullscreen_test"](player, clip, controls)
        notes = temp / "LEGGIMI.txt"
        notes.write_text(
            "Radio4G - candidato offline per collaudo video locale\n\n"
            "app-update.tar.gz contiene l'aggiornamento app-only verificato dal gate R07.\n"
            "Leggere il manifesto interno per identità e baseline attesa.\n"
            "Il player richiede browser/runtime.squashfs montato RO in /opt/radio4g-browser.\n"
            "Verificare il runtime attivo prima di valutare l'aggiornamento.\n"
            "L'aggiornamento app-only non installa il runtime.\n\n"
            "Test microSD: scegliere test-microSD.mp4; verificare audio, immagine, pausa,\n"
            "seek, Stop e ritorno all'elenco. Test ottico: film.iso è un DVD-Video PAL\n"
            "non protetto, con due titoli da 1 e 3 secondi. Il secondo è il film atteso.\n"
            "Verificare anche con un film lungo, un CD con CD-TEXT e un CD senza titoli.\n"
            "Le prove sul display, sul drive e sugli speaker della radio sono aperte.\n",
            encoding="utf-8")
        files = {"browser/runtime.squashfs": runtime,
                 "prove/test-microSD.mp4": clip, "prove/film.iso": temp / "film.iso",
                 "report-r07.json": gate / "report.json", "prove/controlli-video.png": controls,
                 "LEGGIMI.txt": notes}
        if args.css:
            baseline = args.baseline or APP.parents[1] / "firmware/ui-prototype/lte-20261123-final/persistent-system/delivery"
            components, release = css_system(temp, binary, baseline.resolve())
            components["browser/runtime.squashfs"] = runtime
            release["components"] = {name: {"bytes": path.stat().st_size, "sha256": digest(path)}
                                     for name, path in components.items()}
            store = runpy.run_path(str(APP / "persistent/releases/manager.py"))["Store"]
            store.validate_manifest(None, release, release)
            files.update(components)
            files["release-manifest.json"] = temp / "release-manifest.json"
            files["release-manifest.json"].write_text(json.dumps(release, indent=2) + "\n")
            notes.write_text(
                f"Radio4G - DVD CSS - candidato di sviluppo {release['id']}\n"
                f"Predecessore {release['predecessor']}. Componenti e identita' in release-manifest.json.\n"
                "Il boot verifica il runtime in sola lettura. Cache delle chiavi disabilitata.\n"
                "Prove incluse: video microSD e DVD-Video sintetico PAL con due titoli.\n"
                "Per il collaudo fisico: CD con e senza CD-TEXT, DVD-Video con e senza CSS, "
                "pausa, seek, Stop, espulsione durante l'apertura e reinserimento.\n",
                encoding="utf-8")
        else:
            files["app-update.tar.gz"] = app_archive
        expected = {name: digest(path) for name, path in files.items()}
        archive = temp / "candidate.zip"
        with zipfile.ZipFile(archive, "x", compression=zipfile.ZIP_STORED) as bundle:
            for name, path in files.items():
                bundle.write(path, name)
            bundle.writestr("SHA256SUMS", "".join(f"{h}  {n}\n" for n, h in expected.items()))
        with zipfile.ZipFile(archive) as bundle:
            for name, checksum in expected.items():
                with bundle.open(name) as stream:
                    if hashlib.file_digest(stream, "sha256").hexdigest() != checksum:
                        raise ValueError("archive verification failed for " + name)
        os.link(archive, output)
    print(f"{digest(output)}  {output}")


if __name__ == "__main__":
    main()
