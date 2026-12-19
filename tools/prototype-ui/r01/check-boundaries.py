#!/usr/bin/env python3
"""R01 source boundary and pinned-baseline audit; no build or device access."""
import argparse
import hashlib
from pathlib import Path
import re
import tarfile

ROOT = Path(__file__).resolve().parents[3]
APP = ROOT / 'tools/prototype-ui'
BASELINE = ROOT / 'firmware/ui-prototype/v1-browser-r8-consolidation9-final-2gib-reviewed'


def sha(data):
    return hashlib.sha256(data).hexdigest()


def include_paths(path):
    for include in re.findall(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]',
                              path.read_text(), re.M):
        yield include


def dependency_violations(start, forbidden):
    """Follow repo headers, preserving the include chain for review."""
    pending = [(start, (start.relative_to(APP).as_posix(),))]
    seen = set()
    while pending:
        path, chain = pending.pop()
        if path in seen:
            continue
        seen.add(path)
        for include in include_paths(path):
            if include in ('pthread.h', 'SDL.h') or include.startswith(('lvgl', 'SDL')):
                if any(include.startswith(prefix) for prefix in forbidden):
                    yield ' -> '.join((*chain, include))
            local = APP / include
            if not local.is_file():
                continue
            if any(include.startswith(prefix) for prefix in forbidden):
                yield ' -> '.join((*chain, include))
            elif local.suffix == '.h':
                pending.append((local, (*chain, include)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--baseline', type=Path, default=BASELINE)
    args = parser.parse_args()
    errors = []
    for layer, forbidden in (
        ('core', ('platform/', 'ui/', 'browser/', 'lvgl', 'SDL', 'pthread.h')),
        ('application', ('platform/', 'ui/', 'browser/', 'lvgl', 'SDL', 'pthread.h')),
        ('ui', ('platform/', 'pthread.h')),
    ):
        for path in sorted((APP / layer).glob('*.[ch]')):
            for chain in dependency_violations(path, forbidden):
                errors.append(f'transitive {layer}: {chain}')
    blocking = re.compile(r'\b(?:pthread_\w*join\w*|waitpid|ioctl|fsync|fdatasync|'
                          r'mount|umount|system|popen|nanosleep|usleep|sleep|'
                          r'open|fopen|read|write)\s*\(')
    for path in [*(APP / 'ui').glob('*.c'), APP / 'browser/view.c']:
        for line, code in enumerate(path.read_text().splitlines(), 1):
            if re.search(r'->application\s*->', code):
                errors.append(f'UI accesses application internals {path.relative_to(ROOT)}:{line}')
            if blocking.search(code) and not code.lstrip().startswith(('//', '*')):
                errors.append(f'UI blocking/I/O call {path.relative_to(ROOT)}:{line}')
    for path in sorted([*(APP / 'core').glob('*.[ch]'),
                        *(APP / 'application').glob('*.[ch]')]):
        data = path.read_text()
        for include in re.findall(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]', data, re.M):
            forbidden = ('lvgl', 'ui/', 'browser/', 'platform/')
            if path.parent.name == 'application':
                forbidden += ('SDL',)
            if include.startswith(forbidden):
                errors.append(f'{path.relative_to(ROOT)}: forbidden include {include}')
    # This is intentionally an exact source list, not a count of passing tests.
    cmake = (APP / 'CMakeLists.txt').read_text()
    match = re.search(r'add_library\(radio_core\s+(.*?)\)', cmake, re.S)
    if not match:
        errors.append('radio_core target missing')
    else:
        sources = match.group(1).split()
        for item in sources:
            if item.startswith(('ui/', 'browser/', 'platform/')):
                errors.append(f'radio_core: forbidden source {item}')
        for item in sources:
            if item.endswith('.c') and not (APP / item).is_file():
                errors.append(f'radio_core: missing source {item}')
    match = re.search(r'add_library\(radio_application\s+(.*?)\)', cmake, re.S)
    if not match:
        errors.append('radio_application target missing')
    else:
        for item in match.group(1).split():
            if item.startswith(('platform/', 'ui/', 'browser/')):
                errors.append(f'radio_application: adapter source {item}')
    links = {}
    for target, body in re.findall(r'target_link_libraries\((\w+)\s+(.*?)\)', cmake, re.S):
        links.setdefault(target, set()).update(body.split())
    if 'pthread' in links.get('radio_application', set()):
        errors.append('radio_application: pthread link')
    for root in ('radio_core', 'radio_mock', 'radio_application'):
        pending = [root]
        seen = set()
        while pending:
            target = pending.pop()
            if target in seen:
                continue
            seen.add(target)
            for dependency in links.get(target, ()):
                if dependency in ('lvgl', 'radio_view', 'SDL2-static'):
                    errors.append(f'{root}: forbidden transitive UI link via {target} -> {dependency}')
                if dependency in links:
                    pending.append(dependency)
    snapshot = args.baseline / 'sources.tar.gz'
    if not snapshot.is_file():
        errors.append(f'baseline snapshot missing: {snapshot}')
    else:
        differences = []
        with tarfile.open(snapshot) as archive:
            for item in archive:
                path = Path(item.name)
                if not item.isfile() or path.is_absolute() or '..' in path.parts:
                    errors.append(f'unsafe snapshot member: {item.name}')
                    continue
                current = ROOT / path
                original = archive.extractfile(item).read()
                if not current.is_file() or sha(current.read_bytes()) != sha(original):
                    differences.append(item.name)
        print(f'BASELINE_SOURCE_DIFF count={len(differences)}')
        for name in differences:
            print(f'  {name}')
    for error in errors:
        print(f'BOUNDARY_ERROR {error}')
    print(f'BOUNDARY_CHECK {"FAIL" if errors else "PASS"}')
    return bool(errors)


if __name__ == '__main__':
    raise SystemExit(main())
