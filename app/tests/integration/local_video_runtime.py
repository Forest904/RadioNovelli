"""Exercise the packaged ARM mpv without a display, drive, or network."""
import argparse
import json
import os
import time
from pathlib import Path
import socket
import sys
import subprocess
import tempfile

APP = Path(__file__).resolve().parents[2]


def fixture(output, *options):
    subprocess.run(["ffmpeg", "-nostdin", "-loglevel", "error", *options,
                    "-t", "2", str(output)], check=True)


def playback(runtime, media, script, expected, audio=False, controls=False):
    with (
        media.open("rb") as source,
        tempfile.TemporaryFile() as pcm,
        tempfile.TemporaryFile() as log,
        tempfile.NamedTemporaryFile(mode="w") as config,
    ):
        config.write((APP / "components/browser/asound.conf").read_text().replace("/run/audio.pcm", f"/proc/self/fd/{pcm.fileno()}"))
        config.flush()
        parent, child = socket.socketpair()
        with parent, child:
            cmd = ["qemu-arm", "-L", str(runtime), str(runtime / "usr/bin/mpv"),
                   "--no-config", "--quiet", "--msg-level=all=no,transport=info",
                   "--no-ytdl", "--autoload-files=no",
                   "--load-scripts=no", "--no-osc", "--vo=null", "--audio-device=alsa/radio",
                   "--audio-format=s16", "--audio-samplerate=48000", "--audio-channels=stereo",
                   "--alsa-buffer-time=10000", "--audio-fallback-to-null=no",
                   f"--script={script}",
                   f"--input-ipc-client=fd://{child.fileno()}"]
            if controls:
                cmd.append("--pause")
            cmd += ["--", f"fd://{source.fileno()}"]
            proc = subprocess.Popen(cmd, stdout=log, stderr=subprocess.STDOUT,
                                    env=dict(os.environ, ALSA_CONFIG_PATH=config.name),
                                    pass_fds=(source.fileno(), pcm.fileno(), child.fileno()))
            try:
                child.close()
                if controls:
                    parent.settimeout(20)
                    with parent.makefile("r") as events:
                        for line in events:
                            if json.loads(line).get("event") == "file-loaded":
                                break
                        else:
                            raise AssertionError("Missing file-loaded")
                        for command in (["script-message", "controls", "on"], ["seek", 0.5, "absolute"],
                                        ["set_property", "pause", False]):
                            parent.sendall((json.dumps({"command": command}) + "\n").encode())
                        for line in events:
                            if json.loads(line).get("event") == "playback-restart":
                                break
                        else:
                            raise AssertionError("Missing playback-restart")
                code = proc.wait(timeout=25)
                assert (code == 0) == expected, (media.name, code)
                log.seek(0)
                diagnostics = log.read()
                if expected:
                    assert b"LOCAL_VIDEO_STREAM format=" in diagnostics, diagnostics
                if media.name == "hevc.mkv":
                    assert b"codec=hevc size=1920x1040" in diagnostics, diagnostics
                if media.name == "broken.mkv":
                    assert b"LOCAL_VIDEO_END reason=error" in diagnostics, diagnostics
                if audio:
                    pcm.seek(0)
                    samples = pcm.read()
                    assert len(samples) >= 48000 * 4 and len(samples) % 4 == 0 and any(samples)
            finally:
                if proc.poll() is None:
                    proc.kill()
                proc.wait()


def dvd_test(runtime, root, author_root):
    env = dict(os.environ, VIDEO_FORMAT="PAL")
    programs = author_root / "usr/bin"
    env["LD_LIBRARY_PATH"] = str(author_root / "usr/lib/x86_64-linux-gnu")
    for number, duration in enumerate((1, 3), start=1):
        vob = root / f"title{number}.mpg"
        subprocess.run(["ffmpeg", "-nostdin", "-loglevel", "error", "-f", "lavfi", "-i",
                        "testsrc2=size=720x576:rate=25", "-f", "lavfi", "-i",
                        f"sine=frequency={number * 400}", "-t", str(duration),
                        "-target", "pal-dvd", str(vob)], check=True)
    xml = root / "dvd.xml"
    xml.write_text('<dvdauthor format="pal" dest="disc"><vmgm/><titleset><titles>'
                   '<pgc><vob file="title1.mpg"/></pgc><pgc><vob file="title2.mpg"/></pgc>'
                   '</titles></titleset></dvdauthor>')
    subprocess.run([programs / "dvdauthor", "-x", xml], cwd=root, env=env, check=True)
    image = root / "film.iso"
    subprocess.run([programs / "genisoimage", "-quiet", "-dvd-video", "-o", image, "disc"],
                   cwd=root, env=env, check=True)
    qemu = ["qemu-arm", "-L", str(runtime)]
    result = subprocess.run(qemu + [runtime / "usr/bin/python3", "-I", "-B",
                            APP / "src/platform/dvd_title.py", image], timeout=30)
    assert result.returncode == 102, result.returncode
    pcm = root / "film.pcm"
    subprocess.run(qemu + [runtime / "usr/bin/mpv", "--no-config", "--no-ytdl",
                   "--vo=null", "--ao=pcm", f"--ao-pcm-file={pcm}", "--ao-pcm-waveheader=no",
                   "--audio-format=s16", "--audio-samplerate=48000", "--audio-channels=stereo",
                   "--demuxer=lavf", "--demuxer-lavf-format=dvdvideo",
                   f"--demuxer-lavf-o=title={result.returncode - 100}", image], check=True, timeout=60)
    seconds = pcm.stat().st_size / (48000 * 4)
    assert 2.5 < seconds < 3.5, seconds
    print("DVD_VIDEO_PASS longest title 2 of 2, MPEG-2 and decoded film duration")


def fullscreen_test(player, clip, output, script):
    parent, child = socket.socketpair()
    with parent, child:
        args = ["qemu-arm", "-L", player, player / "usr/bin/mpv", "--no-config",
                "--no-osc", "--pause", "--fullscreen", "--vo=sdl", "--sdl-sw",
                "--ao=null", "--no-terminal", f"--script={script}",
                f"--input-ipc-client=fd://{child.fileno()}", clip]
        proc = subprocess.Popen(args, pass_fds=(child.fileno(),), env=dict(
            os.environ, SDL_VIDEODRIVER="dummy", SDL_RENDER_DRIVER="software"))
        try:
            child.close()
            parent.settimeout(15)
            with parent.makefile("r") as events:
                def command(*values):
                    parent.sendall((json.dumps({"command": values, "request_id": 1}) + "\n").encode())
                    for line in events:
                        msg = json.loads(line)
                        if msg.get("request_id") == 1:
                            if msg["error"] != "success":
                                raise ValueError(f"{values}: {msg}")
                            return msg.get("data")
                    raise EOFError("player exited during control test")

                for line in events:
                    if json.loads(line).get("event") == "file-loaded":
                        break
                if command("get_property", "fullscreen") is not True:
                    raise ValueError("player did not enter fullscreen")
                command("script-message", "seek-percent", "50")
                deadline = time.monotonic() + 5
                while time.monotonic() < deadline:
                    position = command("get_property", "percent-pos")
                    if position is not None and 43 <= position <= 57:
                        break
                    time.sleep(0.1)
                else:
                    raise ValueError("absolute seek did not reach the middle of the film")
                if not command("get_property", "pause"):
                    raise ValueError("seek unexpectedly resumed playback")
                command("script-message", "controls", "on")
                time.sleep(0.6)
                command("screenshot-to-file", str(output), "window")
                command("script-message", "controls", "off")
                time.sleep(0.6)
                hidden = output.with_name("controls-hidden.png")
                command("screenshot-to-file", str(hidden), "window")
                if output.read_bytes() == hidden.read_bytes():
                    raise ValueError("control visibility did not change the paused frame")
                command("quit")
                if proc.wait(timeout=5):
                    raise ValueError("player cleanup failed")
        finally:
            if proc.poll() is None:
                proc.kill()
            proc.wait()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path, help="extracted opt/player directory")
    parser.add_argument("--author-root", type=Path, help="extracted Ubuntu DVD authoring tools")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        script = root / "transport.lua"
        header = root / "assets.h"
        subprocess.run([sys.executable, APP / "cmake/embed-local-video.py", header], check=True)
        controls = header.read_text().split("static const char video_controls[] =\n")[1].split("\n;")[0]
        script.write_text("".join(json.loads(line) for line in controls.splitlines()))
        image = ["-f", "lavfi", "-i", "testsrc2=size=160x120:rate=10"]
        sound = ["-f", "lavfi", "-i", "sine=frequency=440"]
        fixture(root / "clip.mp4", *image, *sound, "-c:v", "libx264", "-c:a", "aac")
        fixture(root / "clip.mkv", "-i", str(root / "clip.mp4"), "-c", "copy")
        fixture(root / "hevc.mkv", "-f", "lavfi", "-i", "testsrc2=size=1920x1040:rate=24000/1001",
                *sound, "-c:v", "libx265", "-preset", "ultrafast", "-x265-params",
                "pools=2:frame-threads=1:log-level=error", "-c:a", "aac")
        fixture(root / "silent.mpg", *image, "-c:v", "mpeg2video", "-r", "25")
        fixture(root / "audio.mp4", *sound, "-c:a", "aac")
        (root / "broken.mkv").write_bytes(b"broken")
        playback(args.runtime, root / "clip.mp4", script, True, audio=True, controls=True)
        playback(args.runtime, root / "clip.mkv", script, True, audio=True)
        playback(args.runtime, root / "hevc.mkv", script, True, audio=True)
        playback(args.runtime, root / "silent.mpg", script, True)
        playback(args.runtime, root / "audio.mp4", script, False)
        playback(args.runtime, root / "broken.mkv", script, False)
        fullscreen_test(args.runtime, root / "clip.mp4", root / "controls.png", script)
        if args.author_root:
            dvd_test(args.runtime, root, args.author_root)
    print("ARM_MPV_PASS H.264/AAC MP4 and MKV, HEVC/AAC MKV, MPEG-2, IPC, PCM and diagnostics")


if __name__ == "__main__":
    main()
