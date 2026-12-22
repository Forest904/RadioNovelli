#!/usr/bin/env python3
"""Offline real-worker experiments. New output required; retain every failure."""
import concurrent.futures
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[3]
APP = ROOT / 'app'
CASES = ['clean', 'stale', 'stale-ready', 'stale-no-ready', 'coalesced', 'fragment',
         'late-reset', 'nak', 'bad-version', 'timeout-state', 'cancel-gpio',
         'cancel-reset', 'cancel-ready', 'cancel-version', 'cancel-search',
         'cancel-state', 'cancel-total']


def main():
    out = Path(sys.argv[1]).resolve()
    base = Path(os.environ['RADIONOVELLI_BUILD_ROOT']).resolve()
    assert base in out.parents and not out.exists()
    out.mkdir(parents=True)
    report = {'status': 'INCOMPLETE', 'synthetic_only': True,
              'live_cause_proven': False, 'steps': {}}
    def save():
        (out/'report.json').write_text(json.dumps(report, indent=2)+'\n')
    sources = [ROOT/'tools/ram-test-6.18/dab/test-startup-worker.c',
               *[APP/p for p in ('src/platform/tuner/fm_scan.c', 'src/platform/tuner/t4b_uart.c',
                  'src/services/protocols/t4b_frame.c', 'src/services/protocols/t4b_transaction.c', 'src/services/radio/fm_rds.c',
                  'src/core/resources/resources.c')]]
    snapshot = sources + [Path(__file__), ROOT/'tools/ram-test-6.18/dab/trace-link.c']
    report['sources'] = {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest()
                         for p in snapshot}
    for p in snapshot:
        target = out/'sources'/p.relative_to(ROOT)
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(p.read_bytes())
    report['revision'] = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip()
    save()
    report['git_status'] = subprocess.check_output(['git', '-c', 'filter.lfs.required=false',
        '-c', 'filter.lfs.process=', 'status', '--short', '--', 'tools', 'docs', 'README.md'], cwd=ROOT, text=True)
    save()
    for label, compiler, flags, runner in (
        ('host', 'gcc', [], []),
        ('sanitizer', 'gcc', ['-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'], []),
        ('arm', 'arm-linux-gnueabihf-gcc', ['-static'], ['qemu-arm']),
        ('trace-host', 'gcc', [], []),
        ('trace-sanitizer', 'gcc', ['-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie'], []),
        ('trace-arm', 'arm-linux-gnueabihf-gcc', ['-static'], ['qemu-arm'])):
        binary = out/label
        extra = []
        if label.startswith('trace-'):
            extra = ['-DDAB_TRACE_TEST', str(ROOT/'tools/ram-test-6.18/dab/trace-link.c')]
            extra += ['-Wl,--wrap='+name for name in ('read','__read_chk','write','tcflush',
                't4b_uart_begin','t4b_uart_poll','t4b_uart_close','board_read','board_request',
                'resources_request','resources_retry','resources_release_request','resources_release_confirm')]
        cmd = [compiler, '-std=c11', '-O2', '-g', '-Wall', '-Wextra', '-Werror',
               '-I'+str(APP), *flags, *map(str, sources), '-pthread', '-lutil',
               '-Wl,--wrap=t4b_uart_open', *extra, '-o', str(binary)]
        result = subprocess.run(cmd, capture_output=True, text=True)
        (out/(label+'-build.log')).write_text(result.stdout+result.stderr)
        report['steps'][label+'-build'] = {'command': cmd, 'exit': result.returncode}
        save()
        if result.returncode:
            report['status'] = 'FAIL'; save(); return 1
        def run(case):
            start = time.monotonic()
            env = os.environ.copy()
            trace = Path('/tmp')/(out.name+'-'+label+'-'+case+'.trace')
            assert not trace.exists()
            if label.startswith('trace-'):
                env['RADIO_DAB_LINK_TRACE'] = str(trace)
            try:
                r = subprocess.run([*runner, str(binary), case], capture_output=True,
                                   text=True, timeout=25, env=env)
                text, code = r.stdout+r.stderr, r.returncode
            except subprocess.TimeoutExpired as e:
                text, code = str(e), 'timeout'
            (out/(label+'-'+case+'.log')).write_text(text)
            if label.startswith('trace-') and code==0:
                data = trace.read_text()
                (out/(label+'-'+case+'.trace')).write_text(data)
                assert 'dropped=0' in data.splitlines()[0]
                for event in ('OPEN_REQUEST','FLUSH','OPEN_RESULT','BEGIN','TX_WRITE',
                              'RX_READ','TRANSACTION','GPIO_REQUEST','GPIO_READBACK',
                              'LEASE_REQUEST_RESULT','LEASE_RELEASE_CONFIRM','CLOSE_RESULT'):
                    assert 'kind='+event+' ' in data, (case, event)
                if case in ('stale', 'stale-ready'):
                    assert 'kind=RX_QUEUED_BEFORE_BEGIN' in data and ' b=7 ' in data
            return case, {'exit': code, 'seconds': round(time.monotonic()-start, 3)}
        # Independent PTYs/processes, real wall clocks; no shared tuner model.
        with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
            for case, result in pool.map(run, CASES):
                report['steps'][label+'-'+case] = result
                save()
    report['status'] = 'PASS' if all(s['exit']==0 for s in report['steps'].values()) else 'FAIL'
    save()
    print(json.dumps({'status': report['status'], 'report': str(out/'report.json')}))
    return report['status'] != 'PASS'


if __name__ == '__main__':
    sys.exit(main())
