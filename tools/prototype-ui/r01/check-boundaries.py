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


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--baseline', type=Path, default=BASELINE)
    args = parser.parse_args()
    errors = []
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
    links = {}
    for target, body in re.findall(r'target_link_libraries\((\w+)\s+(.*?)\)', cmake, re.S):
        links.setdefault(target, set()).update(body.split())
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
