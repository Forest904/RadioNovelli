"""Host filesystem transaction/fault tests. No block devices or radio."""
import copy
import fcntl
import hashlib
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
from manager import Store, COMPONENTS, DATA_STORES, encode, digest
from layout import propose, budget
from audit_plan import assess
from layout import CID, P4_UUID, P10_UUID

IDENTITY = {'cid': 'test-cid', 'p4_uuid': 'test-p4', 'p10_uuid': 'test-p10'}


class Releases(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.base = Path(self.temp.name)
        self.store = Store(self.base / 'store')
        self.store.initialize(IDENTITY, 'legacy-350m')

    def tearDown(self): self.temp.cleanup()

    def fixture(self, rid, runtime='same-runtime'):
        folder = self.base / rid; folder.mkdir()
        sources = {}; components = {}
        for name in COMPONENTS:
            path = folder / name; path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes((runtime if name.startswith('browser/') else rid + name).encode())
            sources[name] = str(path)
            components[name] = {'sha256': digest(path), 'bytes': path.stat().st_size}
        return {'schema': 1, 'id': rid, 'identity': IDENTITY, 'layout': 'legacy-350m',
                'browser_api': 'radio4g-browser-v2', 'components': components}, sources

    def add(self, rid, promote=True, runtime='same-runtime'):
        m, src = self.fixture(rid, runtime)
        self.store.stage(m, src)
        if promote: self.store.transition('promote', 'a' * 64)
        return m

    def state(self): return json.loads((self.store.root / 'state.json').read_text())

    def versioned(self, rid, predecessor=None, wifi_write=1, wifi_reads=(1,)):
        manifest, sources = self.fixture(rid)
        manifest['schema'] = 2
        manifest['predecessor'] = predecessor
        manifest['data'] = {name: {'reads': [1], 'writes': 1} for name in DATA_STORES}
        manifest['data']['wifi'] = {'reads': list(wifi_reads), 'writes': wifi_write}
        manifest['system'] = {name: manifest['components']['boot/' + name]['sha256']
                              for name in ('zImage', 'board.dtb', 'initramfs.cpio.gz')}
        return manifest, sources

    def test_versioned_predecessor_and_rollback_data_contract(self):
        first, sources = self.versioned('first')
        self.store.stage(first, sources)
        self.store.transition('promote', 'a' * 64)
        second, sources = self.versioned('second', 'first', wifi_write=2, wifi_reads=(1, 2))
        before = self.state()
        with self.assertRaisesRegex(ValueError, 'Data format incompatible'):
            self.store.stage(second, sources)
        self.assertEqual(self.state(), before)
        with self.assertRaisesRegex(ValueError, 'Predecessor mismatch'):
            wrong = copy.deepcopy(second); wrong['predecessor'] = 'other'
            self.store.stage(wrong, sources)
        compatible, sources = self.versioned('compatible', 'first')
        self.store.stage(compatible, sources)
        self.store.transition('promote', 'b' * 64)
        self.store.transition('rollback')
        self.assertEqual(self.state()['active'], 'first')

    def test_three_releases_and_shared_runtime(self):
        self.add('z-old'); self.add('a-current'); self.add('b-candidate', False)
        state = self.state()
        self.assertEqual([state[k] for k in ('active','previous','candidate')],
                         ['a-current','z-old','b-candidate'])
        self.assertEqual(len(list((self.store.root/'objects').iterdir())), 13)
        self.store.transition('rollback')
        self.assertEqual(self.state()['active'], 'z-old')
        self.assertEqual(self.state()['candidate'], 'b-candidate')
        self.store.export('a-current', self.base/'export')
        self.assertTrue((self.base/'export/OFFLINE-NOT-BOOTABLE').exists())

    def test_retention_and_pins_gc(self):
        self.add('r0'); self.store.pin('r0')
        for rid in ('r1','r2','r3'): self.add(rid)
        self.add('r4', False, runtime='new-runtime')
        with self.store.locked() as state: plan = self.store.gc_plan(state)
        self.assertEqual(plan['keep'], ['r0','r2','r3','r4'])
        self.assertEqual(plan['releases'], ['r1'])
        self.store.collect(plan['approval_sha256'])
        for rid in ('r0','r2','r3','r4'):
            self.store.verify_release(rid, self.state())
        self.assertNotIn('r1', self.state()['releases'])

    def test_minimum_three_even_without_candidate(self):
        for rid in ('z','y','x','w'): self.add(rid)
        with self.store.locked() as state: plan = self.store.gc_plan(state)
        self.assertEqual(plan['keep'], ['w','x','y'])

    def test_crash_stage_boundaries_and_retry(self):
        self.add('safe')
        for point in ('after-objects','after-manifest','before-state'):
            rid = point.replace('after-', 'new-')
            m, src = self.fixture(rid)
            before = self.state()
            with patch.dict(os.environ, RADIO_RELEASE_TEST_FAILPOINT=point):
                with self.assertRaises(RuntimeError): self.store.stage(m, src)
            self.assertEqual(self.state(), before)
            self.store.verify_release('safe', before)
            self.store.stage(m, src)
            self.store.transition('reject')

    def test_identity_layout_api_path_and_hash_rejected(self):
        m, src = self.fixture('bad')
        for key, value in [('identity', {}), ('layout','proposed-1gib'),
                           ('browser_api','radio4g-browser-v1'), ('id','../escape')]:
            bad = copy.deepcopy(m); bad[key] = value
            with self.assertRaises(ValueError): self.store.stage(bad, src)
        Path(src['app/radio4g-ui']).write_bytes(b'corrupt')
        with self.assertRaises(ValueError): self.store.stage(m, src)
        self.assertEqual(self.state()['generation'], 0)

    def test_no_space_no_publication(self):
        m, src = self.fixture('large')
        usage = type('Usage', (), {'free': 1})()
        with patch('manager.shutil.disk_usage', return_value=usage):
            with self.assertRaises(ValueError): self.store.stage(m, src)
        self.assertFalse(list((self.store.root/'objects').iterdir()))

    def test_corruption_blocks_rollback_and_gc(self):
        m = self.add('old'); self.add('current')
        path = self.store.root/'objects'/m['components']['app/radio4g-ui']['sha256']
        path.chmod(0o644); path.write_bytes(b'corrupted')
        before = self.state()
        with self.assertRaises(ValueError): self.store.transition('rollback')
        with self.store.locked() as state:
            with self.assertRaises(ValueError): self.store.gc_plan(state)
        self.assertEqual(self.state(), before)

    def test_candidate_not_overwritten_and_receipt_required(self):
        self.add('first', False)
        m, src = self.fixture('second')
        with self.assertRaises(ValueError): self.store.stage(m, src)
        with self.assertRaises(ValueError): self.store.transition('promote')
        self.assertEqual(self.state()['candidate'], 'first')

    def test_lock_and_symlink_fail_closed(self):
        fd = os.open(self.store.root/'.lock', os.O_CREAT|os.O_RDWR, 0o600)
        try:
            fcntl.flock(fd, fcntl.LOCK_EX|fcntl.LOCK_NB)
            with self.assertRaises(BlockingIOError):
                with self.store.locked(): pass
        finally: os.close(fd)
        (self.base/'link').symlink_to(self.store.root)
        with self.assertRaises(ValueError): Store(self.base/'link')

    def test_stale_gc_plan(self):
        for rid in ('r0','r1','r2','r3'): self.add(rid)
        with self.store.locked() as state: plan = self.store.gc_plan(state)
        self.store.pin('r0')
        with self.assertRaises(ValueError): self.store.collect(plan['approval_sha256'])

    def test_gc_interruption_preserves_all_reachable_objects(self):
        for rid in ('r0','r1','r2','r3'): self.add(rid)
        with self.store.locked() as state: plan = self.store.gc_plan(state)
        with patch.dict(os.environ, RADIO_RELEASE_TEST_FAILPOINT='gc-after-state'):
            with self.assertRaises(RuntimeError): self.store.collect(plan['approval_sha256'])
        for rid in self.state()['releases']: self.store.verify_release(rid, self.state())
        with self.store.locked() as state: retry = self.store.gc_plan(state)
        self.store.collect(retry['approval_sha256'])

    def test_layout_arithmetic(self):
        for size in (1024,2048):
            p = propose(size); new = p['proposed']
            self.assertEqual(new['p10']['start'] + new['p10']['sectors'] + 8192, new['p4']['start'])
            self.assertEqual(sum(new['p4'].values()),14880768)
            self.assertEqual(new['p10']['sectors']*512,size*1024**2)
            self.assertFalse(p['automatic_resize'])
        self.assertEqual(budget()['max_distinct_runtimes_during_update'],4)
        self.assertFalse(budget()['fits_1gib_raw'])

    def test_disk_audit_planner(self):
        # Synthetic table only: no assertion about actual p2/EBR layout.
        audit={'cid':CID,'sector_bytes':512,'disk_sectors':16000000,
               'table_type':'dos','evidence_sha256':'b'*64,'p4_used_bytes':100000000,
               'partitions':[
                   {'number':2,'start':4096,'sectors':3989504-4096,'kind':'extended'},
                   {'number':4,'start':3997696,'sectors':10883072,'kind':'data','uuid':P4_UUID},
                   {'number':10,'start':3272704,'sectors':716800,'kind':'data','uuid':P10_UUID}]}
        result=assess(audit,2048)
        self.assertTrue(result['requires_container_end_review'])
        self.assertFalse(result['execution_authorized'])
        for field,value in [('cid','wrong'),('sector_bytes',4096),('p4_used_bytes',9*1024**3)]:
            bad=copy.deepcopy(audit);bad[field]=value
            with self.assertRaises(ValueError): assess(bad,2048)
        bad=copy.deepcopy(audit);bad['partitions'][2]['start']+=1
        with self.assertRaises(ValueError): assess(bad,2048)
        bad=copy.deepcopy(audit);bad['partitions'].append(dict(bad['partitions'][2]))
        with self.assertRaises(ValueError): assess(bad,2048)

    def test_export_cannot_modify_store(self):
        self.add('r0')
        with self.assertRaises(ValueError): self.store.export('r0',self.store.root/'objects/export')


if __name__ == '__main__': unittest.main()
