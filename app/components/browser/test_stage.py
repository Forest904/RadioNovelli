"""Exercise the r8 staging extension with fake devices/mounts and real files."""
import importlib.util
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

SOURCE = Path(__file__).resolve().parents[2]


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


base = load('r8_stage_base', SOURCE / 'tests/integration/stage_v1_test.py')
pack = load('r8_stage_pack', SOURCE / 'components/browser/package-r8.py')
RUNTIME = b'fixture-runtime-squashfs'


class BrowserStageTest(base.StageTest):
    def setUp(self):
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory)
            (source / 'packaging/persistent').mkdir(parents=True)
            (source / 'packaging/persistent/stage-v1.sh').write_text(pack.stage_template(pack.sha(RUNTIME)))
            with patch.object(base, 'SOURCE', source):
                super().setUp()
        (self.payload / 'browser').mkdir()
        (self.payload / 'browser/runtime.squashfs').write_bytes(RUNTIME)
        with (self.payload / 'SHA256SUMS').open('a') as manifest:
            manifest.write(f'{pack.sha(RUNTIME)}  browser/runtime.squashfs\n')

    def test_stage_preserves_old_boot_and_is_not_activation(self):
        super().test_stage_preserves_old_boot_and_is_not_activation()
        self.assertEqual((self.root / 'persist/bundles/p4-test/browser/runtime.squashfs').read_bytes(), RUNTIME)

    def test_browser_corrupt_no_remount(self):
        (self.payload / 'browser/runtime.squashfs').write_bytes(b'corrupt')
        self.assertNotEqual(self.run_stage().returncode, 0)
        self.assertFalse((self.root / 'calls').exists())

    def test_insufficient_space_no_remount(self):
        (self.root / 'bin/df').write_text('#!/bin/sh\necho header; echo "disk 999999 999999 0 100% target"\n')
        self.assertNotEqual(self.run_stage().returncode, 0)
        self.assertFalse((self.root / 'calls').exists())

    def test_external_runtime_corruption_rejected_before_remount(self):
        manifest = self.payload / 'SHA256SUMS'
        manifest.write_text(''.join(line for line in manifest.read_text().splitlines(True)
                                   if 'runtime.squashfs' not in line))
        (self.payload / 'browser/runtime.squashfs').write_bytes(b'corrupt-external')
        self.assertNotEqual(self.run_stage().returncode, 0)
        self.assertFalse((self.root / 'calls').exists())

    def test_external_runtime_missing_rejected_before_remount(self):
        (self.payload / 'browser/runtime.squashfs').unlink()
        self.assertNotEqual(self.run_stage().returncode, 0)
        self.assertFalse((self.root / 'calls').exists())

    def test_installed_runtime_reused_without_copy(self):
        manifest=self.payload/'SHA256SUMS'
        manifest.write_text(''.join(line for line in manifest.read_text().splitlines(True)
                                   if 'runtime.squashfs' not in line))
        (self.payload/'browser/runtime.squashfs').unlink()
        installed=self.root/'persist/bundles/p4-dfda89df0e10fa3c/browser/runtime.squashfs'
        installed.parent.mkdir(parents=True)
        installed.write_bytes(RUNTIME)
        result=self.run_stage()
        self.assertEqual(result.returncode,0,result.stdout+result.stderr)
        linked=self.root/'persist/bundles/p4-test/browser/runtime.squashfs'
        self.assertEqual(linked.stat().st_ino,installed.stat().st_ino)
        self.assertEqual(installed.read_bytes(),RUNTIME)

    def test_corrupt_installed_runtime_rejected(self):
        manifest=self.payload/'SHA256SUMS'
        manifest.write_text(''.join(line for line in manifest.read_text().splitlines(True)
                                   if 'runtime.squashfs' not in line))
        (self.payload/'browser/runtime.squashfs').unlink()
        installed=self.root/'persist/bundles/p4-dfda89df0e10fa3c/browser/runtime.squashfs'
        installed.parent.mkdir(parents=True);installed.write_bytes(b'corrupt')
        self.assertNotEqual(self.run_stage().returncode,0)
        self.assertFalse((self.root/'calls').exists())

    def test_browser_image_is_in_space_budget(self):
        du = self.root / 'bin/du'
        du.write_text('#!/bin/sh\nfor path do case "$path" in */browser) echo "10000 $path";; *) echo "1 $path";; esac; done\n')
        du.chmod(0o755)
        df = self.root / 'bin/df'
        df.write_text('#!/bin/sh\necho header; echo "disk 999999 0 20000 0% target"\n')
        df.chmod(0o755)
        self.assertNotEqual(self.run_stage().returncode, 0)
        self.assertFalse((self.root / 'calls').exists())


if __name__ == '__main__':
    unittest.main()
