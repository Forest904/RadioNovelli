import copy
from pathlib import Path
import tempfile
import unittest
import manifest


class Manifest(unittest.TestCase):
    def test_component_and_faults(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp); (root / 'app').mkdir()
            binary = root / 'app/radio4g-ui'; binary.write_bytes(b'fixture')
            doc = dict(schema=manifest.SCHEMA, kind='app', runtime_id='runtime-fixture',
                       hardware_profile='profile-fixture', provenance='unit-test',
                       files=manifest.inventory(root))
            manifest.verify(doc, root, 'runtime-fixture', 'profile-fixture')
            for runtime, profile in [('wrong', 'profile-fixture'), ('runtime-fixture', 'wrong')]:
                with self.assertRaises(ValueError): manifest.verify(doc, root, runtime, profile)
            binary.write_bytes(b'corrupt')
            with self.assertRaises(ValueError): manifest.verify(doc, root, 'runtime-fixture', 'profile-fixture')
            binary.write_bytes(b'fixture'); (root / 'unexpected').touch()
            with self.assertRaises(ValueError): manifest.verify(doc, root, 'runtime-fixture', 'profile-fixture')
            (root / 'unexpected').unlink()
            for path in ['../escape', '/absolute', 'system/zImage', 'app/../system/x', 'app/zImage', 'app/install.sh']:
                bad = copy.deepcopy(doc); bad['files'][path] = next(iter(doc['files'].values()))
                with self.assertRaises(ValueError): manifest.validate(bad)
            (root / 'link').symlink_to(binary)
            with self.assertRaises(ValueError): manifest.inventory(root)


if __name__ == '__main__':
    unittest.main()
