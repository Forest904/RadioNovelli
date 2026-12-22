"""Fetch hash-pinned public CA data on the build host, never on the radio."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('directory', type=Path)
args = parser.parse_args()
assets = json.loads(Path(__file__).with_name('trust-assets.json').read_text())
for name, asset in assets.items():
    path = args.directory / name
    if not path.exists():
        partial = path.with_suffix(path.suffix + '.partial')
        subprocess.run(['curl', '--fail', '--location', '--retry', '3',
                        '--output', str(partial), asset['url']], check=True)
        if hashlib.sha256(partial.read_bytes()).hexdigest() != asset['sha256']:
            raise ValueError('Downloaded trust asset differs: ' + name)
        partial.replace(path)
    if hashlib.sha256(path.read_bytes()).hexdigest() != asset['sha256']:
        raise ValueError('Cached trust asset differs: ' + name)
print('PASS: pinned public trust data and MPL-2.0 license')
