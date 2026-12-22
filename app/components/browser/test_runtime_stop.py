"""Run runtime stop with mount/loop/launcher faults, without block devices."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest


class RuntimeStop(unittest.TestCase):
    def run_case(self, fault):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            mounts = root / 'mounts'
            backing = root / 'sys/class/block/loop7/loop/backing_file'
            backing.parent.mkdir(parents=True)
            backing.write_text('/persist/bundles/p4-test/browser/runtime.squashfs')
            mounts.write_text('/dev/loop7 /opt/radio4g-browser squashfs ro 0 0\n')
            script = root / 'runtime'
            script.write_text(Path(__file__).with_name('runtime.sh').read_text()
                              .replace('/proc/mounts', str(mounts))
                              .replace('/sys/class/block', str(root / 'sys/class/block')))
            launcher = root / 'radio4g-browser-launch'
            launcher.write_text('#!/bin/sh\nexit ' + ('1' if fault == 'busy' else '0') + '\n')
            unmount = root / 'umount'
            unmount.write_text('#!/bin/sh\n' + ('exit 1\n' if fault == 'unmount' else
                f': > "{mounts}"\n' + (f'rm "{backing}"\n' if fault != 'loop' else '')))
            for path in (launcher, unmount):
                path.chmod(0o755)
            if fault == 'absent':
                mounts.write_text('')
                backing.unlink()
            result = subprocess.run(['sh', str(script), 'stop'], capture_output=True,
                                    text=True, env=dict(os.environ, PATH=str(root)+':'+os.environ['PATH']))
            self.assertEqual(result.returncode == 0, fault in ('ok', 'absent'), result.stderr)
            self.assertEqual('confirmed=1' in result.stdout, fault in ('ok', 'absent'))
            if fault in ('busy', 'unmount'):
                self.assertTrue(mounts.read_text())

    def test_faults(self):
        for fault in ('ok', 'absent', 'busy', 'unmount', 'loop'):
            with self.subTest(fault=fault):
                self.run_case(fault)


if __name__ == '__main__':
    unittest.main()
