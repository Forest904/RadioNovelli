#!/usr/bin/env python3
"""R01 source boundary and pinned-baseline audit; no build or device access."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import tarfile

ROOT = Path(__file__).resolve().parents[3]
APP = ROOT / 'app'
BASELINE = ROOT / 'firmware/ui-prototype/v1-browser-r8-consolidation9-final-2gib-reviewed'


def sha(data):
    return hashlib.sha256(data).hexdigest()


def include_paths(path):
    for include in re.findall(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]',
                              path.read_text(errors='surrogateescape'), re.M):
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
            local = (path.parent / include).resolve()
            if not local.is_file():
                local = (APP / include).resolve()
            if not local.is_relative_to(APP):
                continue
            include = local.relative_to(APP).as_posix()
            if not local.is_file():
                continue
            if any(include.startswith(prefix) for prefix in forbidden):
                yield ' -> '.join((*chain, include))
            elif local.suffix == '.h':
                pending.append((local, (*chain, include)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--baseline', type=Path, default=BASELINE)
    parser.add_argument('--contracts-only', action='store_true')
    parser.add_argument('--compiled', type=Path, nargs='+', help='host and ARM CMake build roots')
    args = parser.parse_args()
    errors = []
    for layer, forbidden in (
        ('core', ('src/application/', 'src/services/', 'src/platform/', 'src/ui/', 'components/browser/', 'lvgl', 'SDL', 'pthread.h')),
        ('application', ('src/platform/', 'src/ui/', 'components/browser/', 'lvgl', 'SDL', 'pthread.h')),
        ('ui', ('src/platform/', 'pthread.h')),
    ):
        for path in sorted((APP / 'src' / layer).rglob('*.[ch]')):
            for chain in dependency_violations(path, forbidden):
                errors.append(f'transitive {layer}: {chain}')
    for path in (APP / 'src').rglob('*.[ch]'):
        for name in include_paths(path):
            if name.startswith(('src/', 'components/')):
                header = APP / name
                if not header.is_file():
                    errors.append(f'missing include {path}: {name}')
                elif header.name=='internal.h' and not path.is_relative_to(header.parent.parent):
                    errors.append(f'private header {path}: {name}')
    blocking = re.compile(r'\b(?:pthread_\w*join\w*|waitpid|ioctl|fsync|fdatasync|'
                          r'mount|umount|system|popen|nanosleep|usleep|sleep|'
                          r'open|fopen|read|write)\s*\(')
    for path in [*(APP / 'src/ui').rglob('*.c'), APP / 'components/browser/view.c']:
        for line, code in enumerate(path.read_text(errors='surrogateescape').splitlines(), 1):
            if re.search(r'->application\s*->', code):
                errors.append(f'UI accesses application internals {path.relative_to(ROOT)}:{line}')
            if blocking.search(code) and not code.lstrip().startswith(('//', '*')):
                errors.append(f'UI blocking/I/O call {path.relative_to(ROOT)}:{line}')
    for path in sorted([*(APP / 'src/core').rglob('*.[ch]'),
                        *(APP / 'src/application').rglob('*.[ch]')]):
        data = path.read_text(errors='surrogateescape')
        for include in re.findall(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]', data, re.M):
            forbidden = ('lvgl', 'src/ui/', 'components/browser/', 'src/platform/')
            if 'application' in path.parts:
                forbidden += ('SDL',)
            if include.startswith(forbidden):
                errors.append(f'{path.relative_to(ROOT)}: forbidden include {include}')
    # This is intentionally an exact source list, not a count of passing tests.
    cmake = (APP / 'CMakeLists.txt').read_text()
    for module in re.findall(r'include\((cmake/[\w-]+.cmake)\)', cmake):
        cmake += '\n' + (APP / module).read_text()
    expected = {p for p in (APP / 'src').rglob('*.c')}
    # The original minimp3 decoder is only used for historical comparison.
    expected.discard(APP / 'src/services/media/web_decode.c')
    for path in sorted(expected):
        if path.relative_to(APP).as_posix() not in cmake:
            errors.append(f'unlisted implementation: {path}')
    if args.compiled:
        built = set()
        for directory in args.compiled:
            for record in json.loads((directory / 'compile_commands.json').read_text()):
                built.add((Path(record['directory']) / record['file']).resolve())
        for path in sorted(expected - built):
            errors.append(f'not compiled by either target: {path}')
    match = re.search(r'add_library\(radio_core\s+(.*?)\)', cmake, re.S)
    if not match:
        errors.append('radio_core target missing')
    else:
        sources = match.group(1).split()
        for item in sources:
            if item.startswith(('src/ui/', 'components/browser/', 'src/platform/')):
                errors.append(f'radio_core: forbidden source {item}')
        for item in sources:
            if item.endswith('.c') and not (APP / item).is_file():
                errors.append(f'radio_core: missing source {item}')
    match = re.search(r'add_library\(radio_application\s+(.*?)\)', cmake, re.S)
    if not match:
        errors.append('radio_application target missing')
    else:
        for item in match.group(1).split():
            if item.startswith(('src/platform/', 'src/ui/', 'components/browser/')):
                errors.append(f'radio_application: adapter source {item}')
    links = {}
    for target, body in re.findall(r'target_link_libraries\((\w+)\s+(.*?)\)', cmake, re.S):
        links.setdefault(target, set()).update(body.split())
    checked = set()
    def visit(target, chain):
        if target in chain:
            errors.append('target cycle: ' + ' -> '.join((*chain, target)))
        elif target not in checked:
            for dep in sorted(links.get(target, set()) & links.keys()):
                visit(dep, (*chain, target))
            checked.add(target)
    for target in links:
        visit(target, ())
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
    if args.contracts_only:
        pass
    elif not snapshot.is_file():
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
