#!/usr/bin/env python3
"""Mutation audit, offline copies only: tests must reject destructive Reset.

The real worker is compiled with Reset payload 00, 01, 02 in isolated source
copies. The latter MUST be rejected by the tests; they are never installed.
"""
import hashlib
import json
import os
from pathlib import Path
import resource
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[3]
APP = ROOT/'app'
DAB = Path(__file__).parent


def main():
    out = Path(sys.argv[1]).resolve()
    assert Path(os.environ['RADIONOVELLI_BUILD_ROOT']).resolve() in out.parents
    out.mkdir(parents=True, exist_ok=False)
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    paths = [APP/'src/platform/tuner/fm_scan.c', APP/'tests/unit/dab_scan_test.c', DAB/'test-startup-worker.c']
    report = dict(status='INCOMPLETE', live_executed=False, steps={}, sources={})
    for p in paths:
        dest = out/'sources'/p.relative_to(ROOT)
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(p.read_bytes())
        report['sources'][str(p.relative_to(ROOT))] = hashlib.sha256(p.read_bytes()).hexdigest()
    def save():
        (out/'report.json').write_text(json.dumps(report, indent=2)+'\n')
    save()
    for mode in (0, 1, 2):
        overlay = out/str(mode)
        (overlay/'src/platform/tuner').mkdir(parents=True)
        text = paths[0].read_text()
        assert text.count('const uint8_t reset=0,volume=2,forward=1;') == 1
        (overlay/'src/platform/tuner/fm_scan.c').write_text(text.replace('reset=0,volume=2', f'reset={mode},volume=2'))
        for kind in ('mock', 'pty'):
            binary = overlay/kind
            sources = [paths[1], APP/'src/services/radio/fm_rds.c'] if kind == 'mock' else [
                paths[2], overlay/'src/platform/tuner/fm_scan.c', *[APP/p for p in (
                    'src/platform/tuner/t4b_uart.c', 'src/services/protocols/t4b_frame.c',
                    'src/services/protocols/t4b_transaction.c', 'src/services/radio/fm_rds.c', 'src/core/resources/resources.c')]]
            command = ['gcc', '-std=c11', '-O2', '-g', '-Wall', '-Wextra', '-Werror',
                       '-I'+str(overlay), '-I'+str(APP), *map(str, sources), '-pthread', '-lutil',
                       *(['-Wl,--wrap=t4b_uart_open'] if kind == 'pty' else []), '-o', str(binary)]
            build = subprocess.run(command, capture_output=True, text=True)
            (overlay/(kind+'-build.log')).write_text(build.stdout+build.stderr)
            assert build.returncode == 0, build.stderr
            run = subprocess.run([str(binary), *(['clean'] if kind == 'pty' else [])],
                                 capture_output=True, text=True, timeout=25)
            log = run.stdout+run.stderr
            (overlay/(kind+'.log')).write_text(log)
            # Require the specific Reset guard, not any unrelated crash/failure.
            rejected = run.returncode != 0 and 'payload[0]==0' in log
            okay = run.returncode == 0 if mode == 0 else rejected
            report['steps'][f'{kind}-reset-{mode}'] = dict(status='PASS' if okay else 'FAIL',
                exit=run.returncode, guard_rejected=rejected, command=command)
            save()
    report['status'] = 'PASS' if all(s['status']=='PASS' for s in report['steps'].values()) else 'FAIL'
    save()
    print(json.dumps(dict(status=report['status'], report=str(out/'report.json'))))
    return report['status'] != 'PASS'


if __name__ == '__main__':
    raise SystemExit(main())
