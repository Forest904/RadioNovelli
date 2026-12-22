#!/usr/bin/env python3
"""Build a staged/temporary-boot R07 successor, never overwrite the R07 slot."""
import argparse
import hashlib
import importlib.util
import json
import os
import re
from pathlib import Path
import subprocess
import tarfile
import zlib

ROOT = Path(__file__).resolve().parents[3]
APP = ROOT / 'app'
CURRENT = 'd7e47784b0c2234c7763e105a22523deebb06dd6e74f01697184c36030a6f338'
PREVIOUS = 'f3bad9e78e5a90c6aff6e81300a14f9985142f48da2446b5931edfbf0b119c84'
R07 = 'p4-3f959fb2970a4564'
ACTIVE_SLOT = 'p4-e49c0872ee18733a'
SCROLL = 'p4-e26bcf787feff28d'


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def sha(data):
    return hashlib.sha256(data).hexdigest()


def encoded(value):
    return (json.dumps(value, indent=2, sort_keys=True)+'\n').encode()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--gate', required=True, type=Path)
    parser.add_argument('--camera', required=True, type=Path)
    parser.add_argument('--output', required=True, type=Path)
    args = parser.parse_args()
    assert not args.output.exists(), 'immutable output required'
    work = Path(os.environ['RADIONOVELLI_BUILD_ROOT'])
    baseline = work / 'firmware/ui-prototype/r07-gate-20261023-03/payload-a'
    triage = load('r07_template', APP/'components/browser/package-triage8.py')
    cpio = load('r07_cpio', APP/'packaging/package-persistent.py')
    pack = load('r07_archive', APP/'components/microphone/package.py')
    tar = load('r07_tar', APP/'packaging/package-v1.py')
    triage.base.check_manifest(baseline)
    assert json.loads((baseline/'release-manifest.json').read_text())['id'] == R07
    gate = json.loads((args.gate/'report.json').read_text())
    assert gate['status']=='PASS' and not gate['failures']
    inventory=json.loads((args.gate/'source-hashes.json').read_text())
    assert 'app/CMakeLists.txt' in inventory, 'Run the migrated gate before packaging'
    for name, expected in inventory.items():
        if name.startswith(('app/', 'tools/prototype-ui/')):
            assert sha((ROOT/name).read_bytes())==expected, name
    ui = (args.gate/'arm-a/radio4g-ui').read_bytes()
    assert ui == (args.gate/'arm-b/radio4g-ui').read_bytes()
    microphone=(args.gate/'arm-a/radio4g-microphone').read_bytes()
    assert microphone==(args.gate/'arm-b/radio4g-microphone').read_bytes()
    module = (args.camera/'build-a/drivers/media/i2c/ov5640.ko').read_bytes()
    assert module == (args.camera/'build-b/drivers/media/i2c/ov5640.ko').read_bytes()
    kernel = (baseline/'system/zImage').read_bytes()
    for variant in ('a','b'):
        assert kernel == (args.camera/f'build-{variant}/arch/arm/boot/zImage').read_bytes()
    assert b'one PM reference' in (args.camera/'source/drivers/media/i2c/ov5640.c').read_bytes()
    pm=load('r07_pm_patch',ROOT/'tools/ram-test-6.18/camera/patch-runtime-pm.py')
    original_driver=(work/'linux-microphone-r4/drivers/media/i2c/ov5640.c').read_text()
    assert pm.patch(original_driver)==(args.camera/'source/drivers/media/i2c/ov5640.c').read_text()
    delivery = ROOT/'firmware/ui-prototype/r07-prototype1-dab-20261029-01-delivery'
    with tarfile.open(delivery/'app-update.tar.gz') as archive:
        matches = [n for n in archive.getnames() if n.endswith('/radio4g-ui') or n=='radio4g-ui']
        assert len(matches)==1
        incumbent = archive.extractfile(matches[0]).read()
    assert sha(incumbent)==CURRENT
    before = cpio.entries(baseline/'system/initramfs.cpio.gz')
    assert re.search(rb'vermagic=[^\0]+',module).group()==re.search(rb'vermagic=[^\0]+',before['modules/ov5640.ko'][1]).group()
    entries = dict(before)
    replacement = {
        'modules/ov5640.ko': module,
        'usr/bin/radio4g-app': (APP/'packaging/persistent/app.sh').read_bytes().replace(b'\r\n',b'\n'),
        'usr/bin/radio4g-bluetooth': (APP/'packaging/persistent/bluetooth-services.sh').read_bytes().replace(b'\r\n',b'\n'),
        'usr/bin/radio4g-browser-runtime': (APP/'components/browser/runtime.sh').read_bytes().replace(b'\r\n',b'\n'),
        'usr/bin/radio4g-ui': ui,
        'usr/bin/radio4g-microphone': microphone,
    }
    bid='p4-'+sha(b'r07-live-corrective-v1'+(baseline/'system/initramfs.cpio.gz').read_bytes()+
                       b''.join(replacement[n] for n in sorted(replacement)))[:16]
    target=json.loads((baseline/'target.json').read_text())
    common={'BUNDLE_ID':bid,'CID':target['cid'],
        'P10_UUID':'0d52e73e-cf1f-43d0-a574-ae29aab6fb90','P4_UUID':target['p4_uuid'],
        'LAYOUT_MARKER':target['marker'],'P10_START':3272704,'P10_SECTORS':4194304,
        'P4_START':7475200,'P4_SECTORS':7405568}
    replacement['usr/bin/radio4g-boot']=triage.render('radio4g-boot.sh.in',common)
    for name, data in replacement.items():
        mode, _, uid, gid=entries[name]
        entries[name]=(mode,data,uid,gid)
    changed=sorted(n for n in entries if entries[n]!=before[n])
    assert changed==sorted(replacement)
    files={'system/zImage':kernel, 'system/board.dtb':(baseline/'system/board.dtb').read_bytes(),
        'system/kernel.config':(baseline/'system/kernel.config').read_bytes(),
        'system/initramfs.cpio.gz':pack.archive(entries), 'app/radio4g-ui':ui,
        'app/SHA256SUMS':f'{sha(ui)}  radio4g-ui\n'.encode(),
        'rollback-app/radio4g-ui':incumbent,
        'rollback-app/SHA256SUMS':f'{CURRENT}  radio4g-ui\n'.encode(),
        'browser/runtime-reference.json':(baseline/'browser/runtime-reference.json').read_bytes()}
    assert pack.archive(entries)==files['system/initramfs.cpio.gz']
    # Reparse the emitted archive, including metadata and every unchanged entry.
    args.output.mkdir(parents=True)
    archive_path=args.output/'initramfs-check.gz'
    archive_path.write_bytes(files['system/initramfs.cpio.gz'])
    assert cpio.entries(archive_path)==entries
    archive_path.unlink()
    # Exercise the emitted service, not only the generic template. The previous
    # corrective lost the Browser hooks injected by the historical r8 packager.
    service_check=args.output/'service-check.sh'
    service_check.write_bytes(entries['usr/bin/radio4g-app'][1])
    subprocess.run(['python3',str(APP/'components/browser/test_service_start.py'),str(service_check)],check=True)
    service_check.unlink()
    old_release=json.loads((baseline/'release-manifest.json').read_text())
    release={**old_release,'id':bid,'predecessor':R07,
        'components':dict(old_release['components'])}
    for name in ('zImage','board.dtb','initramfs.cpio.gz'):
        data=files['system/'+name]
        release['components']['boot/'+name]={'sha256':sha(data),'bytes':len(data)}
    release['components']['app/radio4g-ui']={'sha256':sha(ui),'bytes':len(ui)}
    release['system']={n:sha(files['system/'+n]) for n in ('zImage','board.dtb','initramfs.cpio.gz')}
    manager=load('r07_manager',APP/'packaging/persistent/releases/manager.py')
    manager.Store.validate_manifest(None,release,{'identity':release['identity'],'layout':release['layout']})
    manager.Store.compatible(old_release,release)
    files['release-manifest.json']=encoded(release)
    runtime=json.loads(files['browser/runtime-reference.json'])
    scroll=ROOT/'firmware/ui-prototype/v1-browser-r8-scroll7-2gib-reviewed'
    values={**common,'OLD_ID':R07,'BRIDGE_ID':triage.base.BRIDGE_ID,
        'RUNTIME_BUNDLE_ID':runtime['verified_installed_reuse'].split('/')[3],
        'ACTIVE_BOOT_ID':ACTIVE_SLOT,'MANIFEST_SHA':sha(files['release-manifest.json']),
        'RUNTIME_SHA':runtime['sha256'],'BOARD_SHA':sha(files['system/board.dtb']),
        'KERNEL_SHA':sha(kernel),'NEW_INIT_SHA':sha(files['system/initramfs.cpio.gz']),
        'ACTIVE_INIT_SHA':sha((baseline/'system/initramfs.cpio.gz').read_bytes()),
        'APP_SHA':sha(ui),'OLD_APP_SHA':CURRENT,
        'PREVIOUS_INIT_SHA':sha((scroll/'system/initramfs.cpio.gz').read_bytes()),
        'PREVIOUS_KERNEL_SHA':sha((scroll/'system/zImage').read_bytes()),
        'BRIDGE_APP_SHA':sha((triage.base.BRIDGE/'app/radio4g-ui').read_bytes())}
    stage=triage.render('stage-p10.sh.in',values).decode()
    bridge_checks=''.join(f'echo "{sha((triage.base.BRIDGE/"system"/n).read_bytes())}  /persist/bundles/{SCROLL}/boot/{n}" | sha256sum -c -\n'
                          for n in ('zImage','board.dtb','initramfs.cpio.gz'))
    stage=stage.replace('radio4g-app stop\n',bridge_checks+'radio4g-app stop\n')
    stage=stage.replace('radio4g-app stop\n', '''radio4g-app stop
mkdir /run/radio4g-corrective-stage.lock
# On uncertain commit/sync/RO keep the lock for explicit inspection.
''')
    stage=stage.replace('ln -s releases/'+sha(ui)+' "$dest/app/previous"',f'''mkdir "$dest/app/releases/{CURRENT}"
cp "$source/rollback-app/radio4g-ui" "$source/rollback-app/SHA256SUMS" "$dest/app/releases/{CURRENT}/"
chmod 755 "$dest/app/releases/{CURRENT}/radio4g-ui"
(cd "$dest/app/releases/{CURRENT}" && sha256sum -c SHA256SUMS)
ln -s releases/{CURRENT} "$dest/app/previous"''')
    stage=stage.replace('"$source/browser" | awk', '"$source/browser" "$source/rollback-app" | awk')
    stage=stage.replace("echo 'V1_STAGED", "rmdir /run/radio4g-corrective-stage.lock\necho 'V1_STAGED")
    files['stage-p10.sh']=stage.encode()
    files['boot-temporary.txt']=f'''# Only after authorized staging and preflight; record printenv first.
# No saveenv. Installed R07 selection and boot directory remain untouched.
setenv radio4g_path /bundles/{bid}/boot
run bootcmd_radio4g
'''.encode()
    files['boot-rollback.txt']=f'''# Restore recorded R07 selection in RAM; no saveenv.
setenv radio4g_path /bundles/{ACTIVE_SLOT}/boot
run bootcmd_radio4g
'''.encode()
    target.update(previous_boot='/bundles/'+ACTIVE_SLOT+'/boot',previous_app_sha256=CURRENT,
        previous_system={n:sha((baseline/'system'/n).read_bytes()) for n in ('zImage','board.dtb','initramfs.cpio.gz')},
        rollback_bundle=R07,rollback_boot='/bundles/'+ACTIVE_SLOT+'/boot',
        scroll7_boot='/bundles/'+R07+'/boot',recovery_bridge_bundle=triage.base.BRIDGE_ID)
    files['target.json']=encoded(target)
    files['diagnostics/dab-plan-v1.json']=(APP/'src/services/dab-plan-v1.json').read_bytes()
    files['preflight-requirements.json']=encoded({
        'schema':'radio4g-offline-preflight-v1','live_checks_completed':False,
        'identity_and_layout':'target.json and release-manifest.json; reconfirm on target',
        'space':'stage-p10.sh computes system+app+rollback-app plus 16 MiB; no slot deletion',
        'backup':{'required_before_staging':True,'external_application_data_copy':True,
            'verify_host_archive_and_target_file_hashes':True,'known_camera_records':14,
            'preserve':['Camera records and sidecars','Microphone WAV and sidecars',
                        'preferences','station caches and historical TSV','networks','Bluetooth bonds'],
            'historical_backup_is_not_current':True,'full_partition_image_claimed':False},
        'boot':'temporary only; record printenv; never saveenv',
        'recovery':'recovery-reference.json and recovery-ram.txt; independent of p10',
        'stop':['identity/layout/hash mismatch','backup or space unavailable',
                'unconfirmed release','tainted kernel','unsafe GPIO','data discrepancy']})
    rescue=ROOT/'firmware/ui-prototype/storage-maintenance/ram-v15-ext4'
    rescue_manifest=json.loads((rescue/'manifest.json').read_text())
    rescue_files={}
    for name,key,crc in (('zImage','kernel_sha256','ffde9e30'),
                         ('initramfs.cpio.gz','initramfs_sha256','ca8a42e6'),
                         ('board.dtb','dtb_sha256','aa56399d')):
        data=(rescue/name).read_bytes()
        assert sha(data)==rescue_manifest[key]
        assert f'{zlib.crc32(data)&0xffffffff:08x}'==crc
        rescue_files[name]={'bytes':len(data),'sha256':sha(data),'crc32':crc}
    files['recovery-reference.json']=encoded({'host_directory':str(rescue.relative_to(ROOT)),
        'files':rescue_files,'independent_of_p10':True,'no_persistent_uuid':True,
        'live_evidence':'application.md: maintenance rescue after storage migration; original manifest predates that test',
        'partition_repair_authorized':False})
    files['recovery-ram.txt']=(rescue/'recovery-ram.txt').read_bytes()
    files['preservation.json']=encoded({'bundle_id':bid,'source_bundle':R07,
        'changed_entries':changed,'status':'OFFLINE_CANDIDATE','live_validated':False,
        'installed_current':CURRENT,'installed_previous':PREVIOUS,
        'selection':'temporary-only','boot_swap_included':False,
        'unchanged_entries':len(before)-len(changed),'runtime_sha256':runtime['sha256']})
    prior=ROOT/'firmware/ui-prototype/r07-browser-mmc-20261103-03-delivery/bundle'
    prior_entries=cpio.entries(prior/'system/initramfs.cpio.gz')
    delta=sorted(n for n in set(prior_entries)|set(entries) if prior_entries.get(n)!=entries.get(n))
    assert delta==['usr/bin/radio4g-app','usr/bin/radio4g-bluetooth','usr/bin/radio4g-boot',
                   'usr/bin/radio4g-microphone','usr/bin/radio4g-ui'],delta
    for name in ('zImage','board.dtb','kernel.config'):
        assert files['system/'+name]==(prior/'system'/name).read_bytes()
    assert files['browser/runtime-reference.json']==(prior/'browser/runtime-reference.json').read_bytes()
    files['comparison.json']=encoded({
        'previous_corrective_id':'p4-2437d4cf858088d6',
        'previous_corrective_initramfs_sha256':sha((prior/'system/initramfs.cpio.gz').read_bytes()),
        'previous_live_app_sha256':'059d57fca1d76fe65f62a23476c569c3e69986a4ff1e75620516fd91bca18960',
        'changed_from_previous_corrective':{n:{'before':sha(prior_entries[n][1]),'after':sha(entries[n][1])} for n in delta},
        'unchanged_from_previous_corrective':['zImage','board.dtb','kernel.config','modules/ov5640.ko',
            'Browser runtime reference, launcher, loop helper and bridge','all other initramfs entries'],
        'diagnostics':'standalone optical-control adds explicit bounded monitor and sense decoding',
        'live_status':'NON ESEGUITO'})
    files['reports/app-gate.json']=encoded(gate)
    files['reports/camera-pm.txt']=(args.camera/'pm-contract.log').read_bytes()
    files['linux/ov5640.c']=(args.camera/'source/drivers/media/i2c/ov5640.c').read_bytes()
    files['linux/provenance.json']=encoded({'original_driver_sha256':sha(original_driver.encode()),
        'patched_driver_sha256':sha(files['linux/ov5640.c']),
        'module_sha256':sha(module),'baseline_module_sha256':sha(before['modules/ov5640.ko'][1]),
        'kernel_unchanged':True,'kernel_sha256':sha(kernel),
        'config_sha256':sha((args.camera/'build-a/.config').read_bytes())})
    optical=ROOT/'tools/ram-test-6.18/storage-media/optical-control.c'
    for variant in ('a','b'):
        subprocess.run(['arm-linux-gnueabihf-gcc','-static','-O2','-Wall','-Wextra','-Werror',
            str(optical),'-o',str(args.output/('optical-'+variant))],check=True)
    diagnostic=(args.output/'optical-a').read_bytes()
    assert diagnostic==(args.output/'optical-b').read_bytes()
    files['diagnostics/optical-control']=diagnostic
    for variant in ('a','b'):
        (args.output/('optical-'+variant)).unlink()
    source_paths=subprocess.check_output(['git','ls-files','--cached','--others','--exclude-standard','-z','--',
        'app','tools/ram-test-6.18/camera','tools/ram-test-6.18/corrective-r07',
        'tools/ram-test-6.18/storage-media/optical-control.c','docs/research','README.md'],cwd=ROOT).split(b'\0')
    sources={os.fsdecode(n):(ROOT/os.fsdecode(n)).read_bytes() for n in sorted(set(source_paths)) if n and (ROOT/os.fsdecode(n)).is_file()}
    files['sources.tar.gz']=tar.tar_bytes(sources)
    files['source-hashes.json']=encoded({n:sha(d) for n,d in sources.items()})
    files['README.txt']=Path(__file__).with_name('pending-live.txt').read_bytes()
    files['SHA256SUMS']=''.join(f'{sha(data)}  {name}\n' for name,data in sorted(files.items())).encode()
    for name,data in files.items():
        path=args.output/name
        path.parent.mkdir(parents=True,exist_ok=True)
        path.write_bytes(data)
    payload=tar.tar_bytes(files)
    (args.output/'payload.tar.gz').write_bytes(payload)
    (args.output/'TRANSFER-SHA256SUMS').write_text(f'{sha(payload)}  payload.tar.gz\n')
    print(bid,sha(payload),sha(ui))


if __name__=='__main__':
    main()
