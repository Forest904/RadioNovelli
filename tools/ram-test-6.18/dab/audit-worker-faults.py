#!/usr/bin/env python3
"""Offline fault audit: real scanner/UART/clock, independent Python PTY peer.

Only GPIO and UART pathname are replaced by test-scan-timeline.c. No radio,
network, cache writes or RF model. New output below RADIONOVELLI_BUILD_ROOT.
FAIL means the stated invariant failed, including on an unpatched baseline.
"""
import argparse
import concurrent.futures
import hashlib
import heapq
import json
import os
from pathlib import Path
import pty
import re
import select
import signal
import subprocess
import time
import traceback

ROOT = Path(__file__).resolve().parents[3]
APP = ROOT / 'app'
DAB = Path(__file__).parent
CASES = ('clean', 'empty', 'cancel-ack', 'cancel-timeout-reset',
         'cancel-timeout-ready', 'cancel-timeout-version', 'cancel-timeout-ack',
         'cancel-timeout-status', 'cancel-timeout-total', 'timeout-status',
         'nak-status', 'nak-stop', 'short-total', 'oversize-total',
         'changed-total', 'changed-info', 'duplicate-info', 'malformed-name',
         'noise-prefix', 'truncated-prefix', 'counter-then-zero', 'nak-counter',
         'timeout-counter', 'cancel-timeout-counter', 'ignored-replies')


def frame(kind, opcode, serial, payload=b''):
    return bytes((254, kind, opcode, serial)) + len(payload).to_bytes(2, 'big') + payload + b'\xfd'


def experiment(binary, runner, case, out):
    events, queue = [], []
    began = time.monotonic()
    search_at = None
    totals = infos = stops = seq = 0
    injected = False
    proc = None
    master, slave = pty.openpty()
    logpath = out / (binary.name + '-' + case + '.log')

    def event(kind, **fields):
        events.append(dict(ms=round((time.monotonic()-began)*1000, 3), kind=kind, **fields))

    def enqueue(delay, data):
        nonlocal seq
        seq += 1
        heapq.heappush(queue, (time.monotonic()+delay, seq, data))

    try:
        env = os.environ.copy()
        env.pop('DAB_TIMELINE_IDLE_FLUSH', None)
        env.pop('RADIO_DAB_LINK_TRACE', None)
        env['DAB_TIMELINE_PTY'] = os.ttyname(slave)
        trace_dir=out/(binary.name+'-'+case+'-trace')
        trace_dir.mkdir()
        env['RADIO_DAB_TRACE_DIR']=str(trace_dir)
        with logpath.open('w') as log:
            proc = subprocess.Popen([*runner, str(binary)], env=env, stdout=log, stderr=log)
            buf = b''
            while proc.poll() is None:
                now = time.monotonic()
                assert now-began < 24, 'worker deadline'
                while queue and queue[0][0] <= now:
                    _, _, data = heapq.heappop(queue)
                    if data is None:
                        os.kill(proc.pid, signal.SIGUSR1)
                        event('cancel')
                    else:
                        assert os.write(master, data) == len(data)
                        event('rx', hex=data.hex())
                if not select.select([master], [], [], .002)[0]:
                    continue
                buf += os.read(master, 4096)
                while len(buf) >= 7:
                    assert buf[0] == 254
                    length = int.from_bytes(buf[4:6], 'big')
                    assert length <= 512
                    if len(buf) < length+7:
                        break
                    packet, buf = buf[:length+7], buf[length+7:]
                    assert packet[-1] == 253
                    kind, opcode, serial = packet[1:4]
                    payload = packet[6:-1]
                    event('tx', hex=packet.hex())
                    answer = frame(0, 1, serial)
                    stage = None
                    if (kind, opcode) == (0, 1):
                        assert payload == b'\0'
                        stage = 'reset'
                    elif (kind, opcode) == (0, 0):
                        assert not payload
                        stage = 'ready'
                    elif (kind, opcode) == (0, 2):
                        assert not payload
                        stage = 'version'
                        answer = frame(0, 2, serial, b'\0\0\x08\x0a')
                    elif (kind, opcode) == (1, 0x22):
                        assert payload == b'\x02'
                    elif (kind, opcode) == (1, 4):
                        assert payload == b'\0\x28' and search_at is None
                        search_at = time.monotonic()
                        stage = 'ack'
                    elif (kind, opcode) == (1, 0x10):
                        assert not payload and search_at is not None
                        stage = 'status'
                        # Time-driven, never advanced by ACK or number of polls.
                        state = 1 if time.monotonic()-search_at < .8 else 3
                        answer = frame(1, opcode, serial, bytes((state, 0, 0)))
                    elif (kind, opcode) == (1, 0x14):
                        assert not payload and search_at is not None
                        stage = 'counter'
                        answer = frame(1, opcode, serial, bytes((57 if case == 'counter-then-zero' else 2,)))
                        if case == 'timeout-counter':
                            injected = True
                            event('reply-withheld', stage=stage)
                            continue
                        if case == 'ignored-replies' and not injected:
                            injected = True
                            # All reasons must be observable before the valid answer.
                            answer = (frame(1, opcode, (serial+1)&255, b'\x09') +
                                      frame(1, 0x13, serial, b'\x09') +
                                      frame(1, opcode, serial, b'\x09\x09') + answer + b'\x55\xaa')
                    elif (kind, opcode) == (1, 0x13):
                        assert not payload and time.monotonic()-search_at >= .8
                        totals += 1
                        stage = 'total'
                        total = 0 if case in ('empty','counter-then-zero') else 2
                        if case == 'oversize-total':
                            total = 0x10000000
                        if case == 'changed-total' and totals == 2:
                            total = 1
                        answer = frame(1, opcode, serial, total.to_bytes(4, 'big'))
                        if case == 'short-total' and totals == 1:
                            enqueue(.01, frame(1, opcode, serial, b'\0'))
                            injected = True
                    elif kind == 1 and opcode in (0x49, 0x2d, 0x41):
                        assert len(payload) == (4 if opcode == 0x49 else 5)
                        assert len(payload) == 4 or payload[4] == 0
                        index = int.from_bytes(payload[:4], 'big')
                        assert index < 2 and totals in (1, 2)
                        if opcode == 0x49:
                            infos += 1
                            identity = index
                            if case == 'duplicate-info':
                                identity = 0
                            if case == 'changed-info' and totals == 2:
                                identity = 1-index
                            data = bytes((0, 1, 0, 0, 0x52, identity+1, 0x51, 0x11))
                        else:
                            data = (('Service' if opcode == 0x2d else 'Ensemble') + str(index) + '\0').encode('utf-16-be')
                            if case == 'malformed-name' and opcode == 0x2d:
                                data = b'\xd8\0\0\0'
                        answer = frame(1, opcode, serial, data)
                    elif (kind, opcode) == (1, 2):
                        assert not payload
                        stops += 1
                        stage = 'stop'
                    else:
                        raise AssertionError(('unexpected command, no Play/ClearDB', packet.hex()))
                    if not injected and case == 'cancel-timeout-' + str(stage):
                        injected = True
                        enqueue(.02, None)
                        event('reply-withheld', stage=stage)
                        continue
                    if not injected and case == 'cancel-ack' and stage == 'ack':
                        injected = True
                        enqueue(.02, None)
                        enqueue(.3, answer)
                        continue
                    if case == 'timeout-status' and stage == 'status':
                        injected = True
                        event('reply-withheld', stage=stage)
                        continue
                    if case == 'nak-' + str(stage):
                        injected = True
                        answer = frame(0, 2, serial, b'\xfe')
                    if not injected and stage == 'total' and case in ('noise-prefix', 'truncated-prefix'):
                        injected = True
                        # Plausible incomplete frame absorbs the subsequent valid
                        # reply. Do not claim parser recovery/freshness for this case.
                        prefix = b'\xfe\x01\x13\x77\x01\x00' if case == 'truncated-prefix' else b'\x55\xaa\x00'
                        answer = prefix + answer
                    enqueue(.04, answer)
            code = proc.wait()
        text = logpath.read_text()
        match = re.search(r'RESULT complete=(\d) failed=(\d) count=(\d+) cancelled=(\d) released=(\d)', text)
        assert code == 0 and match, (code, text)
        actual = tuple(map(int, match.groups()))
        cancelled = case.startswith('cancel-')
        error = case not in ('clean', 'empty', 'short-total', 'noise-prefix', 'cancel-ack',
                             'counter-then-zero','nak-counter','ignored-replies')
        complete = not cancelled and (not error or case == 'nak-stop')
        expected = (int(complete), int(error), (0 if case in ('empty','counter-then-zero') or not complete else 2), int(cancelled), 1)
        result = dict(actual=actual, expected=expected, stop_requests=stops, totals=totals, info_reads=infos)
        assert actual == expected, result
        assert ('DAB_ENUM_COMPLETE' in text) == complete
        trace=(trace_dir/'radio4g-dab-trace.log').read_text()
        assert 'dropped=0' in trace and 'kind=TUNER_ACQUIRE_BEGIN' in trace
        assert 'kind=GPIO_REQUEST' in trace and 'kind=GPIO_READBACK' in trace
        assert 'kind=TX_WRITE' in trace
        assert ('kind=RX_READ' in trace) == (case != 'cancel-timeout-reset')
        assert 'kind=TUNER_RELEASE' in trace and 'kind=WORKER_RESULT' in trace
        assert trace.index('kind=TUNER_RELEASE') < trace.index('kind=WORKER_RESULT')
        if case == 'counter-then-zero':
            assert 'kind=SEARCH_COUNTER a=57 b=57' in trace and 'kind=DB_TOTAL a=0' in trace
            assert 'peak=57' in text and 'count=0' in text
        if case == 'nak-counter':
            assert 'kind=SEARCH_COUNTER_UNAVAILABLE' in trace and 'kind=SEARCH_COUNTER a=' not in trace
        if case == 'ignored-replies':
            for tag in ('IGNORE_SERIAL','IGNORE_OPCODE','IGNORE_LENGTH','ACCEPT_REPLY','UNCONSUMED_RX'):
                assert 'kind='+tag in trace,tag
        if case.startswith('cancel-timeout-') or case in ('timeout-status', 'timeout-counter', 'truncated-prefix'):
            assert injected and stops == 0 and 'FM_SCAN_STOP_UNCONFIRMED' in text
        else:
            assert stops == 1
        if complete and case not in ('empty','counter-then-zero'):
            assert totals == 3 and infos == 4
        if case == 'cancel-ack':
            stop = next(e for e in events if e['kind'] == 'tx' and e['hex'][2:6] == '0102')
            cancel = next(e for e in events if e['kind'] == 'cancel')
            assert stop['ms']-cancel['ms'] >= 250
        return dict(status='PASS', **result, limitation_reproduced=case == 'truncated-prefix')
    finally:
        if proc is not None and proc.poll() is None:
            proc.kill()
            proc.wait()
        os.close(master)
        os.close(slave)
        (out / (binary.name+'-'+case+'.json')).write_text(json.dumps(events, indent=2)+'\n')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    parser.add_argument('--variants', nargs='+', choices=('host', 'sanitizer', 'arm'), default=['host', 'sanitizer', 'arm'])
    parser.add_argument('--cases', nargs='+', choices=CASES, default=CASES)
    args = parser.parse_args()
    out = args.output.resolve()
    assert Path(os.environ['RADIONOVELLI_BUILD_ROOT']).resolve() in out.parents
    out.mkdir(parents=True, exist_ok=False)
    sources = [DAB/'test-scan-timeline.c', *[APP/p for p in ('src/platform/tuner/fm_scan.c', 'src/platform/tuner/t4b_uart.c',
        'src/services/protocols/t4b_transaction.c', 'src/services/protocols/t4b_frame.c', 'src/services/radio/fm_rds.c', 'src/core/resources/resources.c')]]
    paths = [Path(__file__), *sources, *APP.glob('src/platform/**/*.h'), *APP.glob('src/services/**/*.h'), *APP.glob('src/core/**/*.h')]
    report = dict(status='INCOMPLETE', synthetic_only=True, live_cause_proven=False, steps={}, sources={})
    report['revision'] = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip()
    (out/'working.diff').write_bytes(subprocess.check_output(['git', '-c', 'core.safecrlf=false',
        '-c', 'filter.lfs.required=false', '-c', 'filter.lfs.process=', 'diff', '--',
        'tools', 'docs', 'README.md'], cwd=ROOT))
    for path in paths:
        name = path.relative_to(ROOT)
        target = out/'sources'/name
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(path.read_bytes())
        report['sources'][str(name)] = hashlib.sha256(path.read_bytes()).hexdigest()
    def save():
        (out/'report.json').write_text(json.dumps(report, indent=2)+'\n')
    save()
    for label in args.variants:
        compiler = 'arm-linux-gnueabihf-gcc' if label == 'arm' else 'gcc'
        flags = ['-static'] if label == 'arm' else ['-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'] if label == 'sanitizer' else []
        runner = ['qemu-arm'] if label == 'arm' else []
        binary = out/label
        command = [compiler, '-std=c11', '-O2', '-g', '-Wall', '-Wextra', '-Werror', '-I'+str(APP),
            *flags, *map(str, sources), '-pthread', '-lutil', '-Wl,--wrap=t4b_uart_open',
            '-Wl,--wrap=t4b_uart_begin', '-o', str(binary)]
        build = subprocess.run(command, capture_output=True, text=True)
        (out/(label+'-build.log')).write_text(build.stdout+build.stderr)
        report['steps'][label+'-build'] = dict(command=command, exit=build.returncode, status='PASS' if build.returncode == 0 else 'FAIL')
        save()
        if build.returncode:
            report['status'] = 'FAIL'; save(); return 1
        def run(case):
            try:
                return case, experiment(binary, runner, case, out)
            except Exception:
                return case, dict(status='FAIL', error=traceback.format_exc())
        with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
            for case, result in pool.map(run, args.cases):
                report['steps'][label+'-'+case] = result
                save()
    report['status'] = 'PASS' if all(s['status'] == 'PASS' for s in report['steps'].values()) else 'FAIL'
    save()
    print(json.dumps(dict(status=report['status'], report=str(out/'report.json'))))
    return report['status'] != 'PASS'


if __name__ == '__main__':
    raise SystemExit(main())
