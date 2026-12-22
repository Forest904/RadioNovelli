"""Loopback only: real MP3 decode, Web worker, EQ transitions and short writes."""
import http.server
import subprocess
import sys
import threading


class Station(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        self.send_response(200)
        self.send_header("Content-Type", "audio/mpeg")
        self.end_headers()
        try:
            self.wfile.write(audio)
        except (BrokenPipeError, ConnectionResetError):
            pass


if __name__ == "__main__":
    ffmpeg, worker = sys.argv[1:]
    audio = subprocess.check_output([
        ffmpeg, "-loglevel", "error", "-f", "lavfi", "-i",
        "sine=frequency=80:sample_rate=48000:duration=14", "-ac", "2",
        "-c:a", "libmp3lame", "-b:a", "192k", "-f", "mp3", "pipe:1"
    ], timeout=10)
    with http.server.ThreadingHTTPServer(("127.0.0.1", 0), Station) as server:
        thread = threading.Thread(target=server.serve_forever)
        thread.start()
        try:
            subprocess.run([worker, f"http://127.0.0.1:{server.server_port}/eq.mp3", "eq"],
                           timeout=20, check=True)
        finally:
            server.shutdown()
            thread.join()
