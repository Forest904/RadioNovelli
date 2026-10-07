"""PTY protocol tests: no hardware access. Run under Linux/WSL."""
import argparse
import os
from pathlib import Path
import pty
import select
import signal
import subprocess
import tempfile
import time

def run(binary, case):
    master, slave = pty.openpty()
    catalog_dir = tempfile.TemporaryDirectory()
    catalog_path = Path(catalog_dir.name) / 'dab-catalog.tsv'
    env = dict(os.environ, DAB_PREFLIGHT_OK='1', DAB_TEST_UART=os.ttyname(slave),
               DAB_CATALOG_PATH=str(catalog_path))
    args = (['--inspect'] if case == 'inspect' else
            ['--catalog'] if case == 'catalog' else
            ['--play-stored', '5'] if case == 'stored' else
            ['--scan', '16', '18', '--accept-db-rebuild'])
    process = subprocess.Popen([str(binary), *args], env=env, stdout=subprocess.PIPE,
                               stderr=subprocess.STDOUT)
    buffer = bytearray()
    commands = []
    statuses = iter(([1, 4, 5, 0] if case == 'positive' else [1, 4, 5, 3])
                    if case != 'early-stop' else [3] * 10)
    scan = False
    playing = False
    played_index = 0
    signalled = False
    deadline = time.monotonic() + 12
    try:
        while process.poll() is None and time.monotonic() < deadline:
            if not select.select([master], [], [], .05)[0]:
                continue
            buffer.extend(os.read(master, 4096))
            while len(buffer) >= 7:
                length = int.from_bytes(buffer[4:6], 'big')
                if len(buffer) < length + 7:
                    break
                frame = bytes(buffer[:length+7]); del buffer[:length+7]
                assert frame[0] == 0xfe and frame[-1] == 0xfd, frame
                typ, msg, serial = frame[1:4]
                payload = frame[6:-1]
                commands.append((typ, msg, payload))
                assert (typ, msg, payload) != (0, 1, b'\x01'), 'ClearDB forbidden'
                rt, rm, data = typ, msg, b''
                if typ == 0 and msg in (0, 1):
                    assert payload == (b'\x00' if msg == 1 else b'')
                    rt, rm = 0, 1
                elif typ == 0 and msg == 2:
                    data = b'\x00\x00\x08\x0a'
                elif typ == 1 and msg in (0, 2, 4, 0x20, 0x22):
                    rt, rm = 0, 1
                    if msg == 4:
                        assert payload == b'\x10\x12'
                        scan = True
                    if msg == 0:
                        played_index = int.from_bytes(payload[1:],'big')
                        assert payload[0] == 0 and (case == 'catalog' or played_index == 0)
                        playing = True
                    if msg == 2:
                        playing = False
                elif msg == 0x13:
                    total = (3 if case in ('stored','catalog') else 75) if not scan else (2 if case == 'positive' else 0)
                    data = total.to_bytes(4, 'big')
                elif msg == 0x10:
                    if case == 'timeout':
                        continue
                    if case == 'signal' and not signalled:
                        process.send_signal(signal.SIGTERM); signalled = True
                    status = 0 if playing else next(statuses, 255)
                    data = bytes([status, 0, 0])  # Captured T4B status is three bytes.
                elif msg == 0x12:
                    data = (played_index if playing else 17).to_bytes(4, 'big')
                elif msg == 0x2d:
                    assert len(payload) == 4
                    data = f'Radio {int.from_bytes(payload,"big")}'.encode('utf-16-be')
                elif msg == 0x41:
                    assert len(payload) == 5
                    data = 'Mux Roma'.encode('utf-16-be')
                elif msg == 0x46:
                    data = b'\x12'
                elif msg == 0x49:
                    assert len(payload) == 4
                    data = b'\x01\x00\x00\x00\x02\x03\x04'
                elif msg in (0x14, 0x11):
                    data = b'\x00'
                elif msg == 0x15:
                    data = b'\x55\x00\x00'
                else:
                    raise AssertionError((typ, msg, payload))
                def encode(t, m, s, value):
                    return bytes([0xfe,t,m,s]) + len(value).to_bytes(2,'big') + value + b'\xfd'
                # Same serial/wrong family, then wrong serial, then fragmented valid reply.
                noise = encode(7, rm, serial, data) + encode(rt, rm, (serial+100)%256, data)
                reply = encode(rt, rm, serial, data)
                os.write(master, noise + reply[:3])
                time.sleep(.002)
                os.write(master, reply[3:])
        if process.poll() is None:
            raise AssertionError(f'{case}: exceeded test deadline')
        output = process.communicate(timeout=2)[0].decode()
        expected = {'inspect': 0, 'stored': 0, 'catalog': 0, 'zero': 10, 'positive': 0, 'early-stop': 1,
                    'timeout': 1, 'signal': 130}[case]
        assert process.returncode == expected, (case, process.returncode, output)
        assert f'INVENTORY stored_total={3 if case in ("stored","catalog") else 75} fresh=0' in output, output
        if case == 'inspect':
            assert not any(t == 1 and m in (0,4) for t,m,p in commands)
        if case == 'positive':
            assert 'dab_playing=1 audio_verified=0' in output
        if case == 'stored':
            assert 'PLAY source=stored_database fresh=0' in output
            assert not any(t == 1 and m == 4 for t,m,p in commands)
        if case == 'catalog':
            assert catalog_path.read_text() == ''.join(f'{i}\tRadio {i}\tMux Roma\t206352\n' for i in range(3))
            assert not any(t == 1 and m == 4 for t,m,p in commands)
        if case == 'zero':
            assert 'fresh_dab_total=0' in output and not playing
        if case in ('early-stop', 'timeout', 'signal'):
            assert 'fresh_dab_total=' not in output
        print(f'PASS {case}: exit={process.returncode} frames={len(commands)}')
    finally:
        if process.poll() is None:
            process.kill(); process.wait()
        os.close(master); os.close(slave)
        catalog_dir.cleanup()

if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('binary', type=Path)
    args = parser.parse_args()
    for case in ('inspect', 'zero', 'positive', 'stored', 'catalog', 'early-stop', 'timeout', 'signal'):
        run(args.binary.resolve(), case)
    for args_invalid in ([], ['--scan','0','40'], ['--scan','40','0','--accept-db-rebuild'],
                         ['--scan','x','40','--accept-db-rebuild']):
        assert subprocess.run([str(args.binary.resolve()), *args_invalid],
                              stdout=subprocess.DEVNULL).returncode == 2
    print('PASS invalid arguments: no UART access')
