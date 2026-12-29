"""One isolated measurement. URL enters via stdin, only metrics leave stdout."""
from collections import deque
import contextlib
import http.client
import ipaddress
import json
import os
import re
import resource
import select
import socket
import subprocess
import sys
import threading
import time
from urllib.parse import urljoin, urlsplit

from .stability import Simulation


@contextlib.contextmanager
def open_stream(url):
    for _ in range(4):
        if any(ord(c) < 33 or ord(c) == 127 for c in url):
            raise ValueError
        parsed = urlsplit(url)
        if (parsed.scheme not in ("http", "https") or not parsed.hostname or
                parsed.username is not None or "%" in parsed.hostname or parsed.port == 0 or "\\" in url or len(url) > 2048):
            raise ValueError
        secure = parsed.scheme == "https"
        port = parsed.port or (443 if secure else 80)
        if port not in (80, 443, 8000, 8080, 8443):
            raise ValueError
        # Pin the validated numeric address, retaining the original Host and TLS SNI.
        infos = socket.getaddrinfo(parsed.hostname, port, type=socket.SOCK_STREAM)
        addresses = [ipaddress.ip_address(row[4][0]) for row in infos]
        if not addresses or any(not a.is_global or a.is_multicast or a.is_reserved
                                or a.is_link_local or getattr(a, "ipv4_mapped", None)
                                for a in addresses):
            raise ValueError
        factory = http.client.HTTPSConnection if secure else http.client.HTTPConnection
        conn = factory(parsed.hostname, port, timeout=8)
        conn._create_connection = lambda _, *args: socket.create_connection(
            (str(addresses[0]), port), timeout=8)
        try:
            path = parsed.path or "/"
            if parsed.query:
                path += "?" + parsed.query
            conn.request("GET", path,
                         headers={"Connection": "close", "User-Agent": "Radio4G/1"})
            response = conn.getresponse()
            if response.status in (200, 206):
                with response:
                    yield response
                return
            if response.status not in (301, 302, 303, 307, 308) or not response.getheader("Location"):
                raise ValueError
            url = urljoin(url, response.getheader("Location"))
            response.close()
        finally:
            conn.close()
    raise ValueError


class Telemetry:
    """Sample cumulative network bytes independently of PCM playback progress."""

    def __init__(self):
        self.samples = deque([(0, 0)])
        self.next_update = 0

    def snapshot(self, sim, received, final=False):
        now = sim.normal.now
        if now - self.samples[-1][0] >= .05:
            self.samples.append((now, received))
        while len(self.samples) > 1 and self.samples[1][0] <= now - 3:
            self.samples.popleft()
        if now < self.next_update and not final:
            return None
        self.next_update = now + 1
        since, previous = self.samples[0]
        bitrate = round((received - previous) * 8 / (now - since) / 1000) if now > since else None
        normal = sim.normal
        phase = "playing" if normal.playing else "buffering" if normal.started is not None else "loading"
        return dict(phase=phase, reserve_ms=round(normal.reserve * 1000),
                    stress_ms=round(sim.stress.reserve * 1000), kbps=bitrate,
                    gaps=normal.gaps, start=normal.started)


def measure(response, duration, start, progress):
    sim = Simulation()
    info = {"bytes": 0, "codec": "", "error": False, "ended": False, "timeout": False}
    command = ["ffmpeg", "-nostdin", "-hide_banner", "-nostats", "-loglevel", "level+info",
               "-protocol_whitelist", "pipe", "-format_whitelist", "mp3,aac,mov,mpegts,ogg,flac,wav",
               "-probesize", "65536", "-analyzeduration", "1000000", "-max_probe_packets", "64", "-threads", "1",
               "-i", "pipe:0", "-map", "0:a:0", "-ar", "48000", "-ac", "2",
               "-flush_packets", "1", "-f", "s16le", "pipe:1"]

    def feed():
        try:
            while chunk := response.read1(8192):
                info["bytes"] += len(chunk)
                if info["bytes"] > (duration + 25) * 128000:
                    info["error"] = True
                    return
                decoder.stdin.write(chunk)
                decoder.stdin.flush()
            info["ended"] = True
        except TimeoutError:
            info["timeout"] = True
        except (OSError, ValueError, http.client.HTTPException):
            info["error"] = True
        finally:
            try:
                decoder.stdin.close()
            except OSError:
                pass

    def diagnostics():
        for line in decoder.stderr:
            if re.search(rb"\[(error|fatal|panic)\]", line):
                info["error"] = True
            if not info["codec"] and b"Stream #0:" in line and b"Audio: " in line:
                info["codec"] = line.split(b"Audio: ", 1)[1].split(b",")[0].decode("ascii", "ignore")

    decoder = subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                               stderr=subprocess.PIPE)
    threading.Thread(target=diagnostics, daemon=True).start()
    threading.Thread(target=feed, daemon=True).start()
    telemetry = Telemetry()
    try:
        while True:
            ready = select.select([decoder.stdout], [], [], .05)[0]
            block = os.read(decoder.stdout.fileno(), 8192) if ready else None
            now = time.monotonic() - start
            if info["timeout"] or (info["ended"] and sim.normal.started is not None):
                return {"grade": "unstable", "reason": "timeout" if info["timeout"] else "end"}
            if block == b"" or info["error"] or (block and len(block) % 4):
                return {"grade": "unknown"}
            if block and sim.normal.last is None:
                info["first"] = round(now, 3)
            sim.advance(now, len(block or b"") // 4)
            if sim.normal.timeout:
                return {"grade": "unstable", "reason": "timeout"}
            codec = info["codec"]
            if codec and not re.fullmatch(r"mp3(?:float)?|aac(?:_latm)? \((LC|HE-AAC|HE-AACv2)\)", codec):
                return {"grade": "unsupported" if codec.split()[0] in
                        ("vorbis", "opus", "flac", "ac3") else "unknown"}
            if sim.normal.gaps >= 2 and sim.normal.now - sim.normal.started > duration + 12:
                return {"grade": "unstable", "reason": "gaps"}
            played = int(sim.normal.played)
            live = telemetry.snapshot(sim, info["bytes"], final=played >= duration)
            if live is not None:
                progress({"progress": played, "live": live})
            if played >= duration:
                if not codec or info["error"] or not sim.normal.playing:
                    return {"grade": "unknown"}
                return dict(sim.result(), live=live, codec=codec, rate=48000, first=info["first"],
                            bitrate=round(info["bytes"] * 8 / now / 1000))
    finally:
        decoder.kill()
        decoder.wait()
        decoder.stdout.close()


def emit(data):
    print(json.dumps(data, allow_nan=False), flush=True)


if __name__ == "__main__":
    resource.setrlimit(resource.RLIMIT_AS, (768 << 20, 768 << 20))
    resource.setrlimit(resource.RLIMIT_CPU, (100, 105))
    try:
        url, duration = json.load(sys.stdin)
        start = time.monotonic()
        with open_stream(url) as response:
            if time.monotonic() - start > 18:
                result = {"grade": "unstable", "reason": "timeout"}
            else:
                result = measure(response, duration, start, emit)
    except (OSError, http.client.HTTPException):
        result = {"grade": "unknown", "reason": "network"}
    except Exception:
        result = {"grade": "unknown", "reason": "unavailable"}
    emit(result)
