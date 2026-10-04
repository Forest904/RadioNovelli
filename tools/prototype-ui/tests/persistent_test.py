"""Host contract tests: real file/hash/rename operations, simulated mount/GPIO.

No block device access. Live filesystem durability and GPIO remain separate gates.
"""
import hashlib
import os
import re
from pathlib import Path
import subprocess
import tempfile
import unittest

SOURCE = Path(__file__).resolve().parents[1] / 'persistent/app.sh'


class PersistenceTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)
        for name in ('persist/app/releases/old', 'run', 'tmp', 'proc/sys/kernel', 'sys/kernel/debug', 'bin'):
            (self.root / name).mkdir(parents=True, exist_ok=True)
        (self.root / 'proc/sys/kernel/tainted').write_text('0\n')
        self.gpio = self.root / 'sys/kernel/debug/gpio'
        self.gpio.write_text('ram-amp_unmute out lo\nram-amp_fault out hi\nram-amp_power out lo\nram-dab_power out lo\n')
        self.app = self.root / 'persist/app'
        (self.app / 'releases/old/radio4g-ui').write_bytes(b'old executable')
        oldhash = hashlib.sha256(b'old executable').hexdigest()
        (self.app / 'releases/old/SHA256SUMS').write_text(f'{oldhash}  radio4g-ui\n')
        (self.app / 'current').symlink_to('releases/old')
        for name, body in [('pidof', 'echo 123'), ('mount', 'echo "$*" >> "$TEST_MOUNTS"'), ('umount', 'echo "umount $*" >> "$TEST_MOUNTS"'), ('sync', ':')]:
            p = self.root / 'bin' / name
            p.write_text('#!/bin/sh\n' + body + '\n')
            p.chmod(0o755)
        code = SOURCE.read_text()
        code = re.sub(r'(?<![a-z])/(?:persist|run|proc|sys|tmp)(?=/|\b)',
                      lambda m: str(self.root) + m[0], code)
        self.script = self.root / 'service'
        self.script.write_text(code)
        self.script.chmod(0o755)
        self.env = dict(os.environ, PATH=f'{self.root}/bin:' + os.environ['PATH'], TEST_MOUNTS=str(self.root / 'mounts'))
        self.new = self.root / 'tmp/new-app'
        self.new.write_bytes(b'new executable')
        self.sha = hashlib.sha256(self.new.read_bytes()).hexdigest()

    def tearDown(self):
        self.tmp.cleanup()

    def run_service(self, *args):
        return subprocess.run([str(self.script), *map(str, args)], env=self.env, capture_output=True, text=True)

    def test_update_and_rollback(self):
        result = self.run_service('update', self.new, self.sha)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(os.readlink(self.app / 'current'), f'releases/{self.sha}')
        self.assertEqual(os.readlink(self.app / 'previous'), 'releases/old')
        self.assertEqual((self.app / 'current/radio4g-ui').read_bytes(), b'new executable')
        self.assertIn('remount,ro', (self.root / 'mounts').read_text())
        result = self.run_service('rollback')
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(os.readlink(self.app / 'current'), 'releases/old')

    def test_bad_hash_no_write(self):
        self.assertNotEqual(self.run_service('update', self.new, '0' * 64).returncode, 0)
        self.assertFalse((self.root / 'mounts').exists())
        self.assertEqual(os.readlink(self.app / 'current'), 'releases/old')

    def test_unsafe_gpio_no_write(self):
        self.gpio.write_text('ram-amp_power out hi\n')
        self.assertNotEqual(self.run_service('update', self.new, self.sha).returncode, 0)
        self.assertFalse((self.root / 'mounts').exists())

    def test_stale_lock_no_write(self):
        (self.root / 'run/radio4g-ui.lock').mkdir()
        self.assertNotEqual(self.run_service('update', self.new, self.sha).returncode, 0)
        self.assertFalse((self.root / 'mounts').exists())

    def test_corrupt_rollback_no_write(self):
        (self.app / 'previous').symlink_to('releases/old')
        (self.app / 'releases/old/radio4g-ui').write_bytes(b'corrupted')
        self.assertNotEqual(self.run_service('rollback').returncode, 0)
        self.assertFalse((self.root / 'mounts').exists())


if __name__ == '__main__':
    unittest.main()
