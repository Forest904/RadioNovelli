"""Host-only release store, prepared offline; no live boot/disk adapter.

Immutable hash-addressed objects; one atomic state file protects active,
previous, candidate and pinned recovery releases. No automatic deletion.
Run on Linux/WSL. Never run against /persist or a mounted radio filesystem.
"""
import argparse
import contextlib
import fcntl
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import stat
import tempfile

HASH = re.compile(r'[0-9a-f]{64}\Z')
ID = re.compile(r'[a-z0-9][a-z0-9-]{0,79}\Z')
COMPONENTS = {'boot/zImage', 'boot/board.dtb', 'boot/initramfs.cpio.gz',
              'app/radio4g-ui', 'browser/runtime.squashfs'}
DATA_STORES = {'preferences', 'wifi', 'bluetooth', 'fm-catalog', 'dab-catalog',
               'camera', 'microphone'}
MARKER = 'radio4g-offline-release-store-v1'


def encode(value):
    return (json.dumps(value, sort_keys=True, indent=2) + '\n').encode()


def digest(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for data in iter(lambda: stream.read(1024 * 1024), b''):
            h.update(data)
    return h.hexdigest()


def regular(path):
    if not stat.S_ISREG(path.lstat().st_mode):
        raise ValueError('Not a regular file: ' + str(path))


def syncdir(path):
    fd = os.open(path, os.O_RDONLY | os.O_DIRECTORY)
    try:
        os.fsync(fd)
    finally:
        os.close(fd)


def atomic(path, data):
    fd, temporary = tempfile.mkstemp(prefix='.pending-', dir=path.parent)
    try:
        with os.fdopen(fd, 'wb') as stream:
            stream.write(data)
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(temporary, path)
        syncdir(path.parent)
    finally:
        if os.path.exists(temporary):
            os.unlink(temporary)


def failpoint(name):
    # Tests inject exceptions at durable transaction boundaries, never power loss.
    if os.environ.get('RADIO_RELEASE_TEST_FAILPOINT') == name:
        raise RuntimeError('Injected failure at ' + name)


class Store:
    def __init__(self, root):
        supplied = Path(root).absolute()
        if any(p.is_symlink() for p in (supplied, *supplied.parents)):
            raise ValueError('Symlink store path')
        self.root = supplied.resolve()
        if any(self.root == Path(p) or Path(p) in self.root.parents
               for p in ('/dev', '/sys', '/proc', '/persist', '/data')):
            raise ValueError('Host workspace required')
        if Path('/sys/class/block/mmcblk2/device/cid').exists():
            raise ValueError('Radio execution unsupported; host-only tool')

    def initialize(self, identity, layout, reserve=128 * 1024**2):
        if self.root.exists():
            raise ValueError('Store must be new')
        if not isinstance(identity, dict) or set(identity) != {'cid', 'p4_uuid', 'p10_uuid'}:
            raise ValueError('Explicit device identity required')
        if layout not in ('legacy-350m', 'proposed-1gib', 'proposed-2gib', 'proposed-2p5gib') or reserve < 16 * 1024**2:
            raise ValueError('Invalid layout or reserve')
        self.root.mkdir(parents=True)
        for name in ('objects', 'releases', 'trash'):
            (self.root / name).mkdir()
        atomic(self.root / 'marker', MARKER.encode())
        atomic(self.root / 'state.json', encode({'schema': 1, 'generation': 0,
            'identity': identity, 'layout': layout, 'reserve': reserve,
            'active': None, 'previous': None, 'candidate': None, 'pins': [],
            'releases': {}, 'order': [], 'offline_only': True}))

    @contextlib.contextmanager
    def locked(self):
        regular(self.root / 'marker')
        if (self.root / 'marker').read_text() != MARKER:
            raise ValueError('Not an offline store')
        for name in ('objects', 'releases', 'trash'):
            p = self.root / name
            if p.is_symlink() or not p.is_dir():
                raise ValueError('Unsafe store directory')
        fd = os.open(self.root / '.lock', os.O_CREAT | os.O_RDWR | os.O_NOFOLLOW, 0o600)
        try:
            fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
            regular(self.root / 'state.json')
            state = json.loads((self.root / 'state.json').read_text())
            if state.get('schema') != 1 or state.get('offline_only') is not True:
                raise ValueError('Unsupported state')
            self.validate_state(state)
            yield state
        finally:
            os.close(fd)

    def validate_state(self, state):
        if len(state['order']) != len(set(state['order'])) or set(state['order']) != set(state['releases']):
            raise ValueError('Invalid release order')
        for rid, h in state['releases'].items():
            if not ID.fullmatch(rid) or not HASH.fullmatch(h):
                raise ValueError('Invalid release reference')
        for rid in [state[k] for k in ('active', 'previous', 'candidate')] + state['pins']:
            if rid is not None and rid not in state['releases']:
                raise ValueError('Dangling protected release')

    def commit(self, state):
        self.validate_state(state)
        state['generation'] += 1
        failpoint('before-state')
        atomic(self.root / 'state.json', encode(state))

    def manifest(self, rid, state):
        path = self.root / 'releases' / (rid + '.json')
        regular(path)
        if digest(path) != state['releases'][rid]:
            raise ValueError('Release manifest corrupted')
        m = json.loads(path.read_text())
        self.validate_manifest(m, state)
        return m

    def validate_manifest(self, m, state):
        if m.get('schema') not in (1, 2) or not ID.fullmatch(m.get('id', '')):
            raise ValueError('Invalid manifest')
        if m.get('identity') != state['identity'] or m.get('layout') != state['layout']:
            raise ValueError('Identity or geometry contract mismatch')
        if m.get('browser_api') != 'radio4g-browser-v2' or set(m.get('components', {})) != COMPONENTS:
            raise ValueError('Incomplete release or incompatible API')
        for component in m['components'].values():
            if (set(component) != {'sha256', 'bytes'} or not HASH.fullmatch(component['sha256'])
                    or type(component['bytes']) is not int or component['bytes'] <= 0):
                raise ValueError('Invalid object descriptor')
        if m['schema'] == 2:
            if set(m) != {'schema', 'id', 'identity', 'layout', 'browser_api',
                          'components', 'predecessor', 'data', 'system'}:
                raise ValueError('Unknown release field')
            predecessor = m['predecessor']
            if predecessor is not None and not ID.fullmatch(predecessor):
                raise ValueError('Invalid predecessor')
            if set(m['data']) != DATA_STORES:
                raise ValueError('Incomplete data compatibility contract')
            for entry in m['data'].values():
                if set(entry) != {'reads', 'writes'} or not isinstance(entry['reads'], list):
                    raise ValueError('Invalid data compatibility')
                if not entry['reads'] or any(type(v) is not int or v < 1 for v in entry['reads']):
                    raise ValueError('Invalid readable versions')
                if len(set(entry['reads'])) != len(entry['reads']) or type(entry['writes']) is not int or entry['writes'] not in entry['reads']:
                    raise ValueError('Invalid written version')
            if m['system'] != {name: m['components']['boot/' + name]['sha256']
                               for name in ('zImage', 'board.dtb', 'initramfs.cpio.gz')}:
                raise ValueError('System reference mismatch')

    @staticmethod
    def compatible(previous, incoming):
        if previous['schema'] != 2 or incoming['schema'] != 2:
            raise ValueError('Versioned data contracts required for transition')
        if incoming['predecessor'] != previous['id']:
            raise ValueError('Predecessor mismatch')
        for name in DATA_STORES:
            if previous['data'][name]['writes'] not in incoming['data'][name]['reads'] or \
               incoming['data'][name]['writes'] not in previous['data'][name]['reads']:
                raise ValueError('Data format incompatible with update or rollback: ' + name)

    def verify_object(self, desc):
        path = self.root / 'objects' / desc['sha256']
        regular(path)
        if path.stat().st_size != desc['bytes'] or digest(path) != desc['sha256']:
            raise ValueError('Object corrupted')
        return path

    def verify_release(self, rid, state):
        m = self.manifest(rid, state)
        for desc in m['components'].values():
            self.verify_object(desc)
        return m

    def stage(self, manifest, sources):
        """Sources maps each component to an explicit host file; no archive extraction."""
        with self.locked() as state:
            self.validate_manifest(manifest, state)
            if manifest['schema'] == 2:
                if state['active']:
                    self.compatible(self.manifest(state['active'], state), manifest)
                elif manifest['predecessor'] is not None:
                    raise ValueError('Unexpected predecessor for empty store')
            rid = manifest['id']
            if state['candidate'] or rid in state['releases']:
                raise ValueError('Candidate slot occupied or release already registered')
            if set(sources) != COMPONENTS:
                raise ValueError('Missing component sources')
            missing = {}
            for name, desc in manifest['components'].items():
                source = Path(sources[name])
                regular(source)
                if source.stat().st_size != desc['bytes'] or digest(source) != desc['sha256']:
                    raise ValueError('Source hash mismatch')
                target = self.root / 'objects' / desc['sha256']
                if target.exists() or target.is_symlink():
                    self.verify_object(desc)
                else:
                    missing[desc['sha256']] = (source, desc)
            needed = sum(d['bytes'] for _, d in missing.values()) + state['reserve'] + 1024**2
            if shutil.disk_usage(self.root).free < needed:
                raise ValueError('Insufficient available space including transaction reserve')
            for h, (source, desc) in missing.items():
                fd, temp = tempfile.mkstemp(prefix='.pending-', dir=self.root / 'objects')
                try:
                    with os.fdopen(fd, 'wb') as out, source.open('rb') as inp:
                        shutil.copyfileobj(inp, out, 1024 * 1024)
                        out.flush(); os.fsync(out.fileno())
                    if digest(Path(temp)) != h or Path(temp).stat().st_size != desc['bytes']:
                        raise ValueError('Source changed during copy')
                    os.chmod(temp, 0o444)
                    os.replace(temp, self.root / 'objects' / h)
                    syncdir(self.root / 'objects')
                finally:
                    if os.path.exists(temp): os.unlink(temp)
            failpoint('after-objects')
            path = self.root / 'releases' / (rid + '.json')
            if path.exists() or path.is_symlink():
                regular(path)
                if path.read_bytes() != encode(manifest):
                    raise ValueError('Conflicting orphan manifest; inspect before retry')
            else:
                atomic(path, encode(manifest))
            failpoint('after-manifest')
            state['releases'][rid] = digest(path)
            state['order'].append(rid)
            state['candidate'] = rid
            self.commit(state)

    def transition(self, action, evidence=None):
        """Metadata simulation, never U-Boot selection. Promotion requires explicit receipt."""
        with self.locked() as state:
            if action == 'promote':
                rid = state['candidate']
                if not rid or not evidence or not HASH.fullmatch(evidence):
                    raise ValueError('Candidate and qualification receipt SHA-256 required')
                self.verify_release(rid, state)
                if state['active'] and self.manifest(rid, state)['schema'] == 2:
                    self.compatible(self.manifest(state['active'], state), self.manifest(rid, state))
                state['previous'], state['active'], state['candidate'] = state['active'], rid, None
                state.setdefault('receipts', {})[rid] = evidence
            elif action == 'rollback':
                if not state['previous']: raise ValueError('No previous release')
                self.verify_release(state['previous'], state)
                current = self.manifest(state['active'], state)
                previous = self.manifest(state['previous'], state)
                if current['schema'] == 2 or previous['schema'] == 2:
                    self.compatible(previous, current)
                state['active'], state['previous'] = state['previous'], state['active']
            elif action == 'reject':
                if not state['candidate']: raise ValueError('No candidate')
                state['candidate'] = None
            else:
                raise ValueError('Unknown transition')
            self.commit(state)

    def pin(self, rid):
        with self.locked() as state:
            self.verify_release(rid, state)
            if rid not in state['pins']: state['pins'].append(rid)
            self.commit(state)

    def gc_plan(self, state):
        protected = {state[k] for k in ('active', 'previous', 'candidate')} | set(state['pins'])
        protected.discard(None)
        # Retain at least three registered complete releases even with empty candidate.
        keep = set(protected)
        for rid in reversed(state['order']):
            if len(keep) >= 3: break
            keep.add(rid)
        live = set()
        for rid in state['releases']:
            m = self.verify_release(rid, state)  # Corruption stops deletion planning.
            if rid in keep: live.update(d['sha256'] for d in m['components'].values())
        objects = []
        for path in (self.root / 'objects').iterdir():
            regular(path)
            if HASH.fullmatch(path.name) and path.name not in live: objects.append(path.name)
        plan = {'generation': state['generation'], 'keep': sorted(keep),
                'releases': sorted(set(state['releases']) - keep), 'objects': sorted(objects)}
        plan['approval_sha256'] = hashlib.sha256(encode(plan)).hexdigest()
        return plan

    def collect(self, approval):
        with self.locked() as state:
            plan = self.gc_plan(state)
            if approval != plan['approval_sha256']: raise ValueError('Stale/unapproved GC plan')
            for rid in plan['releases']: del state['releases'][rid]
            state['order'] = [rid for rid in state['order'] if rid in state['releases']]
            self.commit(state)  # Drop references durably before deleting unreachable objects.
            failpoint('gc-after-state')
            for rid in plan['releases']:
                (self.root / 'releases' / (rid + '.json')).unlink()
            for h in plan['objects']: (self.root / 'objects' / h).unlink()
            syncdir(self.root / 'releases'); syncdir(self.root / 'objects')

    def export(self, rid, destination):
        """Materialize a local review tree; not a deployable legacy bundle."""
        destination = Store(destination).root
        if destination == self.root or self.root in destination.parents:
            raise ValueError('Export must be outside the store')
        if destination.exists() or destination.is_symlink(): raise ValueError('Destination must be new')
        with self.locked() as state:
            m = self.verify_release(rid, state)
            destination.mkdir(parents=True)
            for name, desc in m['components'].items():
                path = destination / name; path.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(self.verify_object(desc), path)
                path.chmod(0o755 if name == 'app/radio4g-ui' else 0o444)
                if digest(path) != desc['sha256']: raise ValueError('Export verification failed')
            (destination / 'manifest.json').write_bytes(encode(m))
            (destination / 'OFFLINE-NOT-BOOTABLE').write_text('No target boot/identity/mount integration provided\n')


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--root', type=Path, required=True)
    sub = p.add_subparsers(dest='command', required=True)
    init = sub.add_parser('init'); init.add_argument('identity', type=Path)
    init.add_argument('--layout', required=True)
    stage = sub.add_parser('stage'); stage.add_argument('manifest', type=Path); stage.add_argument('sources', type=Path)
    sub.add_parser('status'); sub.add_parser('verify'); sub.add_parser('gc-plan')
    promote = sub.add_parser('promote'); promote.add_argument('--receipt-sha256', required=True)
    sub.add_parser('rollback'); sub.add_parser('reject')
    pin = sub.add_parser('pin'); pin.add_argument('release')
    gc = sub.add_parser('gc'); gc.add_argument('--approval-sha256', required=True)
    exp = sub.add_parser('export'); exp.add_argument('release'); exp.add_argument('destination', type=Path)
    a = p.parse_args(); store = Store(a.root)
    if a.command == 'init': store.initialize(json.loads(a.identity.read_text()), a.layout)
    elif a.command == 'stage': store.stage(json.loads(a.manifest.read_text()), json.loads(a.sources.read_text()))
    elif a.command == 'promote': store.transition('promote', a.receipt_sha256)
    elif a.command in ('rollback', 'reject'): store.transition(a.command)
    elif a.command == 'pin': store.pin(a.release)
    elif a.command == 'gc': store.collect(a.approval_sha256)
    elif a.command == 'export': store.export(a.release, a.destination)
    else:
        with store.locked() as state:
            if a.command == 'verify':
                for rid in state['releases']: store.verify_release(rid, state)
            print(json.dumps(store.gc_plan(state) if a.command == 'gc-plan' else state, indent=2))


if __name__ == '__main__':
    main()
