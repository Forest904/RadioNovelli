#!/usr/bin/env python3
"""Prepare an immutable system candidate from explicit verified inputs; never deploy."""
import argparse
import hashlib
import gzip
import io
import importlib.util
import json
import os
from pathlib import Path
import shutil
import stat
import tarfile
import subprocess
import sys
import zlib
import manifest

ROOT = Path(__file__).resolve().parents[3]
APP = ROOT / 'app'


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec); spec.loader.exec_module(module)
    return module


def encoded(value):
    return (json.dumps(value, indent=2, sort_keys=True) + '\n').encode()


def sha(data):
    return hashlib.sha256(data).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('baseline', 'rollback-system', 'gate', 'contracts', 'current-app', 'output'):
        parser.add_argument('--' + name, required=True, type=Path)
    parser.add_argument('--expected-current', required=True)
    args = parser.parse_args()
    output = args.output.resolve()
    work = Path(os.environ['RADIONOVELLI_BUILD_ROOT']).resolve()
    if output.exists() or work not in output.parents or ROOT in output.parents:
        parser.error('new output under build root, outside repository required')
    gate = json.loads((args.gate / 'report.json').read_text())
    contracts = json.loads((args.contracts / 'report.json').read_text())
    if gate['status'] != 'PASS' or contracts['status'] != 'PASS':
        raise ValueError('both offline gates must pass')
    for report in (json.loads((args.gate / 'source-hashes.json').read_text()), contracts['sources']):
        for name, digest in report.items():
            if manifest.sha(ROOT / name) != digest:
                raise ValueError('source changed after gate: ' + name)
    baseline = args.baseline.resolve(strict=True)
    # SHA256SUMS pins the complete supplied historical baseline, not only the app.
    subprocess.run(['sha256sum', '-c', 'SHA256SUMS'], cwd=baseline, check=True, stdout=subprocess.DEVNULL)
    current = args.current_app.read_bytes()
    if sha(current) != args.expected_current:
        raise ValueError('current app reference hash mismatch')
    previous = json.loads((baseline / 'release-manifest.json').read_text())
    target = json.loads((baseline / 'target.json').read_text())
    rollback = args.rollback_system.resolve(strict=True)
    rollback_release = json.loads((rollback / 'release-manifest.json').read_text())
    for name, expected in target['previous_system'].items():
        if manifest.sha(rollback / 'system' / name) != expected:
            raise ValueError('rollback does not match recorded saved boot: ' + name)
    parse = load('system_cpio', APP / 'packaging/package-persistent.py')
    writer = load('system_archive', APP / 'components/microphone/package.py')
    entries = parse.entries(baseline / 'system/initramfs.cpio.gz')
    before = dict(entries)
    replacements = {}
    for name in ('radio4g-ui', 'radio4g-camera', 'radio4g-camera-preview',
                 'radio4g-microphone', 'radio4g-recover', 'radio4g-system-probe', 'cellular-at'):
        left = (args.gate / 'arm-a' / name).read_bytes()
        if left != (args.gate / 'arm-b' / name).read_bytes():
            raise ValueError('non-reproducible component: ' + name)
        replacements['usr/bin/' + name] = left
    replacements['usr/bin/radio4g-cellular'] = (APP / 'packaging/persistent/cellular.sh').read_bytes().replace(b'\r\n', b'\n')
    replacements['usr/bin/cellular-common.sh'] = (APP / 'packaging/persistent/cellular-common.sh').read_bytes().replace(b'\r\n', b'\n')
    bid = 'p4-' + sha(encoded({n: sha(b) for n, b in sorted(replacements.items())}) +
                      (baseline / 'system/initramfs.cpio.gz').read_bytes())[:16]
    boot = entries['usr/bin/radio4g-boot'][1]
    if previous['id'].encode() not in boot:
        raise ValueError('baseline boot helper does not match baseline identity')
    replacements['usr/bin/radio4g-boot'] = boot.replace(previous['id'].encode(), bid.encode())
    for name, data in replacements.items():
        entries[name] = (stat.S_IFREG | 0o755, data, 0, 0)
    output.mkdir(parents=True)
    for folder in ('system', 'app', 'rollback-app', 'browser', 'reports'):
        (output / folder).mkdir()
    for name in ('zImage', 'board.dtb', 'kernel.config'):
        shutil.copyfile(baseline / 'system' / name, output / 'system' / name)
    (output / 'system/initramfs.cpio.gz').write_bytes(writer.archive(entries))
    if parse.entries(output / 'system/initramfs.cpio.gz') != entries:
        raise ValueError('archive roundtrip mismatch')
    ui = replacements['usr/bin/radio4g-ui']
    for folder, data in [('app', ui), ('rollback-app', current)]:
        (output / folder / 'radio4g-ui').write_bytes(data)
        (output / folder / 'SHA256SUMS').write_text(f'{sha(data)}  radio4g-ui\n')
    for name in ('browser/runtime-reference.json', 'recovery-reference.json', 'recovery-ram.txt',
                 'preflight-requirements.json'):
        shutil.copyfile(baseline / name, output / name)
    shutil.copytree(baseline / 'linux', output / 'linux')
    recovery = json.loads((output / 'recovery-reference.json').read_text())
    if recovery.get('independent_of_p10') is not True or recovery.get('no_persistent_uuid') is not True:
        raise ValueError('independent rescue contract absent')
    rescue = (ROOT / recovery['host_directory']).resolve(strict=True)
    if ROOT not in rescue.parents:
        raise ValueError('rescue outside declared repository artifacts')
    for name, desc in recovery['files'].items():
        if name not in ('zImage', 'board.dtb', 'initramfs.cpio.gz'):
            raise ValueError('unexpected rescue component')
        data = (rescue / name).read_bytes()
        if sha(data) != desc['sha256'] or len(data) != desc['bytes'] or f'{zlib.crc32(data)&0xffffffff:08x}' != desc['crc32']:
            raise ValueError('rescue hash/size/CRC mismatch: ' + name)
    # The source baseline is not the installed predecessor. Bind transition/data
    # compatibility to the explicitly verified saved-system release instead.
    release = {**previous, 'id': bid, 'predecessor': rollback_release['id'], 'components': dict(previous['components'])}
    for name in ('zImage', 'board.dtb', 'initramfs.cpio.gz'):
        data = (output / 'system' / name).read_bytes()
        release['components']['boot/' + name] = {'sha256': sha(data), 'bytes': len(data)}
    release['components']['app/radio4g-ui'] = {'sha256': sha(ui), 'bytes': len(ui)}
    release['system'] = {n: manifest.sha(output / 'system' / n) for n in ('zImage', 'board.dtb', 'initramfs.cpio.gz')}
    manager = load('system_release_manager', APP / 'packaging/persistent/releases/manager.py')
    manager.Store.validate_manifest(None, release, {'identity': release['identity'], 'layout': release['layout']})
    manager.Store.compatible(previous, {**release, 'predecessor': previous['id']})
    manager.Store.validate_manifest(None, rollback_release,
        {'identity': release['identity'], 'layout': release['layout']})
    manager.Store.compatible(rollback_release, release)
    (output / 'rollback-contract.json').write_bytes(encoded(dict(
        selected_system=rollback_release['id'], boot=target['previous_boot'],
        system=target['previous_system'], current_app_sha256=args.expected_current,
        data=rollback_release['data'], bidirectional_data_compatible=True,
        live_rollback='NOT_RUN', manifest_sha256=manifest.sha(rollback / 'release-manifest.json'))))
    (output / 'release-manifest.json').write_bytes(encoded(release))
    target['previous_app_sha256'] = args.expected_current
    (output / 'target.json').write_bytes(encoded(target))
    runtime_id = sha(encoded(release['system']))
    profile = sha(encoded({'identity': release['identity'], 'layout': release['layout']}))
    for kind in ('system', 'app'):
        component = output / (kind + '-payload')
        shutil.copytree(output / kind, component / kind)
        document = manifest.validate(dict(schema=manifest.SCHEMA, kind=kind,
            runtime_id=runtime_id, hardware_profile=profile,
            provenance='release-manifest.json:' + manifest.sha(output / 'release-manifest.json'),
            files=manifest.inventory(component)))
        (output / (kind + '-manifest.json')).write_bytes(encoded(document))
        manifest.verify(document, component, runtime_id, profile)
    delta = {n: {'before': sha(before[n][1]) if n in before else None, 'after': sha(entries[n][1])}
             for n in entries if before.get(n) != entries[n]}
    (output / 'comparison.json').write_bytes(encoded(dict(baseline_id=previous['id'], changes=delta)))
    # Preserve known-good staging semantics; substitute only pinned candidate/current hashes.
    stage = (baseline / 'stage-p10.sh').read_text()
    substitutions = {previous['id']: bid,
                     manifest.sha(baseline / 'release-manifest.json'): manifest.sha(output / 'release-manifest.json'),
                     manifest.sha(baseline / 'system/initramfs.cpio.gz'): release['system']['initramfs.cpio.gz'],
                     manifest.sha(baseline / 'app/radio4g-ui'): sha(ui),
                     manifest.sha(baseline / 'rollback-app/radio4g-ui'): args.expected_current}
    import re
    stage = re.sub('|'.join(map(re.escape, substitutions)), lambda m: substitutions[m[0]], stage)
    (output / 'stage-p10.sh').write_text(stage)
    (output / 'boot-temporary.txt').write_text((baseline / 'boot-temporary.txt').read_text().replace(previous['id'], bid))
    shutil.copyfile(baseline / 'boot-rollback.txt', output / 'boot-rollback.txt')
    (output / 'preservation.json').write_bytes(encoded(dict(bundle_id=bid, installed_current=args.expected_current,
        baseline=previous['id'], qualification='NOT_RUN', deployable=False,
        reason='requires delivered-stage fault tests, recovery verification and live preflight')))
    (output / 'qualification-template.json').write_bytes(encoded(dict(
        schema='radio4g-system-live-v1', candidate_id=bid, app_sha256=sha(ui),
        system=release['system'], unit=release['identity'], live_authorized=False,
        results=[dict(requirement=r['id'], scenario=r['live_test'], status='NOT_RUN',
                      evidence=[], measurements=[], user_observations=[])
                 for r in json.loads(Path(__file__).with_name('requirements.json').read_text())['requirements']])))
    for name, path in [('r07.json', args.gate / 'report.json'), ('contracts.json', args.contracts / 'report.json')]:
        shutil.copyfile(path, output / 'reports' / name)
    (output / 'build-provenance.json').write_bytes(encoded(dict(
        schema=1, baseline_manifest_sha256=manifest.sha(baseline / 'release-manifest.json'),
        baseline_sources_sha256=manifest.sha(baseline / 'source-hashes.json'),
        source_hashes=contracts['sources'], toolchain=gate['environment'],
        kernel_module_provenance=json.loads((baseline / 'linux/provenance.json').read_text()),
        media=json.loads((work / 'firmware/ui-prototype/media-arm/install/radio4g-media.json').read_text()),
        camera_api='radio4g-camera-v1', browser_api='radio4g-browser-v2',
        ordinary_update='app-only; system runtime changes require a separate maintenance release')))
    source_hashes = {**json.loads((args.gate / 'source-hashes.json').read_text()), **contracts['sources']}
    (output / 'source-hashes.json').write_bytes(encoded(source_hashes))
    with (output / 'sources.tar.gz').open('wb') as raw:
        with gzip.GzipFile(filename='', mode='wb', fileobj=raw, mtime=0) as zipped:
            with tarfile.open(fileobj=zipped, mode='w') as tar:
                for name, expected in sorted(source_hashes.items()):
                    data = (ROOT / name).read_bytes()
                    if sha(data) != expected:
                        raise ValueError('source changed while packaging: ' + name)
                    info = tarfile.TarInfo(name); info.size = len(data); info.mtime = 0; info.mode = 0o644
                    tar.addfile(info, io.BytesIO(data))
    subprocess.run([sys.executable, Path(__file__).with_name('inventory.py'), output,
                    output / 'runtime-inventory.json'], check=True)
    subprocess.run([sys.executable, Path(__file__).with_name('features.py'), '--inventory',
                    output / 'runtime-inventory.json', '--output', output / 'feature-prerequisites.json'], check=True)
    (output / 'SHA256SUMS').write_text(''.join(f'{manifest.sha(p)}  {p.relative_to(output).as_posix()}\n'
        for p in sorted(output.rglob('*')) if p.is_file()))
    # Hash-bearing files and modes are deterministic; no timestamps or host paths.
    members = sorted(p for p in output.rglob('*') if p.is_file())
    with (output / 'payload.tar.gz').open('wb') as raw:
        with gzip.GzipFile(filename='', mode='wb', fileobj=raw, mtime=0) as zipped:
            with tarfile.open(fileobj=zipped, mode='w') as tar:
                for path in members:
                    data = path.read_bytes(); info = tarfile.TarInfo(path.relative_to(output).as_posix())
                    info.size = len(data); info.mtime = 0; info.mode = 0o644
                    tar.addfile(info, io.BytesIO(data))
    (output / 'TRANSFER-SHA256SUMS').write_text(f'{manifest.sha(output / "payload.tar.gz")}  payload.tar.gz\n')
    print(bid)


if __name__ == '__main__':
    main()
