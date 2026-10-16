"""Offline ARM supplicant config/control and certificate rejection tests. No RF."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile
import time

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--prefix', type=Path, required=True)
p.add_argument('--fixtures', type=Path, required=True)
p.add_argument('--certificates', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
a.output.mkdir(parents=True, exist_ok=True)
reports = {}
with tempfile.TemporaryDirectory(prefix='radio4g-wifi-r7-') as temporary:
    root = Path(temporary)
    for source in sorted(a.fixtures.glob('*.conf')):
        config = root / 'test.conf'
        config.write_text(source.read_text().replace('/run/radio4g-wifi/ctrl', str(root/'ctrl')))
        log = root / 'supplicant.log'
        with log.open('w') as output:
            child = subprocess.Popen(['qemu-arm', str(a.prefix/'bin/wpa_supplicant'),
                '-Dnone', '-ilo', '-c'+str(config)], stdout=output, stderr=output)
            try:
                command = ['qemu-arm', str(a.prefix/'bin/wpa_cli'), '-p'+str(root/'ctrl'), '-ilo']
                for _ in range(60):
                    if child.poll() is not None:
                        raise AssertionError(source.name + ': ' + log.read_text())
                    result = subprocess.run(command+['ping'], capture_output=True, text=True)
                    if 'PONG' in result.stdout:
                        break
                    time.sleep(.1)
                else:
                    raise AssertionError('control timeout: '+source.name)
                if source.name == 'escaped.conf':
                    identity = subprocess.check_output(command+['get_network', '0', 'identity'], text=True).strip()
                    assert identity == '"a"\\#b"', repr(identity)
                capabilities = {}
                for field in ('key_mgmt', 'eap', 'pairwise', 'group'):
                    result = subprocess.check_output(command+['get_capability', field], text=True).strip()
                    capabilities[field] = result
                reports[source.name] = {'configuration_accepted': True, 'capabilities': capabilities}
            finally:
                child.terminate()
                try:
                    child.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    child.kill(); child.wait()
        assert 'Failed to read or parse' not in log.read_text(), log.read_text()
    # Synthetic credentials never enter sources or the release bundle.
    cert = root/'cert'; cert.mkdir()
    def openssl(*args):
        subprocess.run(['openssl', *map(str,args)], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    openssl('req','-x509','-newkey','rsa:2048','-nodes','-days','2','-subj','/CN=Radio4G Test CA',
            '-addext','basicConstraints=critical,CA:TRUE','-keyout',root/'ca.key','-out',cert/'ca.pem')
    openssl('req','-newkey','rsa:2048','-nodes','-subj','/CN=Radio4G Test Client',
            '-keyout',cert/'key.pem','-out',root/'client.csr')
    openssl('x509','-req','-in',root/'client.csr','-CA',cert/'ca.pem','-CAkey',root/'ca.key',
            '-CAcreateserial','-days','1','-out',cert/'client.pem')
    def check(expected):
        result = subprocess.run(['qemu-arm', str(a.certificates), '--check','test-ca',str(cert)], capture_output=True)
        assert result.returncode==expected, result.stdout.decode()
    check(0)
    good_client=(cert/'client.pem').read_bytes()
    openssl('x509','-req','-in',root/'client.csr','-CA',cert/'ca.pem','-CAkey',root/'ca.key',
            '-CAcreateserial','-days','-1','-out',cert/'client.pem')
    check(1)
    (cert/'client.pem').write_bytes(good_client)
    good_key=(cert/'key.pem').read_bytes()
    openssl('genpkey','-algorithm','RSA','-pkeyopt','rsa_keygen_bits:2048','-out',cert/'key.pem')
    check(1)
    (cert/'key.pem').write_bytes(good_key)
    (cert/'ca.pem').write_text('invalid PEM\n'); check(1)
    (cert/'ca.pem').unlink(); (cert/'ca.pem').symlink_to(root/'ca.key'); check(1)
    reports['certificates'] = {'valid_client': 'pass', 'expired_client': 'rejected', 'wrong_key': 'rejected', 'bad_ca': 'rejected', 'symlink': 'rejected'}
reports['live_validated'] = False
(a.output/'wifi-runtime.json').write_text(json.dumps(reports,indent=2)+'\n')
print(json.dumps(reports,indent=2))
