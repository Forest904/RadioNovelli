"""Build C1/C2 offline from U27; preserve every baseline archive entry unless listed."""
import argparse
import gzip
import hashlib
import importlib.util
import json
from pathlib import Path
import shutil
import stat
import subprocess
import sys
import tempfile
import re
import zlib

p=argparse.ArgumentParser()
p.add_argument('--kernel-build',type=Path,required=True)
p.add_argument('--app-build',type=Path,required=True)
p.add_argument('--output',type=Path,required=True)
a=p.parse_args()
here=Path(__file__).resolve().parent
repo=here.parents[2]
spec=importlib.util.spec_from_file_location('persistent',here.parent.parent/'packaging/package-persistent.py')
module=importlib.util.module_from_spec(spec); spec.loader.exec_module(module)
base=repo/'firmware/ui-prototype/evidence-u27/bundle-r16/system'
camera=repo/'firmware/ram-test-6.18/artifacts-ram24-camera-href'
validated=repo/'firmware/ui-prototype/camera-bundle-r8/c2'
sha=lambda data:hashlib.sha256(data).hexdigest()
assert sha((base/'initramfs.cpio.gz').read_bytes())=='2f85d138ea5269db5e7a7a74f275902783c774b149cf8d3d14d9da322d3b1e7f'
before=module.entries(base/'initramfs.cpio.gz')
donor=module.entries(camera/'initramfs.cpio.gz')
validated_entries=module.entries(validated/'initramfs.cpio.gz')
a.output.mkdir(parents=True,exist_ok=False)
entries=dict(before)
for name,entry in donor.items():
    if name.startswith(('usr/lib/libv4l','usr/lib/libstdc++')) or name in ('usr/bin/media-ctl','usr/bin/v4l2-ctl'):
        assert name not in entries or entries[name]==entry, name
        entries[name]=entry
def put(name,data,executable=False):
    entries[name]=(stat.S_IFREG|(0o755 if executable else 0o644),data,0,0)
put('modules/ov5640.ko',(a.kernel_build/'drivers/media/i2c/ov5640.ko').read_bytes())
for built in a.kernel_build.rglob('*.ko'):
    name='modules/'+built.name
    if name in before:
        put(name,built.read_bytes())
for name,entry in entries.items():
    if name.startswith('modules/') and name in validated_entries:
        assert entry==validated_entries[name],f'validated module changed: {name}'
sensor=entries['modules/ov5640.ko'][1]
for marker in (b'RadioNovelli legacy identity gate passed before register programming',
               b'identity transport: SCCB split transfers with STOP',b'RadioNovelli DVP audit',
               b'vermagic=6.18.52-radionovelli-ram6-time32',b'intree=Y'):
    assert marker in sensor,marker
for src,dest in [('radio4g-camera','radio4g-camera'),('radio4g-ui','radio4g-ui'),
                 ('radio4g-camera-preview','radio4g-camera-preview')]:
    put('usr/bin/'+dest,(a.app_build/src).read_bytes(),True)
for src,dest in [('hardware.sh','radio4g-camera-hardware'),('service.sh','radio4g-camera-service')]:
    put('usr/bin/'+dest,(here/src).read_bytes(),True)
put('usr/bin/radio4g-app',(here.parent.parent/'packaging/persistent/app.sh').read_bytes(),True)
bt_service=(here.parent.parent/'packaging/persistent/bluetooth-services.sh').read_bytes()
put('usr/bin/radio4g-bluetooth',bt_service,True)
catalog=repo/'firmware/evidence/serial/2026-10-09T-dab-r9-ui-repeat/catalog-reused.tsv'
assert sha(catalog.read_bytes())=='c97dd039e8504c7adb2e40c71c6ad71edd4feffbf654085b1eaa630c45138ce9'
put('usr/share/radio4g-dab-catalog.tsv',catalog.read_bytes())
# Keep historical tools available, unchanged, with their original RAM contract.
for name in ('camera-safe-check.sh','camera-preflight.sh','camera-cleanup.sh'):
    put('usr/bin/'+name,(repo/'tools/ram-test-6.18/camera'/name).read_bytes(),True)
for name in ('zImage','kernel.config'):
    src=validated/'zImage' if name=='zImage' else a.kernel_build/'.config'
    assert sha(src.read_bytes())==sha((validated/name).read_bytes()),name
    shutil.copyfile(src,a.output/name)
shutil.copyfile(camera/'board.dtb',a.output/'board.dtb')
rtc='/soc/bus@2100000/i2c@21a0000/rtc@51'
def fdt(*args): subprocess.run(['fdtput',*args],check=True)
dt=str(a.output/'board.dtb')
fdt('-c',dt,rtc); fdt('-t','s',dt,rtc,'compatible','nxp,pcf85063')
fdt('-t','x',dt,rtc,'reg','51'); fdt('-t','s',dt,'/aliases','rtc0',rtc)
dt_spec=importlib.util.spec_from_file_location('dt',here/'verify-dtb.py')
dt_module=importlib.util.module_from_spec(dt_spec); dt_spec.loader.exec_module(dt_module)
delta=dt_module.compare(base/'board.dtb',a.output/'board.dtb')
allowed_nodes={
    '/regulator-radio4g-camera-3v3','/regulator-radio4g-camera-5v',
    '/soc/bus@2000000/iomuxc-gpr@20e0000/ipu1_csi0_mux/port@4/endpoint',
    '/soc/bus@2000000/pinctrl@20e0000',
}
for change in delta:
    node,prop=change[:2]
    assert (node=='/' and prop=='model') or node in allowed_nodes or '/camera' in node or node.endswith('/cellularsafetygrp'),change
old,new=dt_module.tree(base/'board.dtb'),dt_module.tree(a.output/'board.dtb')
def pin_groups(t):
    import struct
    refs={int.from_bytes(v['phandle'],'big'):k for k,v in t.items() if 'phandle' in v}
    data=t['/soc/bus@2000000/pinctrl@20e0000']['pinctrl-0']
    return {refs[x] for x in struct.unpack('>'+str(len(data)//4)+'I',data)}
assert pin_groups(old)<=pin_groups(new)
assert old[rtc]==new[rtc]
uart='/soc/bus@2100000/serial@21f4000'
assert 'dmas' not in new[uart] and 'dma-names' not in new[uart]
subprocess.run([sys.executable,str(repo/'tools/ram-test-6.18/camera/verify-c1-config.py'),
    str(camera/'kernel.config'),str(base/'kernel.config'),str(a.output/'kernel.config')],check=True)
(a.output/'dt-delta.json').write_text(json.dumps(delta,indent=2)+'\n')
# Resolve every dynamic dependency of camera tools against the composed archive.
def resolve(name):
    import posixpath
    for _ in range(16):
        entry=entries[name]
        if stat.S_ISLNK(entry[0]):
            target=entry[1].decode(); name=posixpath.normpath(target.lstrip('/') if target.startswith('/') else posixpath.join(posixpath.dirname(name),target))
        else: return name,entry[1]
    raise ValueError('symlink cycle')
checked=set()
def dependencies(name):
    name,data=resolve(name)
    if name in checked: return
    checked.add(name)
    with tempfile.NamedTemporaryFile() as f:
        f.write(data); f.flush()
        output=subprocess.check_output(['arm-linux-gnueabihf-readelf','-d',f.name],text=True)
    for lib in re.findall(r'\(NEEDED\).*?\[(.*?)\]',output):
        matches=[prefix+lib for prefix in ('lib/','usr/lib/') if prefix+lib in entries]
        assert matches,(name,lib)
        dependencies(matches[0])
for name in ('usr/bin/media-ctl','usr/bin/v4l2-ctl'): dependencies(name)
(a.output/'camera-dependencies.json').write_text(json.dumps(sorted(checked),indent=2)+'\n')
def archive(values):
    data=bytearray()
    for inode,(name,(mode,body,major,minor)) in enumerate(list(values.items())+[('TRAILER!!!',(0,b'',0,0))],1):
        raw=name.encode()+b'\0'
        fields=[inode,mode,0,0,1,0,len(body),0,0,major,minor,len(raw),0]
        data.extend(b'070701'+''.join(f'{x:08x}' for x in fields).encode()+raw)
        data.extend(b'\0'*(-len(data)%4)); data.extend(body); data.extend(b'\0'*(-len(data)%4))
    return gzip.compress(data,mtime=0)
for mode in ('c1','c2'):
    values=dict(entries)
    if mode=='c1':
        # Explicit launcher: first boot remains a shell until bench preflight completes.
        launcher=b'''#!/bin/sh
set -eu
! grep -q '/dev/mmcblk' /proc/mounts
cp /usr/share/radio4g-dab-catalog.tsv /run/dab-catalog.tsv
radio4g-camera-service start --ram
exec radio4g-ui-run "${1:-600}" --fm-real
'''
        values['usr/bin/radio4g-camera-lab']=(stat.S_IFREG|0o755,launcher,0,0)
    if mode=='c2':
        apphash=sha((a.app_build/'radio4g-ui').read_bytes())
        # Include every composed payload, not only app/BT: daemon-only fixes
        # must never collide with an existing staged directory.
        identity=hashlib.sha256()
        for name,entry in sorted(entries.items()):
            identity.update(name.encode()+b'\0'+str(entry[0]).encode()+b'\0'+entry[1])
        identity.update((a.output/'zImage').read_bytes())
        identity.update((a.output/'board.dtb').read_bytes())
        bundle_id='camera-'+identity.hexdigest()[:16]
        boot=before['usr/bin/radio4g-boot'][1].decode()
        assert boot.count('radio4g-app start')==1
        boot=boot.replace('radio4g-app start',f"printf '%s\\n' /persist/bundles/{bundle_id}/app > /run/radio4g-app-root\nradio4g-app start")
        values['usr/bin/radio4g-boot']=(stat.S_IFREG|0o755,boot.encode(),0,0)
    target=a.output/mode; target.mkdir()
    (target/'initramfs.cpio.gz').write_bytes(archive(values))
    for name in ('zImage','kernel.config','board.dtb'): shutil.copyfile(a.output/name,target/name)
    check=module.entries(target/'initramfs.cpio.gz')
    changed=sorted(k for k in before if before[k]!=check.get(k))
    assert set(changed)<= {'usr/bin/radio4g-app','usr/bin/radio4g-ui','usr/bin/radio4g-boot',
        'modules/wl18xx.ko','modules/wlcore.ko','modules/wlcore_sdio.ko',
        'usr/bin/radio4g-bluetooth'},changed
    assert b'camera' not in check['init'][1], 'No automatic camera power or bind'
    manifest={n:dict(bytes=(target/n).stat().st_size,sha256=sha((target/n).read_bytes()),
        uboot_crc32=f'{zlib.crc32((target/n).read_bytes()):08x}') for n in ('zImage','board.dtb','initramfs.cpio.gz','kernel.config')}
    (target/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    (target/'preservation.json').write_text(json.dumps(dict(baseline=str(base),changed=changed,
        added=sorted(check.keys()-before.keys()),unchanged=len(before)-len(changed),live_validated=False),indent=2)+'\n')
    if mode=='c2':
        shutil.copyfile(a.app_build/'radio4g-ui',target/'radio4g-ui')
        stage='''#!/bin/sh
# Stage only after C1 live gates. Never changes U-Boot or the previous app root.
set -eu
source=${1:?directory in /tmp holding the verified bundle}
case "$source" in /tmp/*) ;; *) exit 2;; esac
[ "$(cat /sys/class/block/mmcblk2/device/cid)" = 150100384753443452137c5b58e83400 ]
[ "$(cat /sys/class/block/mmcblk2p10/start)" = 3272704 ]
[ "$(cat /sys/class/block/mmcblk2p10/size)" = 716800 ]
blkid /dev/mmcblk2p10 | grep -Fq 'UUID="0d52e73e-cf1f-43d0-a574-ae29aab6fb90"'
grep -q '^/dev/mmcblk2p10 /persist ext4 ro,' /proc/mounts
[ "$(cat /persist/radio4g-layout)" = radio4g-u28a-v1 ]
'''
        for name in ('zImage','board.dtb','initramfs.cpio.gz','radio4g-ui'):
            stage+=f'echo "{sha((target/name).read_bytes())}  $source/{name}" | sha256sum -c -\n'
        stage+=f'''dest=/persist/bundles/{bundle_id}
[ ! -e "$dest" ]
radio4g-app stop
[ "$(df -k /persist | tail -1 | awk '{{print $4}}')" -gt 100000 ]
mount -o remount,rw /persist
finish() {{ sync; mount -o remount,ro /persist; }}
trap finish EXIT
mkdir -p "$dest/boot" "$dest/app/releases/{apphash}"
for name in zImage board.dtb initramfs.cpio.gz; do cp "$source/$name" "$dest/boot/$name"; done
cp "$source/radio4g-ui" "$dest/app/releases/{apphash}/radio4g-ui"
chmod 755 "$dest/app/releases/{apphash}/radio4g-ui"
echo '{apphash}  radio4g-ui' > "$dest/app/releases/{apphash}/SHA256SUMS"
ln -s releases/{apphash} "$dest/app/current"
ln -s releases/{apphash} "$dest/app/previous"
if [ -r /persist/app/dab-catalog.tsv ]; then cp /persist/app/dab-catalog.tsv "$dest/app/dab-catalog.tsv"; fi
finish
trap - EXIT
'''
        for name in ('zImage','board.dtb','initramfs.cpio.gz'):
            stage+=f'echo "{sha((target/name).read_bytes())}  $dest/boot/{name}" | sha256sum -c -\n'
        stage+=f'echo "{apphash}  $dest/app/releases/{apphash}/radio4g-ui" | sha256sum -c -\n'
        stage+='grep -q \'^/dev/mmcblk2p10 /persist ext4 ro,\' /proc/mounts\n'
        (target/'stage.sh').write_text(stage)
        (target/'recovery.json').write_text(json.dumps(dict(new_boot=f'/bundles/{bundle_id}/boot',
            previous_boot='/boot/u27-2f85d138ea52',previous_app_root='/persist/app',
            new_app_root=f'/persist/bundles/{bundle_id}/app',
            procedure='Record printenv before changes; set radio4g_path temporarily, run bootcmd; rollback restores prior radio4g_path and old app root together on next boot. No saveenv in this bundle.',
            rescue='Existing bootcmd_rescue, p6 unchanged; RAM YMODEM preserved',live_validated=False),indent=2)+'\n')
    (target/'SHA256SUMS').write_text(''.join(f'{sha(x.read_bytes())}  {x.name}\n' for x in sorted(target.iterdir()) if x.is_file()))
print('PASS: C1/C2 packaged; baseline archive preservation verified; no deployment')
(a.output/'source-sha256.json').write_text(json.dumps({str(x.relative_to(repo)):sha(x.read_bytes())
    for folder in (here.parent,repo/'tools/ram-test-6.18/camera')
    for x in sorted(folder.rglob('*')) if x.is_file() and '__pycache__' not in x.parts},indent=2)+'\n')
