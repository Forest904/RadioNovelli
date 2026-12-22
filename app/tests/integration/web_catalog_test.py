import importlib.util
import json
from pathlib import Path
import tempfile
import unittest

spec = importlib.util.spec_from_file_location('compiler', Path(__file__).parents[2] / 'scripts/build/compile-web-catalog.py')
compiler = importlib.util.module_from_spec(spec)
spec.loader.exec_module(compiler)


class CatalogTest(unittest.TestCase):
    def test_validation_and_duplicates(self):
        base = dict(countrycode='IT', name='Radio', stationuuid='a', url='https://example.com/a')
        rows = [None, 5, {}, base, dict(base, stationuuid='b'),
                dict(base, url='https://example.com/b'), dict(base, stationuuid='c', url=3),
                dict(base, stationuuid='d', name=None), dict(base, stationuuid='e', url='file:///tmp/a'),
                dict(base, stationuuid='f', url='https://user:pass@example.com/a'),
                dict(base, stationuuid='g', countrycode='GB')]
        self.assertEqual(len(compiler.prepare.normalize(rows)), 1)
        with self.assertRaises(ValueError):
            compiler.prepare.normalize({})

    def test_region_is_not_roma_and_no_device_verification(self):
        with tempfile.TemporaryDirectory() as directory:
            source, roma = Path(directory)/'source.json', Path(directory)/'roma.json'
            source.write_text(json.dumps([dict(countrycode='IT', name='Radio\nTest',
                stationuuid='a', url='https://example.com/a', state='Roma', device_verified=True)]))
            roma.write_text(json.dumps(dict(schema_version=1, stations=[])))
            data, digest = compiler.compile_catalog(source, roma)
            self.assertTrue(data.endswith(b'\t0\t0\n'))
            self.assertIn(b'Radio Test',data)
            self.assertEqual(len(digest),64)
            self.assertEqual(data,compiler.compile_catalog(source,roma)[0])


if __name__ == '__main__':
    unittest.main()
