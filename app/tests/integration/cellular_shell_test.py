"""Integrated modem shell boundary with fake AT/GPIO/network; no hardware access."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
SOURCE=Path(__file__).resolve().parents[2]/'packaging/persistent/cellular.sh'
class CellularShell(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory(); self.root=Path(self.tmp.name)
        for d in ('bin','run','etc','proc'): (self.root/d).mkdir()
        (self.root/'proc/uptime').write_text('100.00 90.00\n')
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
AT+CGATT\?) echo "+CGATT: ${ATTACHED:-1}";;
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
        self.assertEqual(self.run_helper('pin','1234\n'.replace('\\n','\n')).returncode,15)
        self.assertEqual(self.run_helper('probe').returncode,15)
        self.env['SIM']='SIM PUK'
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
        r=self.root/'run/cellular'; (r/'owned').touch(); (r/'pppd.owner').write_text('123 42\n')
        proc=self.root/'proc/123'; proc.mkdir(); (proc/'stat').write_text('not a PPP process'); (proc/'comm').write_text('other')
        self.assertNotEqual(self.run_helper('off').returncode,0)
        self.assertTrue((r/'owned').exists() and (r/'pppd.owner').exists())
    def test_interrupted_unpublished_owner_cleanup(self):
        r=self.root/'run/cellular'; (r/'owned').touch(); (r/'pppd.owner.new').write_text('123')
        result=self.run_helper('off'); self.assertEqual(result.returncode,0,result.stderr)
        self.assertFalse((r/'pppd.owner.new').exists())
        self.assertFalse((r/'owned').exists())
    def test_connect_and_cleanup(self):
        r=self.root/'run/cellular'; (r/'owned').touch()
        (self.root/'etc/ppp').mkdir(); (self.root/'etc/resolv.conf').write_text('original DNS')
        self.env['ROOT']=str(self.root)
        self.put('cellular-common.sh', '''
cellular_at_port() { echo /dev/ttyACM0; }
cellular_data_port() { echo /dev/ttyACM3; }
cellular_list_ports() { [ ! -e "$ROOT/run/cellular/owned" ] || echo 'parent 00 /dev/ttyACM0 0036'; }
cellular_list_netdevs() { :; }
cellular_wait_status() { return 0; }
cellular_set() { echo "$*" >> "$TRACE"; }
''')
        self.put('route', '[ ! -e "$ROOT/proc/123/comm" ] || echo "0.0.0.0 0 0 0 0 0 0 ppp0"')
        self.put('ifconfig', '[ -e "$ROOT/proc/123/comm" ] || exit 1; echo "inet addr:192.0.2.2"')
        self.put('cellular-ppp', '''
mkdir -p "$ROOT/proc/123"
echo pppd > "$ROOT/proc/123/comm"
echo '123 (pppd) S 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 42' > "$ROOT/proc/123/stat"
echo '123 42' > "$ROOT/run/cellular/pppd.owner"
mkdir -p "$ROOT/run/ppp"
echo 'nameserver 192.0.2.1' > "$ROOT/run/ppp/resolv.conf"
''')
        self.env['ATTACHED']='0'
        self.assertNotEqual(self.run_helper('connect').returncode,0)
        self.assertFalse((r/'pppd.owner').exists())
        self.env['ATTACHED']='1'
        result=self.run_helper('connect'); self.assertEqual(result.returncode,0,result.stderr)
        self.assertIn('192.0.2.1',(self.root/'etc/resolv.conf').read_text())
        self.assertEqual(self.run_helper('status').returncode,0)
        # Simulate PPP's completed exit; no real PID is ever signalled.
        for p in (self.root/'proc/123').iterdir(): p.unlink()
        (self.root/'proc/123').rmdir()
        self.put('cellular-common.sh',(self.root/'bin/cellular-common.sh').read_text().replace(
            '[ ! -e "$ROOT/run/cellular/owned" ] || echo', '[ ! -e "$ROOT/run/cellular/owned" ] || false && echo'))
        result=self.run_helper('off'); self.assertEqual(result.returncode,0,result.stderr)
        self.assertEqual((self.root/'etc/resolv.conf').read_text(),'original DNS')
        self.assertFalse((r/'owned').exists() or (r/'pppd.owner').exists())
        events=(r/'events.log').read_text()
        for phase in ('ppp-owner', 'route', 'ip', 'dns-config'):
            self.assertIn(f'action=connect step={phase} result=observed',events)
        self.assertIn('action=connect step=internet-unverified result=0',events)
        self.assertIn('action=off step=usb-release result=0',events)
        self.assertNotIn('test.apn',events)
    def test_logs_bounded_and_no_secrets(self):
        r=self.root/'run/cellular'; (r/'events.log').write_text('x'*65536)
        self.env['SIM']='SIM PIN'; self.run_helper('pin','1234\n')
        self.assertTrue((r/'events.previous.log').exists())
        data=(r/'events.log').read_text()
        self.assertLess(len(data),2048)
        self.assertNotIn('1234',data); self.assertNotIn('test.apn',data)
        self.assertIn('action=pin step=pin-once result=0',data)
if __name__=='__main__': unittest.main()
