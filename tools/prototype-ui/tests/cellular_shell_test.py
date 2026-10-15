"""Integrated modem shell boundary with fake AT/GPIO/network; no hardware access."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
SOURCE=Path(__file__).resolve().parents[1]/'persistent/cellular.sh'
class CellularShell(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory(); self.root=Path(self.tmp.name)
        for d in ('bin','run','etc','proc'): (self.root/d).mkdir()
        self.env=dict(os.environ,PATH=str(self.root/'bin')+':'+os.environ['PATH'],SIM='READY',REG='1',POWER='off')
        code=SOURCE.read_text()
        for d in ('/run/','/etc/','/proc/'):
            code=code.replace(d,str(self.root)+d)
        self.script=self.root/'bin/radio4g-cellular'; self.script.write_text(code); self.script.chmod(0o755)
        self.put('cellular-common.sh', 'cellular_at_port() { echo /dev/fakeAT; }; cellular_data_port() { echo /dev/fakeData; }; cellular_list_ports() { :; }; cellular_list_netdevs() { :; }; cellular_wait_status() { return 0; }; cellular_set() { echo "$*" >> "$TRACE"; }')
        self.put('cellular-status', '[ "$1" = "$POWER" ]')
        self.put('cellular-power.sh', 'echo "$*" >> "$TRACE"')
        self.put('ifconfig', 'exit 1')
        self.put('cellular-at', r'''
case "$2" in
ATE0) echo OK;;
AT+CPIN\?) echo "+CPIN: $SIM";;
AT+CEREG\?) echo "+CEREG: 0,$REG";;
AT+COPS\?) echo '+COPS: 0,0,"Test Operator",7';;
AT+CGMI) echo Telit;; AT+CGMM) echo LE910;;
-) IFS= read -r secret; [ "${FAIL_RESTORE:-0}" != 1 ] || exit 1; echo "$secret";;
*) echo OK;;
esac
''')
        self.env['TRACE']=str(self.root/'trace')
        self.run_helper('apn','test.apn\n'.replace('\\n','\n'))
    def put(self,name,body):
        p=self.root/'bin'/name; p.write_text('#!/bin/sh\n'.replace('\\n','\n')+body+'\n'.replace('\\n','\n'));p.chmod(0o755)
    def run_helper(self,action,value=''):
        return subprocess.run([str(self.script),action],input=value,text=True,capture_output=True,env=self.env)
    def tearDown(self): self.tmp.cleanup()
    def test_apn_grammar(self):
        self.assertEqual(self.run_helper('apn','test.apn\n'.replace('\\n','\n')).returncode,0)
        p=self.root/'run/cellular/apn'; self.assertEqual(p.stat().st_mode & 0o777,0o600)
        self.assertNotEqual(self.run_helper('apn','x;reboot\n'.replace('\\n','\n')).returncode,0)
        self.assertEqual(p.read_text().strip(),'test.apn')
    def test_sim_and_roaming(self):
        for sim,code in [('SIM PIN',10),('SIM PUK',12),('NOT INSERTED',11),('READY',0)]:
            self.env['SIM']=sim; self.assertEqual(self.run_helper('probe').returncode,code)
        self.env['REG']='5'; self.assertEqual(self.run_helper('probe').returncode,13)
        self.env['REG']='2'; self.assertEqual(self.run_helper('probe').returncode,14)
    def test_pin_once_and_no_echo(self):
        self.env['SIM']='SIM PIN'
        r=self.run_helper('pin','1234\n'.replace('\\n','\n'))
        self.assertEqual(r.returncode,0,r.stderr); self.assertNotIn('1234',r.stdout+r.stderr)
        self.assertEqual(self.run_helper('pin','1234\n'.replace('\\n','\n')).returncode,12)
        self.assertEqual(self.run_helper('probe').returncode,12)
    def test_unowned_modem_refused(self):
        self.env['POWER']='on'; self.assertEqual(self.run_helper('on').returncode,20)
        self.assertFalse((self.root/'run/cellular/owned').exists())
    def test_restore_failure_retains_ownership(self):
        r=self.root/'run/cellular'; (r/'owned').touch(); (r/'cgdcont3.restore').write_text('AT+CGDCONT=3\n'.replace('\\n','\n'))
        self.env['FAIL_RESTORE']='1'; self.assertNotEqual(self.run_helper('off').returncode,0)
        self.assertTrue((r/'owned').exists() and (r/'cgdcont3.restore').exists())
        self.assertFalse((self.root/'trace').exists())
    def test_clean_off_restores_dns(self):
        r=self.root/'run/cellular'; (r/'owned').touch(); (r/'resolv.before').write_text('original DNS')
        result=self.run_helper('off'); self.assertEqual(result.returncode,0,result.stderr)
        self.assertFalse((r/'owned').exists()); self.assertEqual((self.root/'etc/resolv.conf').read_text(),'original DNS')
    def test_foreign_pid_not_signalled(self):
        r=self.root/'run/cellular'; (r/'owned').touch(); (r/'pppd.pid').write_text('123'); (r/'pppd.start').write_text('42')
        proc=self.root/'proc/123'; proc.mkdir(); (proc/'stat').write_text('not a PPP process'); (proc/'comm').write_text('other')
        self.assertNotEqual(self.run_helper('off').returncode,0)
        self.assertTrue((r/'owned').exists() and (r/'pppd.pid').exists())
if __name__=='__main__': unittest.main()
