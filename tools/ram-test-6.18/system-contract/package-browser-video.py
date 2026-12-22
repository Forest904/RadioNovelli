"""Compose the Browser system update from verified offline components. No device access."""
import argparse
import gzip
import hashlib
import json
import os
from pathlib import Path
import runpy
import shutil
import stat
import subprocess
import tarfile
import zlib


ROOT = Path(__file__).resolve().parents[3]
APP = ROOT / 'app'
INSTALLED = '76f8c59dd97d73a2592eb7e25e0fca9ac9bb7f0cd69d0b529bd49acb1b50312b'


def digest(data):
    return hashlib.sha256(data).hexdigest()


def file_hash(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def check(ok, message):
    if not ok:
        raise ValueError(message)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('gate', 'runtime', 'kernel_a', 'kernel_b', 'output'):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    work = Path(os.environ['RADIONOVELLI_BUILD_ROOT']).resolve()
    out = args.output.resolve()
    check(work in out.parents and not out.exists(), 'require new build-root output')
    base = work/'firmware/ui-prototype/l01-l04-delivery-20261106-01/bundle-a'
    subprocess.run(['sha256sum', '--quiet', '-c', 'SHA256SUMS'], cwd=base, check=True)
    gate = args.gate
    report = json.loads((gate/'report.json').read_text())
    check(report['status'] == 'PASS' and not report['failures'], 'incomplete R07 gate')
    check(all(x['exit'] == 0 for x in report['steps'].values()), 'failed R07 step')
    for name, value in json.loads((gate/'source-hashes.json').read_text()).items():
        check(file_hash(ROOT/name) == value, 'changed source: ' + name)
    ui = (gate/'arm-a/radio4g-ui').read_bytes()
    check(digest(ui) == file_hash(gate/'arm-b/radio4g-ui') == report['hashes']['arm-a/radio4g-ui'],
          'ARM application mismatch')
    runtime = args.runtime/'runtime.squashfs'
    subprocess.run(['sha256sum', '-c', 'SHA256SUMS'], cwd=args.runtime, check=True)
    runtime_hash = file_hash(runtime)
    for script in ('bridge.py', 'cdp.py', 'video_player.py'):
        data = subprocess.check_output(['unsquashfs', '-cat', runtime, 'opt/bridge/'+script])
        check(data == (APP/'components/browser'/script).read_bytes(), 'runtime script differs: ' + script)
    ka, kb = args.kernel_a, args.kernel_b
    for name in ('arch/arm/boot/zImage', '.config', 'firmware/vpu_fw_imx6d.bin', 'camera-module/ov5640.ko'):
        check(file_hash(ka/name) == file_hash(kb/name), 'kernel inputs differ: ' + name)
    rollback = ROOT/'firmware/ui-prototype/r07-tuner-observability-20261105-01-delivery/app-update/radio4g-ui'
    check(file_hash(rollback) == INSTALLED, 'unexpected rollback app')
    parse = runpy.run_path(str(APP/'packaging/package-persistent.py'))['entries']
    archive = runpy.run_path(str(APP/'components/microphone/package.py'))['archive']
    before = parse(base/'system/initramfs.cpio.gz')
    entries = before.copy()
    out.mkdir()
    for folder in ('system', 'app', 'browser', 'rollback-app', 'reports'):
        (out/folder).mkdir()

    def replace(path, data):
        mode, _, major, minor = entries[path]
        entries[path] = (mode, data, major, minor)

    old = json.loads((base/'release-manifest.json').read_text())
    old_id = old['id']
    replace('usr/bin/radio4g-ui', ui)
    for name in ('bridge.py', 'cdp.py', 'url.py', 'asound.conf'):
        replace('usr/share/radio4g-browser/'+name, (APP/'components/browser'/name).read_bytes())
    for name in ('radio4g-browser-launch', 'radio4g-browser-launch-diag'):
        binary = (gate/'arm-a'/name).read_bytes()
        check(digest(binary) == file_hash(gate/'arm-b'/name), 'launcher builds differ: '+name)
        replace('usr/bin/'+name, binary)
    replace('etc/radio4g-browser.sha256', (runtime_hash+'\n').encode())
    entries['lib/firmware/vpu'] = (stat.S_IFDIR|0o755, b'', 0, 0)
    entries['lib/firmware/vpu/vpu_fw_imx6d.bin'] = (
        stat.S_IFREG|0o644, (ka/'firmware/vpu_fw_imx6d.bin').read_bytes(), 0, 0)
    replace('modules/ov5640.ko', (ka/'camera-module/ov5640.ko').read_bytes())
    for name in ('wl18xx', 'wlcore', 'wlcore_sdio'):
        filename = name+'.ko'
        a, = (ka/'drivers').rglob(filename)
        b, = (kb/'drivers').rglob(filename)
        check(file_hash(a) == file_hash(b), 'Wi-Fi module differs: '+name)
        replace('modules/'+filename, a.read_bytes())
    kernel = ka/'arch/arm/boot/zImage'
    check(kernel.stat().st_size < 0x12c00000-0x12000000, 'kernel overlaps initramfs load address')
    bid = 'p4-'+digest(archive(entries)+bytes.fromhex(file_hash(kernel)))[:16]
    boot = entries['usr/bin/radio4g-boot'][1]
    check(old_id.encode() in boot, 'unexpected baseline boot helper')
    replace('usr/bin/radio4g-boot', boot.replace(old_id.encode(), bid.encode()))
    init = out/'system/initramfs.cpio.gz'
    init.write_bytes(archive(entries))
    check(init.stat().st_size < 0x18000000-0x12c00000, 'initramfs overlaps DTB load address')
    check(parse(init) == entries, 'initramfs roundtrip differs')
    shutil.copyfile(kernel, out/'system/zImage')
    shutil.copyfile(base/'system/board.dtb', out/'system/board.dtb')
    shutil.copyfile(ka/'.config', out/'system/kernel.config')
    shutil.copyfile(runtime, out/'browser/runtime.squashfs')
    for folder, data in [('app', ui), ('rollback-app', rollback.read_bytes())]:
        (out/folder/'radio4g-ui').write_bytes(data)
        (out/folder/'SHA256SUMS').write_text(digest(data)+'  radio4g-ui\n')
    release = dict(old, id=bid, components=dict(old['components']))
    system = {n: file_hash(out/'system'/n) for n in old['system']}
    release['system'] = system
    for name in release['components']:
        path = out/name.replace('boot/', 'system/', 1)
        release['components'][name] = dict(sha256=file_hash(path), bytes=path.stat().st_size)
    manager = runpy.run_path(str(APP/'packaging/persistent/releases/manager.py'))['Store']
    manager.validate_manifest(None, release, dict(identity=old['identity'], layout=old['layout']))
    contract = json.loads((base/'rollback-contract.json').read_text())
    reference = work/'firmware/ui-prototype/r07-gate-20261023-02/payload-a/release-manifest.json'
    check(file_hash(reference) == contract['manifest_sha256'], 'saved R07 reference mismatch')
    prior = json.loads(reference.read_text())
    manager.compatible(prior, release)
    check(contract['selected_system'] == prior['id'], 'unexpected saved system identity')
    recovery = json.loads((base/'recovery-reference.json').read_text())
    check(recovery['independent_of_p10'] and recovery['no_persistent_uuid'], 'rescue dependency')
    for name, info in recovery['files'].items():
        rescue = (ROOT/recovery['host_directory']/name).resolve(strict=True)
        check(ROOT in rescue.parents and file_hash(rescue) == info['sha256'] and
              rescue.stat().st_size == info['bytes'] and
              f'{zlib.crc32(rescue.read_bytes()):08x}' == info['crc32'], 'rescue mismatch: '+name)
    def write_json(name, value):
        (out/name).write_text(json.dumps(value, sort_keys=True, indent=2)+'\n')
    write_json('release-manifest.json', release)
    target = json.loads((base/'target.json').read_text())
    prev_app = target['previous_app_sha256']
    target['previous_app_sha256'] = INSTALLED
    write_json('target.json', target)
    write_json('rollback-contract.json', dict(contract,current_app_sha256=INSTALLED))
    stage = (base/'stage-p10.sh').read_text()
    for original, new in [(old_id,bid), (prev_app,INSTALLED),
                          (old['components']['app/radio4g-ui']['sha256'],digest(ui)),
                          (old['components']['browser/runtime.squashfs']['sha256'],runtime_hash),
                          (file_hash(base/'release-manifest.json'),file_hash(out/'release-manifest.json'))]:
        check(original in stage, 'missing staging substitution')
        stage = stage.replace(original,new)
    for name in ('zImage','initramfs.cpio.gz'):
        # The same baseline kernel digest appears in rollback checks. Only
        # the destination slot should ever be compared to the new hash.
        key = old['system'][name]+'  $dest/boot/'+name
        check(stage.count(key) == 2, 'unexpected destination checks')
        stage = stage.replace(key,system[name]+'  $dest/boot/'+name)
    (out/'stage-p10.sh').write_text(stage)
    subprocess.run(['sh','-n',out/'stage-p10.sh'],check=True)
    (out/'boot-temporary.txt').write_text((base/'boot-temporary.txt').read_text().replace(old_id,bid))
    for name in ('boot-rollback.txt','recovery-ram.txt','recovery-reference.json'):
        shutil.copyfile(base/name,out/name)
    shutil.copyfile(gate/'report.json',out/'reports/r07.json')
    files = sorted(p for p in out.rglob('*') if p.is_file())
    (out/'SHA256SUMS').write_text(''.join(f'{file_hash(p)}  {p.relative_to(out)}\n' for p in files))
    subprocess.run(['sha256sum','--quiet','-c','SHA256SUMS'],cwd=out,check=True)
    with (out/'payload.tar.gz').open('xb') as raw:
        with gzip.GzipFile(filename='',mode='wb',fileobj=raw,mtime=0,compresslevel=1) as gz:
            with tarfile.open(mode='w|',fileobj=gz) as tar:
                for p in sorted([*files,out/'SHA256SUMS']):
                    info = tarfile.TarInfo(str(p.relative_to(out)))
                    info.size = p.stat().st_size
                    with p.open('rb') as stream:
                        tar.addfile(info,stream)
    with tarfile.open(out/'payload.tar.gz',mode='r|gz') as tar:
        expected = {str(p.relative_to(out)): file_hash(p) for p in [*files,out/'SHA256SUMS']}
        for member in tar:
            check(member.isfile() and member.name in expected, 'unexpected transport member')
            with tar.extractfile(member) as stream:
                check(hashlib.file_digest(stream,'sha256').hexdigest() == expected.pop(member.name),
                      'transport member hash mismatch')
        check(not expected, 'missing transport members')
    (out/'TRANSFER-SHA256SUMS').write_text(file_hash(out/'payload.tar.gz')+'  payload.tar.gz\n')
    print(bid, out/'payload.tar.gz')


if __name__ == '__main__':
    main()
