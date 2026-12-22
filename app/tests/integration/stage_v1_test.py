"""Exercise staging on temporary files with simulated mount and device identity."""
import hashlib
import os
from pathlib import Path
import re
import subprocess
import tempfile
import unittest

SOURCE = Path(__file__).resolve().parents[2]
sha = lambda b: hashlib.sha256(b).hexdigest()


class StageTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        for name in ('tmp/payload/system', 'tmp/payload/app', 'proc/sys/kernel',
                     'sys/class/block/mmcblk2/device', 'sys/class/block/mmcblk2p4',
                     'sys/class/block/mmcblk2p10', 'persist/bundles/old/boot',
                     'persist/app/current', 'run', 'bin'):
            (self.root / name).mkdir(parents=True)
        self.cid = self.root / 'sys/class/block/mmcblk2/device/cid'
        self.cid.write_text('c' * 32)
        for part, start, size in ((4, 3997696, 10883072), (10, 3272704, 716800)):
            for key, value in (('start', start), ('size', size)):
                (self.root / f'sys/class/block/mmcblk2p{part}/{key}').write_text(str(value))
        (self.root / 'proc/sys/kernel/tainted').write_text('0')
        (self.root / 'proc/mounts').write_text(
            f'/dev/mmcblk2p10 {self.root}/persist ext4 ro,nosuid,nodev 0 0\n'
            f'/dev/mmcblk2p4 /data ext4 ro,nosuid,nodev 0 0\n')
        (self.root / 'persist/radio4g-layout').write_text('radio4g-u28a-v1')
        (self.root / 'persist/app/current/radio4g-ui').write_bytes(b'old-app')
        self.payload = self.root / 'tmp/payload'
        old, new = [], []
        for name in ('zImage', 'board.dtb', 'initramfs.cpio.gz'):
            (self.root / 'persist/bundles/old/boot' / name).write_bytes(b'old-' + name.encode())
            data = b'new-' + name.encode()
            (self.payload / 'system' / name).write_bytes(data)
            old.append(f"echo '{sha(b'old-' + name.encode())}  /persist/bundles/old/boot/{name}' | sha256sum -c -")
            new.append(f'echo "{sha(data)}  $dest/boot/{name}" | sha256sum -c -')
        apphash = sha(b'new-app')
        (self.payload / 'app/radio4g-ui').write_bytes(b'new-app')
        (self.payload / 'app/SHA256SUMS').write_text(f'{apphash}  radio4g-ui\n')
        (self.payload / 'SHA256SUMS').write_text(''.join(
            f'{sha(p.read_bytes())}  {p.relative_to(self.payload)}\n'
            for p in sorted(self.payload.rglob('*')) if p.is_file()))
        code = (SOURCE / 'packaging/persistent/stage-v1.sh').read_text()
        for key, value in {'CID': 'c'*32, 'P4_UUID': 'current-p4', 'BUNDLE': 'p4-test',
                           'APP_SHA': apphash, 'OLD_BOOT': '/bundles/old/boot',
                           'OLD_APP_SHA': sha(b'old-app'), 'OLD_CHECKS': '\n'.join(old),
                           'NEW_CHECKS': '\n'.join(new)}.items():
            code = code.replace('@' + key + '@', value)
        code = re.sub(r'(?<![a-z])/(?:persist|run|proc|sys|tmp)(?=/|\b)',
                      lambda m: str(self.root) + m[0], code)
        self.script = self.root / 'stage.sh'
        self.script.write_text(code)
        for name, body in {
            'blkid': 'case "$1" in *p4) echo \'UUID="current-p4"\';; *) echo \'UUID="0d52e73e-cf1f-43d0-a574-ae29aab6fb90"\';; esac',
            'mount': 'echo "mount $*" >> "$CALLS"',
            'sync': 'echo sync >> "$CALLS"',
            'radio4g-app': 'echo "app $*" >> "$CALLS"',
            'df': 'echo header; echo "disk 999999 0 999999 0% target"',
        }.items():
            path = self.root / 'bin' / name
            path.write_text('#!/bin/sh\n' + body + '\n'); path.chmod(0o755)
        self.env = dict(os.environ, PATH=f'{self.root}/bin:' + os.environ['PATH'], CALLS=str(self.root/'calls'))

    def tearDown(self):
        self.temp.cleanup()

    def run_stage(self):
        return subprocess.run(['sh', self.script, self.payload], env=self.env, capture_output=True, text=True)

    def test_stage_preserves_old_boot_and_is_not_activation(self):
        result = self.run_stage()
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertEqual((self.root/'persist/bundles/old/boot/zImage').read_bytes(), b'old-zImage')
        self.assertEqual((self.root/'persist/bundles/p4-test/app/current/radio4g-ui').read_bytes(), b'new-app')
        self.assertIn('selection=unchanged', result.stdout)
        self.assertIn('remount,ro', (self.root/'calls').read_text())

    def test_wrong_identity_no_remount(self):
        self.cid.write_text('d'*32)
        self.assertNotEqual(self.run_stage().returncode, 0)
        self.assertFalse((self.root/'calls').exists())

    def test_corrupt_payload_no_remount(self):
        (self.payload/'system/zImage').write_bytes(b'corrupt')
        self.assertNotEqual(self.run_stage().returncode, 0)
        self.assertFalse((self.root/'calls').exists())

    def test_copy_failure_returns_readonly_without_promotion(self):
        cp = self.root/'bin/cp'; cp.write_text('#!/bin/sh\nexit 1\n'); cp.chmod(0o755)
        self.assertNotEqual(self.run_stage().returncode, 0)
        self.assertIn('remount,ro', (self.root/'calls').read_text())
        self.assertFalse((self.root/'persist/bundles/p4-test').exists())


if __name__ == '__main__':
    unittest.main()

