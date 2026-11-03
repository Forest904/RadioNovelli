"""Extract and verify one base64 backup from a captured COM8 rx.bin."""
import argparse
import base64
import hashlib
import os
from pathlib import Path
import re


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('capture', type=Path)
    parser.add_argument('token')
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    token = args.token.encode('ascii')
    begin = b'P4_BACKUP_BEGIN_' + token
    end = b'P4_BACKUP_END_' + token
    state = 'seek'
    expected_hash = None
    expected_size = None
    digest = hashlib.sha256()
    size = 0
    temp = args.output.with_name(args.output.name + '.partial')
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.capture.open('rb') as source, temp.open('xb') as target:
        for raw in source:
            line = raw.strip()
            if state == 'seek':
                # The target shell can print its prompt before the begin marker.
                if line.endswith(begin):
                    state = 'hash'
                continue
            if state == 'hash':
                match = re.fullmatch(rb'([0-9a-f]{64})  /tmp/[A-Za-z0-9._-]+', line)
                if not match:
                    raise ValueError('missing backup SHA-256')
                expected_hash = match.group(1).decode()
                state = 'size'
                continue
            if state == 'size':
                if not re.fullmatch(rb'[0-9]+', line):
                    raise ValueError('missing backup length')
                expected_size = int(line)
                state = 'payload'
                continue
            if state == 'payload':
                if line == end:
                    state = 'done'
                    break
                if not re.fullmatch(rb'[A-Za-z0-9+/]+={0,2}', line):
                    raise ValueError('invalid base64 payload')
                chunk = base64.b64decode(line, validate=True)
                target.write(chunk)
                digest.update(chunk)
                size += len(chunk)
    if state != 'done' or size != expected_size or digest.hexdigest() != expected_hash:
        raise ValueError(f'backup incomplete or mismatched: state={state} bytes={size}/{expected_size} sha256={digest.hexdigest()}/{expected_hash}')
    os.replace(temp, args.output)
    print(f'{args.output}: {size} bytes SHA-256 {expected_hash}')


if __name__ == '__main__':
    main()
