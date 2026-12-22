"""Check cached Debian archives against the reviewed runtime version/hash lock."""
import argparse
import hashlib
import json
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--specs', action='store_true')
parser.add_argument('--archives', type=Path)
args = parser.parse_args()
packages = json.loads(Path(__file__).with_name('runtime-packages.json').read_text())
if args.specs:
    for package in packages:
        print(package['Package'] + '=' + package['Version'])
elif args.archives:
    for package in packages:
        path = args.archives / package['archive']
        if not path.is_file() or hashlib.sha256(path.read_bytes()).hexdigest() != package['sha256']:
            raise SystemExit('Missing or changed locked package: ' + path.name)
    actual = {p.name for p in args.archives.glob('*.deb')}
    if actual != {p['archive'] for p in packages}:
        raise SystemExit('Unexpected additional packages in runtime cache')
else:
    parser.error('--specs or --archives required')
