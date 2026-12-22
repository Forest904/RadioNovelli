"""Verify candidate manifests, payload, preservation, sources and QEMU ARM APIs."""
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import tarfile
import tempfile

SOURCE=Path(__file__).resolve().parents[2]
spec=importlib.util.spec_from_file_location('triage_package',SOURCE/'components/browser/package-triage8.py')
pack=importlib.util.module_from_spec(spec); spec.loader.exec_module(pack)
bundle=Path(sys.argv[1]).resolve()
pack.base.check_manifest(pack.ORIGINAL); pack.base.check_manifest(pack.base.BRIDGE)
pack.base.check_manifest(bundle)
manifest={name:digest for digest,name in (line.split('  ',1) for line in (bundle/'SHA256SUMS').read_text().splitlines())}
with tarfile.open(bundle/'payload.tar.gz') as archive:
    assert set(archive.getnames())==set(manifest)|{'SHA256SUMS'}
    for item in archive:
        assert item.isfile() and archive.extractfile(item).read()==(bundle/item.name).read_bytes()
assert pack.sha((bundle/'payload.tar.gz').read_bytes())==(bundle/'TRANSFER-SHA256SUMS').read_text().split()[0]
cpio=pack.load('triage_verify_cpio',SOURCE/'packaging/package-persistent.py')
before=cpio.entries(pack.ORIGINAL/'system/initramfs.cpio.gz')
after=cpio.entries(bundle/'system/initramfs.cpio.gz')
expected={'usr/bin/radio4g-boot','usr/bin/radio4g-ui','usr/bin/radio4g-camera',
          'usr/bin/radio4g-microphone','usr/bin/radio4g-recover',
          'usr/share/radio4g-browser/bridge.py','usr/share/radio4g-browser/cdp.py'}
assert set(after)==set(before)|{'usr/bin/radio4g-recover'}
assert {n for n in set(before)|set(after) if before.get(n)!=after.get(n)}==expected
for name in ('zImage','board.dtb','kernel.config'):
    assert (bundle/'system'/name).read_bytes()==(pack.ORIGINAL/'system'/name).read_bytes()
for name in ('bridge.py','cdp.py'):
    code=after['usr/share/radio4g-browser/'+name][1]
    assert code==(SOURCE/'components/browser'/name).read_bytes(); compile(code,name,'exec')
assert after['usr/bin/radio4g-ui'][1]==(bundle/'app/radio4g-ui').read_bytes()
target=json.loads((bundle/'target.json').read_text())
release=json.loads((bundle/'release-manifest.json').read_text())
manager=pack.load('r05_verify_manager',SOURCE/'packaging/persistent/releases/manager.py')
manager.Store.validate_manifest(None,release,{'identity':release['identity'],
    'layout':release['layout']})
assert release['id']==json.loads((bundle/'preservation.json').read_text())['bundle_id']
assert release['predecessor']==pack.OLD_ID
for name in ('zImage','board.dtb','initramfs.cpio.gz'):
    desc=release['components']['boot/'+name]
    assert desc=={'sha256':pack.sha((bundle/'system'/name).read_bytes()),
                  'bytes':(bundle/'system'/name).stat().st_size}
assert release['components']['app/radio4g-ui']=={
    'sha256':pack.sha((bundle/'app/radio4g-ui').read_bytes()),
    'bytes':(bundle/'app/radio4g-ui').stat().st_size}
runtime=json.loads((bundle/'browser/runtime-reference.json').read_text())
assert release['components']['browser/runtime.squashfs']=={
    'sha256':runtime['sha256'],'bytes':runtime['bytes']}
assert target['layout']==json.loads((pack.ORIGINAL/'target.json').read_text())['layout']
assert target['rollback_bundle']==pack.OLD_ID and target['recovery_bridge_bundle']==pack.base.BRIDGE_ID
for name,value in target['previous_system'].items():
    assert value==pack.sha((pack.ORIGINAL/'system'/name).read_bytes())
with tarfile.open(bundle/'sources.tar.gz') as archive:
    for item in archive:
        assert item.isfile() and '..' not in Path(item.name).parts and not Path(item.name).is_absolute()
        assert archive.extractfile(item).read()==(pack.REPO/item.name).read_bytes(),item.name
with tempfile.TemporaryDirectory() as temp:
    root=Path(temp)
    runtime=root/'runtime'
    for name in ('bin/busybox','lib/ld-musl-armhf.so.1'):
        path=runtime/name; path.parent.mkdir(parents=True,exist_ok=True)
        path.write_bytes(after[name][1]); path.chmod(0o755)
    for name in ('radio4g-ui','radio4g-camera','radio4g-microphone'):
        path=root/name; path.write_bytes(after['usr/bin/'+name][1]); path.chmod(0o755)
        identity=subprocess.check_output(['qemu-arm',str(path),'--device-identity'],text=True).strip()
        assert identity=='radio4g-device-v1 '+target['cid']+' '+target['p4_uuid']
    assert subprocess.check_output(['qemu-arm',str(root/'radio4g-ui'),'--browser-api'],text=True).strip()=='radio4g-browser-v2'
    for kind in ('fm','dab'):
        result=subprocess.run(['qemu-arm',str(root/'radio4g-ui'),'--station-cache-info',kind],capture_output=True,text=True)
        assert result.returncode==1 and 'status=0' in result.stdout,result.stdout
    for name in ('stage-p10.sh','switch-boot.sh','check-v1.sh'):
        subprocess.run(['qemu-arm','-0','busybox','-L',str(runtime),str(runtime/'bin/busybox'),'sh','-n',str(bundle/name)],check=True)
    path=root/'boot.sh'; path.write_bytes(after['usr/bin/radio4g-boot'][1])
    subprocess.run(['qemu-arm','-0','busybox','-L',str(runtime),str(runtime/'bin/busybox'),'sh','-n',str(path)],check=True)
print('TRIAGE8_VERIFY_PASS manifests payload sources preservation=4 ARM_identity=3 browser_api cache_readonly shell=4')
