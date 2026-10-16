"""Prepare a private serial-transfer archive; does not connect to the radio."""
import argparse
import hashlib
import io
from pathlib import Path
import re
import subprocess
import tarfile
import tempfile

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--id', required=True)
p.add_argument('--ca', type=Path, required=True)
p.add_argument('--client', type=Path)
p.add_argument('--key', type=Path, help='Unencrypted PEM private key; encrypted input must be converted privately first')
p.add_argument('--validator', type=Path, required=True, help='r7 ARM radio4g-wifi-certificates')
p.add_argument('--output', type=Path, required=True, help='New private directory under firmware/')
a = p.parse_args()
repo = Path(__file__).resolve().parents[3]
assert re.fullmatch('[a-z0-9_-]{1,32}', a.id), 'Invalid certificate ID'
assert bool(a.client) == bool(a.key), 'Client certificate and private key are a pair'
assert a.output.resolve().is_relative_to((repo/'firmware').resolve()), 'Private output must stay under firmware/'
with tempfile.TemporaryDirectory(prefix='radio4g-cert-') as temporary:
    stage = Path(temporary)
    files = {'ca.pem': a.ca}
    if a.client:
        files.update({'client.pem': a.client, 'key.pem': a.key})
    for name, source in files.items():
        data = source.read_bytes()
        assert 0 < len(data) <= 65536, 'PEM size limit'
        (stage/name).write_bytes(data); (stage/name).chmod(0o600)
    subprocess.run(['qemu-arm', str(a.validator), '--check', a.id, str(stage)], check=True)
    a.output.mkdir(parents=True, mode=0o700, exist_ok=False)
    archive_path = a.output/'certificates.tar'
    with tarfile.open(archive_path, 'w', format=tarfile.USTAR_FORMAT) as archive:
        for directory in ('radio4g-wifi-import', 'radio4g-wifi-import/'+a.id):
            info=tarfile.TarInfo(directory); info.type=tarfile.DIRTYPE; info.mode=0o700; archive.addfile(info)
        for name in files:
            data=(stage/name).read_bytes()
            info=tarfile.TarInfo('radio4g-wifi-import/'+a.id+'/'+name); info.mode=0o600; info.size=len(data)
            archive.addfile(info, io.BytesIO(data))
    archive_path.chmod(0o600)
    digest=hashlib.sha256(archive_path.read_bytes()).hexdigest()
    (a.output/'SHA256SUMS').write_text(digest+'  certificates.tar\n')
    commands = f'''# Transfer certificates.tar privately to /run/certificates.tar. Do not echo PEM or keys.
echo '{digest}  /run/certificates.tar' | sha256sum -c - &&
tar -xf /run/certificates.tar -C /run &&
radio4g-wifi-certificates --import {a.id} /run/radio4g-wifi-import/{a.id}
# Confirm exit status 0 before selecting this ID in Enterprise settings.
# Cleanup volatile transfer after success or failure:
rm -f /run/certificates.tar
'''
    commands += ''.join(f'rm -f /run/radio4g-wifi-import/{a.id}/{name}\n' for name in files)
    commands += f'rmdir /run/radio4g-wifi-import/{a.id}\n'
    (a.output/'import.txt').write_text(commands)
print('Private archive prepared; import is not executed.')
