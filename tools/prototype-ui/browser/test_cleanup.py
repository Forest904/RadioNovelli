"""Privileged PC-only supervisor crash and renderer sandbox evidence."""
import argparse
import os
from pathlib import Path
import select
import signal
import struct
import subprocess
import time

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--launcher', required=True)
args = parser.parse_args()
group = Path('/sys/fs/cgroup/radio4g-browser')


def members():
    try:
        return {int(value) for value in (group / 'cgroup.procs').read_text().split()}
    except FileNotFoundError:
        return set()


for iteration in range(2):
    worker = subprocess.Popen([args.launcher], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    try:
        pending = bytearray()
        deadline = time.monotonic() + 20
        rendered = False
        while time.monotonic() < deadline and not rendered:
            if select.select([worker.stdout], [], [], .1)[0]:
                chunk = os.read(worker.stdout.fileno(), 65536)
                assert chunk, 'Supervisor exited before first frame'
                pending.extend(chunk)
                while len(pending) >= 5:
                    size = struct.unpack('<I', pending[1:5])[0]
                    assert 0 < size <= 4 * 1024 * 1024
                    if len(pending) < size + 5:
                        break
                    rendered |= pending[0] == ord('F')
                    del pending[:size + 5]
        assert rendered, 'No rendered frame'
        active = members()
        assert active and worker.pid not in active
        renderer_count = 0
        for pid in active:
            proc = Path('/proc') / str(pid)
            try:
                command = (proc / 'cmdline').read_bytes()
                if b'--type=renderer' not in command:
                    continue
                values = dict(line.split(':', 1) for line in (proc / 'status').read_text().splitlines() if ':' in line)
                assert values['Seccomp'].strip() == '2', values
                assert values['NoNewPrivs'].strip() == '1', values
                assert values['Uid'].split()[0] == '490', values
                assert (proc / 'ns/user').readlink() != Path('/proc/self/ns/user').readlink()
                renderer_count += 1
            except (FileNotFoundError, ProcessLookupError):
                continue
        assert renderer_count > 0, 'No sandboxed renderer inspected'
        assert (group / 'memory.max').read_text().strip() == ('1073741824' if os.environ.get('RADIO_BROWSER_MEMORY_MIB') == '1024' else '805306368')
        assert (group / 'pids.max').read_text().strip() == '256'
        worker.send_signal(signal.SIGKILL)
        worker.wait(timeout=5)
        deadline = time.monotonic() + 5
        while members() and time.monotonic() < deadline:
            time.sleep(.05)
        assert not members(), 'Orphan browser processes after supervisor SIGKILL'
    finally:
        if worker.poll() is None:
            worker.kill()
            worker.wait()
        worker.stdin.close()
        worker.stdout.close()
print('PASS: two supervisor SIGKILL/reopens, empty cgroup, renderer seccomp/userns, uid490 and resource limits')
