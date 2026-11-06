#!/usr/bin/env python3
"""Offline L01-L04 contracts. No target discovery, deployment or hardware access."""
import argparse
import hashlib
import json
import os
import signal
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[3]
APP = ROOT / 'tools/prototype-ui'


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    parser.add_argument('--full', action='store_true', help='also run canonical R07/R06 gate')
    parser.add_argument('--chromium', type=Path)
    args = parser.parse_args()
    base = Path(os.environ['RADIONOVELLI_BUILD_ROOT']).resolve()
    output = args.output.resolve()
    if base not in output.parents or ROOT in output.parents or output.exists():
        parser.error('output must be new, outside repository, under build root')
    if args.full and not args.chromium:
        parser.error('--full requires verified local --chromium')
    output.mkdir(parents=True)
    def source_hashes():
        sources = sorted(p for folder in (APP, ROOT / 'tools/ram-test-6.18')
                         for p in folder.rglob('*') if p.is_file() and
                         (p.suffix in ('.c', '.h', '.sh', '.py', '.json', '.cmake') or
                          p.name == 'CMakeLists.txt'))
        return {p.relative_to(ROOT).as_posix(): digest(p) for p in sources}
    initial = source_hashes()
    report = {'schema': 'radio4g-system-offline-v1', 'status': 'OPEN',
              'qualification': 'NOT_RUN', 'full_gate_requested': args.full,
              'sources': initial, 'steps': {}}

    def save():
        (output / 'report.json').write_text(json.dumps(report, indent=2) + '\n')

    def run(name, command, timeout=300):
        with (output / (name + '.log')).open('w') as log:
            try:
                process = subprocess.Popen(list(map(str, command)), cwd=ROOT,
                                           stdout=log, stderr=subprocess.STDOUT,
                                           start_new_session=True)
                try:
                    code = process.wait(timeout=timeout)
                except BaseException:
                    os.killpg(process.pid, signal.SIGKILL)
                    process.wait()
                    raise
            except (OSError, subprocess.TimeoutExpired) as error:
                log.write(str(error)); code = 'ERROR'
        report['steps'][name] = {'command': list(map(str, command)), 'exit': code}
        save()
        return code == 0

    for name, files in {
        'energy-policy': ['tests/system_contract_test.c', 'core/system_contract.c'],
        'backlight': ['tests/backlight_test.c', 'platform/backlight.c'],
        'energy-io': ['tests/energy_linux_test.c', 'platform/energy_linux.c'],
        'rtc-fault': ['tests/rtc_fault_test.c', 'platform/time_status.c', 'core/time_policy.c'],
    }.items():
        for variant, compiler, flags in (
            ('host', 'gcc', []),
            ('sanitizer', 'gcc', ['-fsanitize=address,undefined', '-fno-omit-frame-pointer']),
            ('arm', 'arm-linux-gnueabihf-gcc', ['-static']),
        ):
            binary = output / (name + '-' + variant)
            command = [compiler, '-std=c11', '-Wall', '-Wextra', '-Werror', '-UNDEBUG',
                       '-g', '-I', APP, *flags, *(APP / f for f in files), '-o', binary]
            if name in ('energy-io', 'rtc-fault'):
                command += ['-Wl,--wrap=open,--wrap=open64,--wrap=close,--wrap=ioctl,--wrap=__ioctl_time64']
            if name == 'rtc-fault':
                command += ['-pthread', '-Wl,--wrap=fopen,--wrap=fopen64']
            if run(binary.name + '-build', command):
                run(binary.name, ['qemu-arm', binary] if variant == 'arm' else [binary])
    for name, script in (
        ('cellular-shell', 'tests/cellular_shell_test.py'),
        ('shutdown-manager', 'tests/persistent_test.py'),
        ('boundaries', 'r01/check-boundaries.py'),
    ):
        run(name, [sys.executable, APP / script])
    run('manifest', [sys.executable, Path(__file__).with_name('test_manifest.py')])
    run('cellular-ports', [sys.executable, Path(__file__).with_name('test_ports.py')])
    run('camera-runtime-pm', [sys.executable, ROOT / 'tools/ram-test-6.18/camera/test-runtime-pm.py',
                              base / 'linux-microphone-r4'])
    for variant, compiler, flags in [('host', 'gcc', []), ('arm', 'arm-linux-gnueabihf-gcc', ['-static'])]:
        at = output / ('cellular-at-' + variant)
        if run(at.name + '-build', [compiler, '-D_DEFAULT_SOURCE', '-Wall', '-Wextra', '-Werror',
                                    *flags, APP / 'persistent/cellular-at.c', '-o', at]):
            run(at.name + '-pty', [sys.executable, Path(__file__).with_name('test_at_pty.py'),
                                  *(['qemu-arm'] if variant == 'arm' else []), at])
        probe = output / ('system-probe-' + variant)
        if run(probe.name + '-build', [compiler, '-std=c11', '-Wall', '-Wextra', '-Werror',
                '-I', APP, *flags, APP / 'platform/system_probe.c',
                APP / 'platform/energy_linux.c', APP / 'core/system_contract.c', '-o', probe]):
            run(probe.name + '-contract', [*(['qemu-arm'] if variant == 'arm' else []), probe, '--contract'])
    helper = output / 'cellular-ppp-test-helper'
    if run('cellular-ppp-build', ['gcc', '-Wall', '-Wextra', '-Werror', '-DPPP_TESTING',
                                APP / 'persistent/cellular-ppp.c', '-o', helper]):
        run('cellular-ppp', [sys.executable, APP / 'tests/cellular_ppp_test.py', helper])
    if args.full:
        run('r07-r06', [sys.executable, APP / 'r07/verify.py', output / 'r07',
                       '--chromium', args.chromium], timeout=14400)
    stable = initial == source_hashes()
    report['steps']['source-stable'] = {'exit': 0 if stable else 1}
    passed = all(step['exit'] == 0 for step in report['steps'].values())
    report['status'] = 'PASS' if passed else 'FAIL'
    report['scope'] = 'full-offline' if args.full else 'targeted-contracts-only'
    report['candidate_ready'] = False  # packaging and requirement coverage are separate gates
    save()
    return 0 if passed else 1


if __name__ == '__main__':
    sys.exit(main())
