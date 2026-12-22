#!/usr/bin/env python3
"""Offline independent wire peer, real worker/transport and monotonic time.

The peer schedules Searching at AutoSearch+2s (0s in the immediate control)
and a completed, positive DB at +4s (except the empty control). These are synthetic
timings, NOT measurements or a claim about MCU internals. Faults alter wire
delivery only; neither ACKs nor query count control the device timeline.
"""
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
import sys
import time
import traceback

ROOT = Path(__file__).resolve().parents[3]
APP = ROOT/'app'
CASES = ('clean', 'empty', 'late-ack', 'stale-ack', 'stale-searching',
         'stale-searching-immediate',
         'stale-searching-flush', 'wrong-serial', 'wrong-opcode', 'wrong-length',
         'late-status', 'late-reset', 'timeout-ack', 'cancel-ack', 'cancel-status',
         'stale-terminal', 'stale-total', 'fragment')


def wire(kind, opcode, serial, data=b''):
    # Independent codec: no production encoder/parser imported into the peer.
    return bytes((0xfe, kind, opcode, serial))+len(data).to_bytes(2, 'big')+data+b'\xfd'


def experiment(binary, runner, case, out):
    events, pending = [], []
    start = time.monotonic()
    search_at = None
    stop_at = None
    status_queries = total_queries = searching_replies = 0
    injected_terminal = False
    diagnostic = binary.name.startswith('r9-')
    playing = False
    search_delay = 0 if case == 'stale-searching-immediate' else 2
    seq = 0
    master, slave = pty.openpty()
    env = os.environ.copy()
    env.pop('RADIO_DAB_LINK_TRACE', None)
    env.pop('DAB_TIMELINE_IDLE_FLUSH', None)
    env['DAB_TIMELINE_PTY'] = os.ttyname(slave)
    env['DAB_TEST_UART'] = os.ttyname(slave)
    env['DAB_PREFLIGHT_OK'] = '1'
    if case == 'stale-searching-flush':
        env['DAB_TIMELINE_IDLE_FLUSH'] = '1'
    logpath = out/(binary.name+'-'+case+'.log')
    def event(kind, **data):
        events.append({'ms': round((time.monotonic()-start)*1000, 3), 'kind': kind, **data})
    def schedule(delay, data, origin='current'):
        nonlocal seq
        seq += 1
        heapq.heappush(pending, (time.monotonic()+delay, seq, data, origin))
    def device_state(now):
        if playing:
            return 0
        if search_at is None or now < search_at+search_delay or stop_at is not None:
            return 3
        return 1 if now < search_at+4 else 3
    def device_total(now):
        return int(case != 'empty' and search_at is not None and now >= search_at+4)
    proc = None
    try:
        with logpath.open('w') as log:
            args = ['--scan', '0', '40', '--accept-db-rebuild'] if diagnostic else []
            proc = subprocess.Popen([*runner, str(binary), *args], env=env, stdout=log, stderr=log)
            buf = b''
            while proc.poll() is None:
                now = time.monotonic()
                assert now-start < 24, 'worker deadline'
                while pending and pending[0][0] <= now:
                    _, _, data, origin = heapq.heappop(pending)
                    if data is None:
                        os.kill(proc.pid, signal.SIGUSR1)
                        event('cancel')
                    else:
                        assert os.write(master, data) == len(data)
                        event('rx', origin=origin, hex=data.hex())
                if not select.select([master], [], [], 0.002)[0]:
                    continue
                buf += os.read(master, 4096)
                while len(buf) >= 7:
                    assert buf[0] == 0xfe, buf.hex()
                    length = int.from_bytes(buf[4:6], 'big')
                    assert length <= 512
                    if len(buf) < length+7:
                        break
                    packet, buf = buf[:length+7], buf[length+7:]
                    assert packet[-1] == 0xfd
                    kind, opcode, serial = packet[1:4]
                    payload = packet[6:-1]
                    now = time.monotonic()
                    event('tx', hex=packet.hex())
                    answer, delay = wire(0, 1, serial), 0.1
                    if (kind, opcode) == (0, 1):
                        assert payload == b'\x00'
                        if case == 'late-reset':
                            schedule(1.2, answer, 'duplicate-reset')
                    elif (kind, opcode) == (0, 0):
                        assert payload == b''
                    elif (kind, opcode) == (0, 2):
                        answer = wire(0, 2, serial, bytes((0, 0, 8, 10)))
                    elif (kind, opcode) == (1, 0x22):
                        assert payload == b'\x02'
                    elif (kind, opcode) == (1, 4):
                        assert payload == b'\x00\x28' and search_at is None and serial == 4
                        search_at = now
                        event('device-schedule', searching_ms=search_delay*1000, terminal_ms=4000,
                              final_total=int(case != 'empty'))
                        if case in ('late-ack', 'stale-ack', 'cancel-ack'):
                            delay = 0.9
                        if case == 'timeout-ack':
                            delay = 4.5
                        if case == 'stale-ack':
                            schedule(0.02, wire(0, 1, 4), 'obsolete-ack-serial4')
                        if case == 'cancel-ack':
                            schedule(0.05, None, 'cancel')
                    elif (kind, opcode) == (1, 0x10):
                        status_queries += 1
                        state = device_state(now)
                        if state == 1:
                            searching_replies += 1
                        event('device-status', value=state, serial=serial)
                        answer = wire(1, 0x10, serial, bytes((state, 0, 0)))
                        if status_queries == 1:
                            assert serial == 5
                            # Literal old frame, independent of the new reply/state.
                            old = wire(1, 0x10, 5, b'\x01\x00\x00')
                            if case == 'wrong-serial': old = wire(1, 0x10, 4, b'\x01\x00\x00')
                            if case == 'wrong-opcode': old = wire(1, 0x11, 5, b'\x01\x00\x00')
                            if case == 'wrong-length': old = wire(1, 0x10, 5, b'\x01\x00\x00\x00')
                            if case in ('stale-searching', 'stale-searching-flush', 'stale-searching-immediate',
                                        'wrong-serial', 'wrong-opcode', 'wrong-length'):
                                schedule(0.02, old, 'obsolete-searching-serial5')
                            if case == 'late-status': delay = 1.0
                            if case == 'cancel-status': schedule(0.05, None, 'cancel')
                        if case == 'stale-terminal' and searching_replies == 2 and not injected_terminal:
                            # Deliberately choose the colliding serial. Conditional
                            # fault injection, NOT a captured historical response.
                            schedule(0.02, wire(1, 0x10, serial, b'\x03\x00\x00'), 'obsolete-terminal')
                            injected_terminal = True
                    elif (kind, opcode) == (1, 0x13):
                        total_queries += 1
                        total = device_total(now)
                        event('device-total', value=total, serial=serial)
                        answer = wire(1, 0x13, serial, total.to_bytes(4, 'big'))
                        if case == 'stale-total' and total_queries == 1:
                            schedule(0.02, wire(1, 0x13, serial, b'\0'*4), 'obsolete-total')
                    elif (kind, opcode) == (1, 0x14):
                        answer = wire(1, 0x14, serial, bytes((device_total(now),)))
                    elif diagnostic and (kind, opcode) == (1, 0x20):
                        assert payload == b'\x01' and device_total(now) == 1
                    elif diagnostic and (kind, opcode) == (1, 0):
                        assert payload == b'\0'*5 and device_total(now) == 1
                        playing = True
                        event('device-play', synthetic_only=True)
                    elif diagnostic and (kind, opcode) == (1, 0x15):
                        assert playing
                        answer = wire(1, 0x15, serial, b'\x01')
                    elif diagnostic and kind == 1 and opcode in (0x11, 0x12):
                        assert playing and payload == b''
                        answer = wire(1, opcode, serial, b'\0'*(1 if opcode == 0x11 else 4))
                    elif (kind, opcode) == (1, 0x49):
                        assert payload == b'\0'*4 and device_total(now) == 1
                        answer = wire(1, 0x49, serial, bytes.fromhex('0001000052015111'))
                    elif kind == 1 and opcode in (0x2d, 0x41):
                        assert payload == b'\0'*5 and device_total(now) == 1
                        answer = wire(1, opcode, serial, 'Fixture\0'.encode('utf-16-be'))
                    elif (kind, opcode) == (1, 2):
                        assert stop_at is None
                        stop_at = now
                        event('device-stop', pending=search_at is not None and now < search_at+4)
                    else:
                        raise AssertionError(('unexpected command (no Play/ClearDB)', packet.hex()))
                    if case == 'fragment':
                        for i, byte in enumerate(answer):
                            schedule(delay+i*0.002, bytes((byte,)), 'current-fragment')
                    else:
                        schedule(delay, answer)
            code = proc.wait()
        text = logpath.read_text()
        if diagnostic:
            zero = case in ('empty', 'stale-searching')
            assert code == (10 if zero else 0), (code, logpath)
            assert f'RESULT fresh_dab_total={int(not zero)} ' in text
            assert ('device-play' in {e['kind'] for e in events}) == (not zero)
            assert 'CLEANUP stop_ack=1' in text and total_queries == 2
            assert stop_at < search_at+2 if case == 'stale-searching' else stop_at >= search_at+4
            return {'status': 'PASS', 'exit': code, 'count': int(not zero),
                    'false_zero_reproduced': case == 'stale-searching',
                    'search_to_stop_ms': round((stop_at-search_at)*1000, 3)}
        assert code == 0, (code, logpath)
        match = re.search(r'RESULT complete=(\d) failed=(\d) count=(\d+) cancelled=(\d) released=(\d)', text)
        assert match, text
        complete, failed, count, cancelled, released = map(int, match.groups())
        false_zero = case in ('stale-searching', 'stale-searching-flush')
        failure = case in ('timeout-ack', 'stale-total', 'stale-terminal')
        cancel = case.startswith('cancel-')
        assert (complete, failed, count, cancelled, released) == (
            int(not failure and not cancel), int(failure),
            int(not failure and not cancel and not false_zero and case != 'empty'), int(cancel), 1)
        if false_zero:
            assert stop_at < search_at+2 and total_queries == 3
            # A fresh terminal/three fresh zero reads are all pre-search;
            # the fixed model would produce one service at +4s without Stop.
            assert all(e['value'] == 0 for e in events if e['kind'] == 'device-total')
        elif not failure and not cancel:
            assert stop_at >= search_at+4
        if case == 'cancel-ack': assert stop_at >= search_at+0.9
        if case == 'cancel-status':
            first = next(e['ms'] for e in events if e['kind'] == 'device-status')
            assert (stop_at-start)*1000 >= first+100
        if case == 'timeout-ack': assert stop_at is None and status_queries == 0
        if case == 'stale-terminal': assert injected_terminal
        # Check worker output as well as its final flags. A zero initial
        # count on error/cancel must not be reported as a completed zero DB.
        assert ('DAB_ENUM_COMPLETE' in text) == bool(complete)
        if complete:
            assert f'DAB_ENUM_COMPLETE count={count} rf_scan=1' in text
            assert total_queries == 3
        if complete and count:
            assert 'DAB_ENUM pass=1 index=0' in text and 'DAB_ENUM pass=2 index=0' in text
        return {'status': 'PASS', 'complete': complete, 'failed': failed, 'count': count,
                'false_zero_reproduced': false_zero,
                'search_to_stop_ms': round((stop_at-search_at)*1000, 3) if stop_at else None}
    finally:
        if proc is not None and proc.poll() is None:
            proc.kill(); proc.wait()
        os.close(master); os.close(slave)
        (out/(binary.name+'-'+case+'.json')).write_text(json.dumps(events, indent=2)+'\n')


def main():
    out = Path(sys.argv[1]).resolve()
    assert Path(os.environ['RADIONOVELLI_BUILD_ROOT']).resolve() in out.parents
    out.mkdir(parents=True, exist_ok=False)
    report = {'status': 'INCOMPLETE', 'synthetic_only': True, 'live_cause_proven': False,
              'product_modified_by_test': False, 'steps': {}}
    def save():
        (out/'report.json').write_text(json.dumps(report, indent=2)+'\n')
    sources = [Path(__file__).with_name('test-scan-timeline.c'),
               *[APP/p for p in ('src/platform/tuner/fm_scan.c', 'src/platform/tuner/t4b_uart.c',
                  'src/services/protocols/t4b_frame.c', 'src/services/protocols/t4b_transaction.c', 'src/services/radio/fm_rds.c',
                  'src/core/resources/resources.c')]]
    snapshot = [Path(__file__), Path(__file__).with_name('dab-diagnostic.c'), *sources,
                *APP.glob('src/platform/**/*.h'), *APP.glob('src/services/**/*.h'), *APP.glob('src/core/**/*.h')]
    report['sources'] = {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in snapshot}
    for p in snapshot:
        dest = out/'sources'/p.relative_to(ROOT)
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(p.read_bytes())
    report['revision'] = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip()
    report['git_status'] = subprocess.check_output(['git', '-c', 'filter.lfs.required=false',
        '-c', 'filter.lfs.process=', 'status', '--short', '--', 'tools', 'docs', 'README.md'], cwd=ROOT, text=True)
    live = ROOT/'firmware/evidence/serial/r07-pending-live-20261104-01-candidate/readable.log'
    data = live.read_bytes()
    lines = data.decode('utf-8', errors='replace').replace('\r', '').splitlines()
    first = next(i for i, line in enumerate(lines)
                 if line.startswith('DAB_TRANSACTION mono_ms=69153 serial=4 type=1 command=04'))
    excerpt = lines[first:first+14]
    assert 'DAB_RF_STATE status=1 elapsed_ms=80' in excerpt
    assert 'DAB_RF_COMPLETE searching_seen=1 terminal_seen=1 elapsed_ms=36422' in excerpt
    totals = [int(re.search(r'serial=(\d+)', line)[1]) for line in excerpt
              if line.startswith('DAB_TRANSACTION') and 'command=13 ' in line]
    assert totals == [128, 130, 132]
    assert any('serial=133 ' in line and 'command=02 ' in line for line in excerpt)
    (out/'live-excerpt.txt').write_text('\n'.join(excerpt)+'\n')
    # A poll always waits >=250ms before another status request. In 36.422s
    # at most 146 such requests fit, well short of the 256-serial period.
    # Delays can only reduce this upper bound; they cannot create wrap here.
    report['live_signature'] = {'source': str(live.relative_to(ROOT)),
        'sha256': hashlib.sha256(data).hexdigest(), 'elapsed_ms': 36422,
        'max_scan_status_queries': 1+36422//250, 'totals_serials': totals,
        'same_scan_serial_wrap_possible': False,
        'limitation': 'No wire RX payload or age inferred; cross-session collisions remain possible.'}
    save()
    for label, compiler, flags, runner in (
        ('host', 'gcc', [], []),
        ('sanitizer', 'gcc', ['-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'], []),
        ('arm', 'arm-linux-gnueabihf-gcc', ['-static'], ['qemu-arm']),
        ('r9-host', 'gcc', [], []),
        ('r9-arm', 'arm-linux-gnueabihf-gcc', ['-static'], ['qemu-arm'])):
        binary = out/label
        selected_sources = sources
        extra = ['-Wl,--wrap=t4b_uart_open', '-Wl,--wrap=t4b_uart_begin']
        cases = CASES
        if label.startswith('r9-'):
            selected_sources = [Path(__file__).with_name('dab-diagnostic.c'),
                                APP/'src/platform/tuner/t4b_uart.c', APP/'src/services/protocols/t4b_frame.c',
                                APP/'src/services/protocols/t4b_transaction.c']
            extra = ['-DDAB_TEST']
            cases = ('clean', 'empty', 'stale-ack', 'stale-searching',
                     'stale-searching-immediate', 'wrong-serial')
        command = [compiler, '-std=c11', '-O2', '-g', '-Wall', '-Wextra', '-Werror',
                   '-I'+str(APP), *flags, *map(str, selected_sources), '-pthread', '-lutil',
                   *extra, '-o', str(binary)]
        r = subprocess.run(command, capture_output=True, text=True)
        (out/(label+'-build.log')).write_text(r.stdout+r.stderr)
        report['steps'][label+'-build'] = {'command': command, 'exit': r.returncode}
        save()
        if r.returncode:
            report['status'] = 'FAIL'; save(); return 1
        def run(case):
            try:
                result = experiment(binary, runner, case, out)
            except Exception:
                result = {'status': 'FAIL', 'error': traceback.format_exc()}
            return case, result
        with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
            for case, result in pool.map(run, cases):
                report['steps'][label+'-'+case] = result
                save()
    report['status'] = 'PASS' if all(s.get('status', 'PASS') == 'PASS' for s in report['steps'].values()) else 'FAIL'
    save()
    print(json.dumps({'status': report['status'], 'report': str(out/'report.json')}))
    return report['status'] != 'PASS'


if __name__ == '__main__':
    sys.exit(main())
