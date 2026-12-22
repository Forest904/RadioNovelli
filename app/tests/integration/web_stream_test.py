#!/usr/bin/env python3
"""Local HTTP + real MP3 decoder + real worker; only hardware sink is simulated."""
import http.server
import struct
import subprocess
import sys
import threading
import time

# MPEG1 Layer III, 128 kbps, 44.1 kHz, stereo. Zero side/main data = silence.
FRAME = bytes.fromhex("fffb9000") + bytes(413)
class Handler(http.server.BaseHTTPRequestHandler):
    def log_message(self, *_):
        pass
    def do_GET(self):
        try:
            if self.path == "/hang":
                time.sleep(12)
                return
            if self.path == "/404":
                self.send_error(404)
                return
            if self.path == "/redirect":
                self.send_response(302)
                self.send_header("Location", "/finite")
                self.end_headers()
                return
            if self.path == "/slow-start":
                time.sleep(9)
            self.send_response(200)
            self.send_header("Content-Type", "audio/mpeg")
            if self.path == "/metadata":
                self.send_header("icy-metaint", "16000")
            if self.path == "/chunked":
                self.send_header("Transfer-Encoding", "chunked")
            self.end_headers()
            if self.path == "/html":
                self.wfile.write(b"<html>not audio</html>" * 1000)
                return
            if self.path == "/chunked":
                data = FRAME * 100
                for i in range(0, len(data), 97):
                    part = data[i:i+97]
                    self.wfile.write(f"{len(part):x}\r\n".encode() + part + b"\r\n")
                self.wfile.write(b"0\r\n\r\n")
                return
            if self.path == "/finite":
                self.wfile.write(FRAME * 100)
                return
            if self.path == "/slow-start":
                for _ in range(12):
                    self.wfile.write(FRAME * 100)
                    self.wfile.flush()
                    time.sleep(2.4)
                return
            if self.path == "/mono48":
                self.wfile.write((bytes.fromhex("fffb94c0") + bytes(380)) * 100)
                return
            if self.path == "/unsupported32":
                self.wfile.write((bytes.fromhex("fffb9800") + bytes(572)) * 100)
                return
            self.wfile.write(FRAME * (65 if self.path == "/loss" else 25))
            self.wfile.flush()
            if self.path in ("/loss", "/buffer"):
                time.sleep(12)
                return
            for _ in range(600):
                self.wfile.write(FRAME * 5)
                self.wfile.flush()
                time.sleep(0.05)
        except (BrokenPipeError, ConnectionResetError):
            pass

def packets(data, expected_rate=48000):
    frames = 0
    connected = False
    while data:
        assert len(data) >= 16
        magic, kind, rate, count = struct.unpack("=4I", data[:16])
        assert magic == 0x55313550
        data = data[16:]
        if kind == 1:
            assert not connected and not count
            connected = True
        elif kind == 3:
            assert not count
        else:
            assert kind == 2 and connected and rate == expected_rate and 0 < count <= 1152
            assert len(data) >= count * 4
            frames += count
            data = data[count*4:]
    return frames

if __name__ == "__main__":
    # ptrace slows the decoder, not the application's own deadlines.
    import os
    traced = os.environ.get("RADIO_R06_TRACE_WRITES") == "1"
    decode_timeout = 15 if traced else 5
    worker_timeout = 35 if traced else 18
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    base = f"http://127.0.0.1:{server.server_port}"
    decoder, worker = sys.argv[1:]
    for path in ("/finite", "/redirect", "/chunked"):
        p = subprocess.run([decoder, base+path], capture_output=True, timeout=decode_timeout)
        assert p.returncode == 1 and packets(p.stdout) > 44100, (path, p.stderr)
    for path in ("/404", "/html"):
        p = subprocess.run([decoder, base+path], capture_output=True, timeout=decode_timeout)
        assert p.returncode == 1 and packets(p.stdout) == 0, (path, p.stderr)
    p = subprocess.run([decoder, base+"/mono48"], capture_output=True, timeout=decode_timeout)
    assert p.returncode == 1 and packets(p.stdout, 48000) > 48000, p.stderr
    p = subprocess.run([decoder, base+"/unsupported32"], capture_output=True, timeout=decode_timeout)
    assert p.returncode == 1 and packets(p.stdout) > 48000, p.stderr
    for path, mode in (("/hang", "stop-connect"), ("/slow-start", "slow-play"), ("/buffer", "stop-buffer"),
                       ("/404", "error"),
                       ("/loss", "network-loss"), ("/live", "pcm-error"),
                       ("/live", "cleanup-error"),
                       ("/live", "bt-before"), ("/live", "bt-ramp"),
                       ("/live", "bt-switch"),
                       ("/live", "bt-loss"), ("/live", "bt-open-error")):
        p = subprocess.run([worker, base+path, mode], capture_output=True, timeout=max(worker_timeout,25) if mode=="slow-play" else worker_timeout)
        assert p.returncode == 0, (path, mode, p.stdout, p.stderr)
        print(mode, "OK")
    server.shutdown()
