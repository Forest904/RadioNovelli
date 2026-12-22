"""Run the candidate's actual stage/switch scripts on isolated fixture files.

Only paths, component bytes/hashes and system commands are substituted;
boot exchange uses the real rename-exchange C implementation on the host.
No mounts or target devices. Pass the final bundle directory.
"""
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest

BUNDLE=Path(sys.argv.pop(1)).resolve()
SOURCE=Path(__file__).resolve().parents[2]
REPO=SOURCE.parent
OLD=REPO/'firmware/ui-prototype/v1-browser-r8-scroll7-2gib-reviewed'
BRIDGE=REPO/'firmware/ui-prototype/storage-maintenance/bridge-bundle-v3'
sha=lambda data:hashlib.sha256(data).hexdigest()
report=json.loads((BUNDLE/'preservation.json').read_text())
target=json.loads((BUNDLE/'target.json').read_text())
bid=report['bundle_id']; oldid=target['rollback_bundle']; bridgeid=target['recovery_bridge_bundle']
spec=importlib.util.spec_from_file_location('r05_template_packager',SOURCE/'components/browser/package-triage8.py')
packager=importlib.util.module_from_spec(spec); spec.loader.exec_module(packager)


class Transaction(unittest.TestCase):
    def test_template_rejects_missing_and_unsafe_parameters(self):
        with self.assertRaises(ValueError):
            packager.render('stage-p10.sh.in',{})
        template=(SOURCE/'components/browser/templates/stage-p10.sh.in').read_text()
        values={name:'safe' for name in packager.TOKEN.findall(template)}
        values['CID']='bad;touch'
        with self.assertRaises(ValueError):
            packager.render('stage-p10.sh.in',values)

    def setUp(self):
        self.temp=tempfile.TemporaryDirectory(); self.root=Path(self.temp.name)
        self.payload=self.root/'tmp/candidate'
        self.mapping={}
        self.active=self.root/('persist'+target['previous_boot'])
        self.candidate=self.root/f'persist/bundles/{bid}/boot'
        self.bridge=self.root/f'persist/bundles/{oldid}/boot'
        for bundle,boot,app in ((OLD,self.active,f'persist/bundles/{oldid}/app/current'),
                               (BRIDGE,self.bridge,f'persist/bundles/{bridgeid}/app/current')):
            for name in ('zImage','board.dtb','initramfs.cpio.gz'):
                actual=(bundle/'system'/name).read_bytes()
                value=(b'dtb' if name=='board.dtb' else
                       b'browser-kernel' if name=='zImage' and bundle==OLD else
                       b'bridge-kernel' if name=='zImage' else ('old-init' if bundle==OLD else 'bridge-init').encode())
                self.mapping[sha(actual)]=sha(value); self.write(boot/name,value)
            value=b'old-app' if bundle==OLD else b'bridge-app'
            self.mapping[sha((bundle/'app/radio4g-ui').read_bytes())]=sha(value)
            self.write(self.root/app/'radio4g-ui',value)
        for name in ('zImage','board.dtb','initramfs.cpio.gz'):
            value={'zImage':b'browser-kernel','board.dtb':b'dtb','initramfs.cpio.gz':b'new-init'}[name]
            self.mapping[sha((BUNDLE/'system'/name).read_bytes())]=sha(value)
            self.write(self.payload/'system'/name,value)
        self.mapping[sha((BUNDLE/'app/radio4g-ui').read_bytes())]=sha(b'new-app')
        self.write(self.payload/'app/radio4g-ui',b'new-app')
        self.write(self.payload/'app/SHA256SUMS',f'{sha(b"new-app")}  radio4g-ui\n'.encode())
        self.write(self.payload/'release-manifest.json',(BUNDLE/'release-manifest.json').read_bytes())
        (self.payload/'browser').mkdir()
        self.mapping['7687a1f2906e2cd5d638703323d70b24db733d302b8ebb6a5a511d5bbf5d9f56']=sha(b'runtime')
        self.write(self.root/'persist/bundles/p4-dfda89df0e10fa3c/browser/runtime.squashfs',b'runtime')
        subprocess.run(['gcc','-O2',str(SOURCE/'packaging/persistent/boot-exchange.c'),'-o',str(self.payload/'boot-exchange')],check=True)
        self.mapping[sha((BUNDLE/'boot-exchange').read_bytes())]=sha((self.payload/'boot-exchange').read_bytes())
        for script in ('stage-p10.sh','switch-boot.sh'):
            code=(BUNDLE/script).read_text()
            code=re.sub('|'.join(self.mapping),lambda m:self.mapping[m[0]],code)
            code=re.sub(r'(?<![a-z])/(?:persist|run|proc|sys|tmp|data)(?=/|\b)',lambda m:str(self.root)+m[0],code)
            self.write(self.payload/script,code.encode())
        self.manifest()
        self.write(self.root/'sys/class/block/mmcblk2/device/cid',target['cid'].encode())
        for part,start,size in ((10,3272704,4194304),(4,7475200,7405568)):
            for key,value in (('start',start),('size',size)):
                self.write(self.root/f'sys/class/block/mmcblk2p{part}/{key}',str(value).encode())
        self.write(self.root/'proc/sys/kernel/tainted',b'0')
        self.write(self.root/'persist/radio4g-layout',target['marker'].encode())
        self.write(self.root/'proc/mounts',
            f'/dev/mmcblk2p10 {self.root}/persist ext4 ro,nosuid,nodev 0 0\n/dev/mmcblk2p4 {self.root}/data ext4 ro,nosuid,nodev 0 0\n'.encode())
        for command,body in {
            'blkid':f'case "$1" in *p4) echo \'UUID="{target["p4_uuid"]}"\';; *) echo \'UUID="0d52e73e-cf1f-43d0-a574-ae29aab6fb90"\';; esac',
            'mount':'echo "mount $*" >> "$CALLS"', 'sync':'echo sync >> "$CALLS"',
            'radio4g-app':'echo "app $*" >> "$CALLS"',
            'df':'echo header; echo "disk 999999 0 999999 0% target"',
        }.items(): self.command(command,body)
        self.env=dict(os.environ,PATH=str(self.root/'bin')+':'+os.environ['PATH'],CALLS=str(self.root/'calls'))

    def write(self,path,data):
        path.parent.mkdir(parents=True,exist_ok=True); path.write_bytes(data)

    def command(self,name,body):
        path=self.root/'bin'/name; self.write(path,('#!/bin/sh\n'+body+'\n').encode()); path.chmod(0o755)

    def manifest(self):
        files=[p for p in sorted(self.payload.rglob('*')) if p.is_file() and p!=self.payload/'SHA256SUMS']
        (self.payload/'SHA256SUMS').write_text(''.join(f'{sha(p.read_bytes())}  {p.relative_to(self.payload)}\n' for p in files))

    def run_script(self,name,*args):
        return subprocess.run(['sh',str(self.payload/name),str(self.payload),*args],env=self.env,capture_output=True,text=True)

    def stage(self):
        result=self.run_script('stage-p10.sh'); self.assertEqual(result.returncode,0,result.stdout+result.stderr)

    def no_write(self):
        result=self.run_script('stage-p10.sh'); self.assertNotEqual(result.returncode,0)
        self.assertFalse((self.root/'calls').exists())

    def tearDown(self): self.temp.cleanup()

    def test_stage_activate_rollback_preserve_bridge(self):
        self.stage(); self.assertEqual((self.active/'initramfs.cpio.gz').read_bytes(),b'old-init')
        for phase,active,other in (('activate',b'new-init',b'old-init'),('rollback',b'old-init',b'new-init')):
            result=self.run_script('switch-boot.sh',phase)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)
            self.assertEqual((self.active/'initramfs.cpio.gz').read_bytes(),active)
            self.assertEqual((self.candidate/'initramfs.cpio.gz').read_bytes(),other)
            self.assertEqual((self.bridge/'initramfs.cpio.gz').read_bytes(),b'bridge-init')
        self.assertIn('remount,ro',(self.root/'calls').read_text())

    def test_identity_gate(self):
        (self.root/'sys/class/block/mmcblk2/device/cid').write_text('wrong'); self.no_write()

    def test_geometry_gate(self):
        (self.root/'sys/class/block/mmcblk2p4/start').write_text('3997696'); self.no_write()

    def test_uuid_gate(self):
        self.command('blkid','echo wrong'); self.no_write()

    def test_space_gate(self):
        self.command('df','echo header; echo "disk 999999 0 0 100% target"'); self.no_write()

    def test_bridge_corrupt_gate(self):
        (self.bridge/'initramfs.cpio.gz').write_bytes(b'corrupt'); self.no_write()

    def test_payload_corrupt_gate(self):
        (self.payload/'system/initramfs.cpio.gz').write_bytes(b'corrupt'); self.no_write()

    def test_release_manifest_corrupt_gate(self):
        (self.payload/'release-manifest.json').write_bytes(b'corrupt'); self.no_write()

    def test_rechecks_data_contract_after_transfer_list_regenerated(self):
        descriptor=json.loads((self.payload/'release-manifest.json').read_text())
        descriptor['data']['preferences']['writes']=99
        self.write(self.payload/'release-manifest.json',json.dumps(descriptor).encode())
        self.manifest(); self.no_write()

    def test_switch_rechecks_release_descriptor(self):
        self.stage(); (self.root/'calls').unlink()
        descriptor=json.loads((self.payload/'release-manifest.json').read_text())
        descriptor['predecessor']='p4-0000000000000000'
        self.write(self.payload/'release-manifest.json',json.dumps(descriptor).encode())
        self.manifest()
        self.assertNotEqual(self.run_script('switch-boot.sh','activate').returncode,0)
        self.assertFalse((self.root/'calls').exists())
        self.assertEqual((self.active/'initramfs.cpio.gz').read_bytes(),b'old-init')

    def test_copy_failure_ro_no_promotion(self):
        self.command('cp','exit 1')
        result=self.run_script('stage-p10.sh'); self.assertNotEqual(result.returncode,0)
        self.assertIn('remount,ro',(self.root/'calls').read_text())
        self.assertFalse(self.candidate.exists())
        self.assertEqual((self.active/'initramfs.cpio.gz').read_bytes(),b'old-init')

    def test_switch_wrong_hash_no_remount(self):
        self.stage(); (self.root/'calls').unlink()
        (self.candidate/'initramfs.cpio.gz').write_bytes(b'wrong')
        self.assertNotEqual(self.run_script('switch-boot.sh','activate').returncode,0)
        self.assertFalse((self.root/'calls').exists())

    def test_sync_failure_attempts_ro_without_promotion(self):
        self.command('sync','echo sync-failed >> "$CALLS"; exit 1')
        result=self.run_script('stage-p10.sh')
        self.assertNotEqual(result.returncode,0)
        self.assertIn('remount,ro',(self.root/'calls').read_text())
        self.assertFalse(self.candidate.exists())
        self.assertEqual((self.active/'initramfs.cpio.gz').read_bytes(),b'old-init')

    def test_switch_sync_failure_is_uncertain_and_rollback_remains_possible(self):
        self.stage()
        self.command('sync','echo sync-failed >> "$CALLS"; exit 1')
        result=self.run_script('switch-boot.sh','activate')
        self.assertNotEqual(result.returncode,0)
        self.assertNotIn('BOOT_SWITCH_SYNCED',result.stdout)
        self.assertIn('remount,ro',(self.root/'calls').read_text())
        self.assertEqual((self.active/'initramfs.cpio.gz').read_bytes(),b'new-init')
        self.command('sync','echo sync >> "$CALLS"')
        result=self.run_script('switch-boot.sh','rollback')
        self.assertEqual(result.returncode,0,result.stdout+result.stderr)
        self.assertEqual((self.active/'initramfs.cpio.gz').read_bytes(),b'old-init')

    def test_ro_failure_never_reports_success(self):
        self.command('mount','echo "mount $*" >> "$CALLS"; case "$*" in *remount,ro*) exit 1;; esac')
        result=self.run_script('stage-p10.sh')
        self.assertNotEqual(result.returncode,0)
        self.assertNotIn('V1_STAGED',result.stdout)
        self.assertIn('remount,ro',(self.root/'calls').read_text())


if __name__=='__main__': unittest.main()
