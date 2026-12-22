#!/usr/bin/env python3
"""Run a real audio adapter transition against a loopback MP3 stream."""
import http.server
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tests/integration"))
from web_stream_test import Handler


def main():
    with http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler) as server:
        thread = threading.Thread(target=server.serve_forever, daemon=True)
        thread.start()
        arguments = sys.argv[2:]
        camera_service = None
        if "--camera-service" in arguments:
            position = arguments.index("--camera-service")
            camera_service = arguments[position + 1]
            del arguments[position:position + 2]
        chromium = None
        if "--chromium" in arguments:
            position = arguments.index("--chromium")
            chromium = arguments[position + 1]
            del arguments[position:position + 2]
        try:
            url = f"http://127.0.0.1:{server.server_port}/live"
            if camera_service:
                with tempfile.TemporaryDirectory(prefix="r06-audio-camera-") as directory:
                    root = Path(directory)
                    state = root / "state"
                    state.mkdir()
                    helper = root / "hardware"
                    helper.write_text("""#!/bin/sh
set -eu
case "$1" in
capture)
  touch "$CAM_TEST_STATE/bind"
  python3 -c 'import os; from pathlib import Path; p=Path(os.environ["CAM_TEST_STATE"]); b=bytes([128,16,128,235])*153600; (p/"first.uyvy").write_bytes(b); (p/"last.uyvy").write_bytes(b)'
  ;;
finish) touch "$CAM_TEST_STATE/final" ;;
idle) : ;;
esac
""")
                    helper.chmod(0o700)
                    import os
                    env = dict(os.environ, CAM_TEST_SOCKET=str(root / "socket"),
                               CAM_TEST_STATE=str(state), CAM_TEST_ROOT=str(root / "gallery"),
                               CAM_TEST_HELPER=str(helper))
                    if chromium:
                        env["RADIO_BROWSER_EXECUTABLE"] = chromium
                        env["RADIO_BROWSER_RUNTIME"] = str(root / "chromium")
                    process = subprocess.Popen([camera_service, "--ram"], env=env)
                    try:
                        for _ in range(250):
                            if (root / "socket").exists():
                                break
                            if process.poll() is not None:
                                raise RuntimeError("camera service exited before socket")
                            time.sleep(0.02)
                        else:
                            raise TimeoutError("camera service socket")
                        subprocess.run([sys.argv[1], *arguments, url], env=env,
                                       check=True, timeout=90)
                    finally:
                        process.terminate()
                        process.wait(timeout=8)
            else:
                subprocess.run([sys.argv[1], *arguments, url], check=True, timeout=90)
        finally:
            server.shutdown()
            thread.join(timeout=5)


if __name__ == "__main__":
    main()
