#!/usr/bin/env python3
"""Separate app/system inventories and verify immutable offline payloads."""
import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import stat

SCHEMA = 'radio4g-component-v1'


def sha(path):
    h = hashlib.sha256()
    with path.open('rb') as f:
        for block in iter(lambda: f.read(1024 * 1024), b''):
            h.update(block)
    return h.hexdigest()


def inventory(root):
    root = root.resolve(strict=True)
    result = {}
    for p in sorted(root.rglob('*')):
        mode = p.lstat().st_mode
        if stat.S_ISLNK(mode):
            raise ValueError(f'symlink not allowed in delivery inventory: {p}')
        if stat.S_ISDIR(mode):
            continue
        if not stat.S_ISREG(mode):
            raise ValueError(f'not a regular file: {p}')
        result[p.relative_to(root).as_posix()] = {'bytes': p.stat().st_size, 'sha256': sha(p)}
    if not result:
        raise ValueError('empty component')
    return result


def validate(document):
    if document.get('schema') != SCHEMA or document.get('kind') not in ('app', 'system'):
        raise ValueError('unsupported schema/kind')
    for key in ('runtime_id', 'hardware_profile', 'provenance'):
        if not isinstance(document.get(key), str) or not document[key].strip():
            raise ValueError(f'missing {key}')
    files = document.get('files')
    if not isinstance(files, dict) or not files:
        raise ValueError('missing files')
    for name, entry in files.items():
        path = PurePosixPath(name)
        if path.is_absolute() or '..' in path.parts or str(path) != name or '\\' in name:
            raise ValueError('unsafe path')
        if document['kind'] == 'app' and name not in ('app/radio4g-ui', 'app/SHA256SUMS'):
            raise ValueError('app-only v1 permits only the executable and its checksum')
        if not isinstance(entry.get('bytes'), int) or entry['bytes'] < 0:
            raise ValueError('invalid size')
        digest = entry.get('sha256', '')
        if len(digest) != 64 or any(c not in '0123456789abcdef' for c in digest):
            raise ValueError('invalid digest')
    return document


def verify(document, root, runtime_id, hardware_profile):
    validate(document)
    if document['runtime_id'] != runtime_id or document['hardware_profile'] != hardware_profile:
        raise ValueError('runtime/hardware mismatch')
    if inventory(root) != document['files']:
        raise ValueError('payload changed, missing or unexpected files')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=('create', 'verify'))
    parser.add_argument('--root', type=Path, required=True)
    parser.add_argument('--manifest', type=Path, required=True)
    parser.add_argument('--runtime-id', required=True)
    parser.add_argument('--hardware-profile', required=True)
    parser.add_argument('--kind', choices=('app', 'system'))
    parser.add_argument('--provenance')
    args = parser.parse_args()
    if args.action == 'create':
        if args.root.resolve() in args.manifest.resolve().parents:
            parser.error('manifest must be outside component tree')
        document = validate(dict(schema=SCHEMA, kind=args.kind, runtime_id=args.runtime_id,
                                 hardware_profile=args.hardware_profile, provenance=args.provenance,
                                 files=inventory(args.root)))
        with args.manifest.open('x') as f:
            json.dump(document, f, indent=2, sort_keys=True); f.write('\n')
    else:
        verify(json.loads(args.manifest.read_text()), args.root, args.runtime_id, args.hardware_profile)


if __name__ == '__main__':
    main()
