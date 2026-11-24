"""Execute the delivered stage script on private files, with transaction faults."""
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest

BUNDLE=Path(sys.argv.pop(1)).resolve()
REPO=Path(__file__).resolve().parents[3]
WORK=Path(os.environ['RADIONOVELLI_BUILD_ROOT'])
R07='p4-3f959fb2970a4564'
SCROLL='p4-e26bcf787feff28d'
BRIDGE='p4-497eb99b5e6c3249'
CURRENT='d7e47784b0c2234c7763e105a22523deebb06dd6e74f01697184c36030a6f338'
sha=lambda b:hashlib.sha256(b).hexdigest()


class Stage(unittest.TestCase):
    def write(self, name, data):
        p=self.root/name
        p.parent.mkdir(parents=True,exist_ok=True)
        p.write_bytes(data)
        return p

    def command(self, name, body):
        p=self.write('bin/'+name,('#!/bin/sh\n'+body+'\n').encode())
        p.chmod(0o755)

    def setUp(self):
        self.temp=tempfile.TemporaryDirectory()
        self.root=Path(self.temp.name)
        self.bid=json.loads((BUNDLE/'preservation.json').read_text())['bundle_id']
        self.mapping={}
        for bid,bundle in (('p4-e49c0872ee18733a',WORK/'firmware/ui-prototype/r07-gate-20261023-03/payload-a'),
                           (R07,REPO/'firmware/ui-prototype/v1-browser-r8-scroll7-2gib-reviewed'),
                           (SCROLL,REPO/'firmware/ui-prototype/storage-maintenance/bridge-bundle-v3')):
            for n in ('zImage','board.dtb','initramfs.cpio.gz'):
                original=(bundle/'system'/n).read_bytes()
                # Identical baseline bytes must map to the same fixture bytes.
                value=('fixture-'+sha(original)).encode()
                self.mapping[sha(original)]=sha(value)
                self.write(f'persist/bundles/{bid}/boot/{n}',value)
        old=b'incumbent-app'; self.mapping[CURRENT]=sha(old)
        self.write(f'persist/bundles/{R07}/app/current/radio4g-ui',old)
        bridge=(REPO/'firmware/ui-prototype/storage-maintenance/bridge-bundle-v3/app/radio4g-ui').read_bytes()
        self.mapping[sha(bridge)]=sha(b'bridge-app')
        self.write(f'persist/bundles/{BRIDGE}/app/current/radio4g-ui',b'bridge-app')
        active=R07
        target_path=BUNDLE/'target.json'
        target=json.loads(target_path.read_text()) if target_path.exists() else {}
        if 'previous_slot' in target:
            active=target['previous_slot']
            for name,digest in target['previous_system'].items():
                value=('fixture-'+digest).encode()
                self.mapping[digest]=sha(value)
                self.write(f'persist/bundles/{active}/boot/{name}',value)
            self.write(f'persist/bundles/{active}/app/current/radio4g-ui',old)
        self.write('run/radio4g-app-root',str(self.root/f'persist/bundles/{active}/app').encode())
        runtime=json.loads((BUNDLE/'browser/runtime-reference.json').read_text())
        self.mapping[runtime['sha256']]=sha(b'runtime')
        self.write(runtime['verified_installed_reuse'].lstrip('/'),b'runtime')
        for n in ('system/zImage','system/board.dtb','system/initramfs.cpio.gz','app/radio4g-ui','rollback-app/radio4g-ui'):
            data=(BUNDLE/n).read_bytes()
            value=old if n.startswith('rollback') else ('fixture-'+sha(data)).encode()
            if n.startswith('system/') and n!='system/initramfs.cpio.gz':
                value=('fixture-'+sha(data)).encode()
            self.mapping[sha(data)]=sha(value)
            self.write('tmp/candidate/'+n,value)
        for folder in ('app','rollback-app'):
            data=(self.root/f'tmp/candidate/{folder}/radio4g-ui').read_bytes()
            self.write(f'tmp/candidate/{folder}/SHA256SUMS',f'{sha(data)}  radio4g-ui\n'.encode())
        self.write('tmp/candidate/release-manifest.json',(BUNDLE/'release-manifest.json').read_bytes())
        (self.root/'tmp/candidate/browser').mkdir()
        code=(BUNDLE/'stage-p10.sh').read_text()
        code=re.sub('|'.join(self.mapping),lambda m:self.mapping[m[0]],code)
        code=re.sub(r'(?<![a-z])/(?:persist|run|proc|sys|tmp|data)(?=/|\b)',lambda m:str(self.root)+m[0],code)
        self.write('tmp/candidate/stage-p10.sh',code.encode())
        self.write('sys/class/block/mmcblk2/device/cid',b'150100384753443452137d1358903400')
        for part,start,size in ((10,3272704,4194304),(4,7475200,7405568)):
            self.write(f'sys/class/block/mmcblk2p{part}/start',str(start).encode())
            self.write(f'sys/class/block/mmcblk2p{part}/size',str(size).encode())
        self.write('proc/sys/kernel/tainted',b'0')
        self.write('persist/radio4g-layout',b'radio4g-u28a-v2-2gib')
        self.write('proc/mounts',f'/dev/mmcblk2p10 {self.root}/persist ext4 ro,nosuid,nodev 0 0\n/dev/mmcblk2p4 {self.root}/data ext4 ro,nosuid,nodev 0 0\n'.encode())
        self.command('blkid', 'case "$1" in *p4) echo \'UUID="436b6660-170a-4ad0-b345-cf950b83b59f"\';; *) echo \'UUID="0d52e73e-cf1f-43d0-a574-ae29aab6fb90"\';; esac')
        for command in ('mount','sync','radio4g-app'):
            self.command(command,f'echo "{command} $*" >> "$CALLS"')
        self.command('df','echo header; echo "disk 999999 0 999999 0% target"')
        self.env=dict(os.environ,PATH=str(self.root/'bin')+':'+os.environ['PATH'],CALLS=str(self.root/'calls'))
        payload=self.root/'tmp/candidate'
        self.write('tmp/candidate/SHA256SUMS',''.join(f'{sha(p.read_bytes())}  {p.relative_to(payload)}\n' for p in sorted(payload.rglob('*')) if p.is_file()).encode())
        self.before={str(p.relative_to(self.root)):p.read_bytes() for p in (self.root/'persist').rglob('*') if p.is_file()}

    def tearDown(self):
        self.temp.cleanup()

    def run_stage(self):
        result=subprocess.run(['sh',str(self.root/'tmp/candidate/stage-p10.sh'),str(self.root/'tmp/candidate')],env=self.env,capture_output=True,text=True)
        for name,data in self.before.items():
            self.assertEqual((self.root/name).read_bytes(),data,name)
        return result

    def test_success_and_rollback_copy(self):
        result=self.run_stage()
        self.assertEqual(result.returncode,0,result.stdout+result.stderr)
        app=self.root/f'persist/bundles/{self.bid}/app'
        self.assertEqual((app/'previous/radio4g-ui').read_bytes(),b'incumbent-app')
        self.assertFalse((self.root/'run/radio4g-corrective-stage.lock').exists())

    def test_faults_never_report_success(self):
        # Each subcase gets new fixture paths and real copy/hash/rename actions.
        for fault in ('copy','sync','rename','readonly','writer','space','identity','hash','lock'):
            with self.subTest(fault=fault):
                self.tearDown(); self.setUp()
                if fault=='copy': self.command('cp','exit 1')
                if fault=='sync': self.command('sync','echo sync-fault >> "$CALLS"; exit 1')
                if fault=='rename': self.command('mv','exit 1')
                if fault=='readonly': self.command('mount','echo "mount $*" >> "$CALLS"; case "$*" in *remount,ro*) exit 1;; esac')
                if fault=='writer': self.command('radio4g-app','exit 1')
                if fault=='space': self.command('df','echo header; echo "disk 999999 0 0 100% target"')
                if fault=='identity': self.write('sys/class/block/mmcblk2/device/cid',b'wrong')
                if fault=='hash': self.write('tmp/candidate/system/initramfs.cpio.gz',b'wrong')
                if fault=='lock': (self.root/'run/radio4g-corrective-stage.lock').mkdir()
                result=self.run_stage()
                self.assertNotEqual(result.returncode,0,result.stdout+result.stderr)
                self.assertNotIn('V1_STAGED',result.stdout)
                calls=(self.root/'calls').read_text() if (self.root/'calls').exists() else ''
                if fault in ('copy','sync','rename','readonly'):
                    self.assertIn('remount,ro',calls)
                    self.assertTrue((self.root/'run/radio4g-corrective-stage.lock').exists())
                else:
                    self.assertNotIn('remount,rw',calls)


if __name__=='__main__': unittest.main()
