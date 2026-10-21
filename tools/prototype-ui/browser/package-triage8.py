"""Offline diagnostic successor of installed scroll7/2GiB; immutable inputs."""
import argparse
import json
from pathlib import Path
import re
import importlib.util

SOURCE = Path(__file__).resolve().parents[1]
REPO = SOURCE.parents[1]


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


base = load('triage_base', SOURCE/'browser/package-scroll7-2gib.py')
sha = base.sha
ORIGINAL = REPO/'firmware/ui-prototype/v1-browser-r8-scroll7-2gib-reviewed'
OLD_ID = 'p4-e26bcf787feff28d'


def replace(data, mapping):
    for old in mapping:
        if old.encode() not in data:
            raise ValueError('Missing replacement: '+old)
    pattern = re.compile(b'|'.join(re.escape(x.encode()) for x in mapping))
    return pattern.sub(lambda m: mapping[m[0].decode()].encode(), data)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--build', type=Path, required=True)
    p.add_argument('--repro', type=Path, required=True)
    p.add_argument('--output', type=Path, required=True)
    args = p.parse_args()
    if args.output.exists():
        raise ValueError('Output must be new')
    base.check_manifest(ORIGINAL)
    base.check_manifest(base.BRIDGE)
    files = {line.split('  ',1)[1]: (ORIGINAL/line.split('  ',1)[1]).read_bytes()
             for line in (ORIGINAL/'SHA256SUMS').read_text().splitlines()}
    target = json.loads(files['target.json'])
    for build in (args.build,args.repro):
        assert json.loads((build/'storage-layout.json').read_text()) == target['layout']
        assert json.loads((build/'device-identity.json').read_text()) == {
            'cid':target['cid'], 'p4_uuid':target['p4_uuid']}
    cpio = load('triage_cpio', SOURCE/'package-persistent.py')
    pack = load('triage_pack', SOURCE/'microphone/package.py')
    tar = load('triage_tar', SOURCE/'package-v1.py')
    before = cpio.entries(ORIGINAL/'system/initramfs.cpio.gz')
    entries = dict(before)
    # Camera and Microphone are preserved byte-for-byte from installed scroll7.
    ui = (args.build/'radio4g-ui').read_bytes()
    assert ui == (args.repro/'radio4g-ui').read_bytes()
    assert ui[:4] == b'\x7fELF' and ui[18:20] == b'\x28\0'
    for value in (target['cid'],'4194304','7475200','7405568',target['marker']):
        assert value.encode() in ui
    assert bytes.fromhex(target['p4_uuid'].replace('-','')) in ui
    replacements = {'usr/bin/radio4g-ui':ui}
    for suffix in ('bridge.py','cdp.py'):
        names = [n for n in entries if n.endswith('/'+suffix) and 'browser' in n]
        assert len(names)==1, names
        replacements[names[0]] = (SOURCE/'browser'/suffix).read_bytes()
    bundle_id = 'p4-'+sha(b'triage8'+files['system/initramfs.cpio.gz']+
                         b''.join(replacements[n] for n in sorted(replacements)))[:16]
    assert bundle_id != OLD_ID
    replacements['usr/bin/radio4g-boot'] = replace(entries['usr/bin/radio4g-boot'][1],{OLD_ID:bundle_id})
    for name,data in replacements.items():
        mode,_,uid,gid = entries[name]
        entries[name]=(mode,data,uid,gid)
    changed=sorted(n for n in before if before[n]!=entries[n])
    assert changed == sorted(replacements)
    old_init=sha(files['system/initramfs.cpio.gz']); old_ui=sha(files['app/radio4g-ui'])
    previous=dict(target['previous_system'])
    files['system/initramfs.cpio.gz']=pack.archive(entries)
    new_init=sha(files['system/initramfs.cpio.gz']); new_ui=sha(ui)
    files['app/radio4g-ui']=ui
    files['app/SHA256SUMS']=f'{new_ui}  radio4g-ui\n'.encode()
    # Simultaneous replacements avoid cascading old/active/candidate hashes.
    mapping={OLD_ID:bundle_id,old_init:new_init,old_ui:new_ui,
        previous['initramfs.cpio.gz']:old_init,
        previous['zImage']:sha(files['system/zImage']),
        target['previous_app_sha256']:old_ui,
        'oldroot=/persist/bundles/'+base.BRIDGE_ID+'/app':'oldroot=/persist/bundles/'+OLD_ID+'/app'}
    files['stage-p10.sh']=replace(files['stage-p10.sh'],mapping)
    files['switch-boot.sh']=replace(files['switch-boot.sh'],{
        OLD_ID:bundle_id,old_init:new_init,previous['initramfs.cpio.gz']:old_init})
    # Require the independently bootable bridge before either transaction.
    recovery_checks=[]
    for name,digest in previous.items():
        recovery_checks.append(f'echo "{digest}  /persist/bundles/{OLD_ID}/boot/{name}" | sha256sum -c -')
    recovery_checks.append(f'echo "{target["previous_app_sha256"]}  /persist/bundles/{base.BRIDGE_ID}/app/current/radio4g-ui" | sha256sum -c -')
    guard=('\n'.join(recovery_checks)+'\n').encode()
    for script in ('stage-p10.sh','switch-boot.sh'):
        assert files[script].count(b'radio4g-app stop\n')==1
        files[script]=files[script].replace(b'radio4g-app stop\n',guard+b'radio4g-app stop\n')
    # Activation/rollback also verify kernel, DTB and both app slots.
    checks=[]
    for slot in ('$active','$candidate'):
        for name in ('zImage','board.dtb'):
            checks.append(f'echo "{sha(files["system/"+name])}  {slot}/{name}" | sha256sum -c -')
    for bid,digest in ((OLD_ID,old_ui),(bundle_id,new_ui)):
        checks.append(f'echo "{digest}  /persist/bundles/{bid}/app/current/radio4g-ui" | sha256sum -c -')
    files['switch-boot.sh']=files['switch-boot.sh'].replace(b'radio4g-app stop\n',
        ('\n'.join(checks)+'\nradio4g-app stop\n').encode())
    # set -e must not skip the RO attempt when sync fails. A failed finish
    # remains a failure, including after a rename with uncertain durability.
    for script in ('stage-p10.sh','switch-boot.sh'):
        files[script]=replace(files[script],{
            'finish() { sync; mount -o remount,ro /persist; }':
            'finish() { result=0; sync || result=1; mount -o remount,ro /persist || result=1; return "$result"; }'})
    files['switch-boot.sh']=replace(files['switch-boot.sh'],{
        'mount -o remount,rw /persist\nfinish()':'finish()',
        "trap 'exit 1' HUP INT TERM\n": "trap 'exit 1' HUP INT TERM\nmount -o remount,rw /persist\n"})
    target.update(previous_app_sha256=old_ui,previous_system={name:sha((ORIGINAL/'system'/name).read_bytes())
        for name in ('zImage','board.dtb','initramfs.cpio.gz')},rollback_bundle=OLD_ID,
        recovery_bridge_bundle=base.BRIDGE_ID,recovery_bridge_boot='/bundles/'+OLD_ID+'/boot')
    files['target.json']=(json.dumps(target,indent=2,sort_keys=True)+'\n').encode()
    files['boot-temporary.txt']=f'# BEFORE activation only; afterwards this slot contains scroll7.\nsetenv radio4g_path /bundles/{bundle_id}/boot\nrun bootcmd_radio4g\n'.encode()
    files['boot-rollback.txt']=f'# AFTER activation only; no saveenv.\nsetenv radio4g_path /bundles/{bundle_id}/boot\nrun bootcmd_radio4g\n'.encode()
    files['recovery-ram.txt']=f'''Capture serial BEFORE every agreed POR. No saveenv.
Independent maintenance RAM rescue: use the preserved storage-maintenance artifacts,
without radio4g.uuid and without eMMC mounts. See docs/research/linux-6.18/application.md.
Compatible bridge remains /bundles/{OLD_ID}/boot, app {base.BRIDGE_ID}.
Temporary U-Boot bridge recovery: setenv radio4g_path /bundles/{OLD_ID}/boot
then run bootcmd_radio4g. Do not save the environment.
After activation, candidate slot /bundles/{bundle_id}/boot holds scroll7.
'''.encode()
    files['persistent-gates.txt']=f'''OFFLINE DIAGNOSTIC CANDIDATE {bundle_id}; not a DAB/YouTube qualification.
Preflight: capture, agreed POR, CID/UUID/exact geometry/marker, p4+p10 RO,
tainted=0, installed scroll7 app/boot and preserved bridge/runtime SHA256.
Stage requires free KiB > du -sk(system app browser) sum + 16384, no deletions.
Transfer into /tmp/triage8, SHA256 payload then every SHA256SUMS entry.
Before first eMMC write obtain approval of this concrete transaction.
sh /tmp/triage8/stage-p10.sh /tmp/triage8
Check staged hashes and RO. Then, only if successful:
sh /tmp/triage8/switch-boot.sh /tmp/triage8 activate
Check both boot/app slots, sync, RO, radio4g-app shutdown, unmounts, tainted=0,
audio safe, halt; capture already open before an agreed physical POR.
Rollback: same switch-boot.sh with rollback; checks hashes before/after exchange,
sync and RO; shutdown and agreed POR. Immediate rollback is scroll7.
Independent bridge and RAM rescue remain available; no external p4/p10 backup.
No saveenv, ClearDB, table/boot-area/p6/hardware changes or release manager.
Browser: only error classification changed. Reproduce before behavioral fixes.
FM cache writes complete scans only, under /persist/radio4g-data/v1; include
this bounded data transaction in the approval. DAB schema is separate; no
legacy TSV import or automatic DB enumeration/scan is activated.
Persistent legacy DAB playback is blocked until current service identity is
verified. Preferences commit asynchronously, with no automatic retry after
failure. A sync failure still attempts RO and does not report success.
'''.encode()
    files['preservation.json']=(json.dumps({'bundle_id':bundle_id,'source_bundle':OLD_ID,
        'changed_entries':changed,'live_validated':False,'status':'OFFLINE_DIAGNOSTIC',
        'runtime_sha256':base.RUNTIME_HASH,'rollback_bundle':OLD_ID,
        'recovery_bridge_bundle':base.BRIDGE_ID},indent=2,sort_keys=True)+'\n').encode()
    profile=json.loads(files['build-profile.json'])
    profile.update(source_bundle=OLD_ID,source_bundle_initramfs_sha256=old_init)
    profile['arm_program_sha256']['radio4g-ui']=new_ui
    files['build-profile.json']=(json.dumps(profile,indent=2,sort_keys=True)+'\n').encode()
    sources={str(path.relative_to(REPO)).replace('\\','/'):path.read_bytes()
        for path in sorted(SOURCE.rglob('*')) if path.is_file() and
        '__pycache__' not in path.parts and path.suffix not in ('.pyc',)}
    files['sources.tar.gz']=tar.tar_bytes(sources)
    files['SHA256SUMS']=''.join(f'{sha(data)}  {name}\n' for name,data in sorted(files.items())).encode()
    args.output.mkdir(parents=True)
    for name,data in files.items():
        path=args.output/name; path.parent.mkdir(parents=True,exist_ok=True); path.write_bytes(data)
    payload=tar.tar_bytes(files)
    (args.output/'payload.tar.gz').write_bytes(payload)
    (args.output/'TRANSFER-SHA256SUMS').write_text(f'{sha(payload)}  payload.tar.gz\n')
    base.check_manifest(args.output)
    print(json.dumps({'bundle_id':bundle_id,'payload_bytes':len(payload),'payload_sha256':sha(payload),
        'initramfs_sha256':new_init,'app_sha256':new_ui,'changed_entries':changed},indent=2))


if __name__=='__main__':
    main()
