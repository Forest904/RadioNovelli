"""Service ownership/refusal tests in a fake filesystem, no hardware/process kills."""
import os
import re
import socket
import subprocess
import tempfile
import unittest
import sys
import time
from pathlib import Path

SOURCE = Path(__file__).resolve().parents[2] / 'packaging/persistent/bluetooth-services.sh'
RUNNER = sys.argv.pop(1) if len(sys.argv)>1 else None

class ServiceTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)
        for directory in ('run/radio4g-bluetooth', 'run/dbus', 'proc/sys/kernel', 'sys/class/bluetooth/hci0', 'bin'):
            (self.root / directory).mkdir(parents=True, exist_ok=True)
        (self.root / 'proc/sys/kernel/tainted').write_text('0\n')
        self.log = self.root / 'calls'
        commands = {
            'pidof': 'case "$1" in bluetoothd) echo 101;; bluealsa) echo 102;; esac',
            'bluetoothctl': 'if [ "$3" = devices ]; then cat "$FIXTURE/connected"; else echo Controller; fi',
            'bluealsa-cli': 'echo A2DP-source',
            'btmgmt': 'echo "current settings: powered bondable"',
            'sleep': ':',
            'test-kill': 'echo "KILL $*" >> "$CALLS"; exit 1',
        }
        for name, body in commands.items():
            file = self.root / 'bin' / name
            file.write_text('#!/bin/sh\necho "' + name + ' $*" >> "$CALLS"\n' + body + '\n')
            file.chmod(0o755)
        code = SOURCE.read_text()
        code = code.replace('"${RADIO_U21_RUNNER:-/persist/app/current/radio4g-ui}" --bt-run', 'command timeout')
        code = re.sub(r'(?<![a-z])/(?:run|proc|sys|var|etc)(?=/|\b)', lambda m: str(self.root) + m[0], code)
        code = code.replace('kill -TERM', 'test-kill -TERM')
        code = code.replace('/usr/bin/radio4g-data',str(self.root/'bin/radio4g-data'))
        data=self.root/'bin/radio4g-data'
        data.write_text('#!/bin/sh\nexit 0\n'); data.chmod(0o755)
        self.script = self.root / 'service'
        self.script.write_text(code); self.script.chmod(0o755)
        self.env = dict(os.environ, PATH=f'{self.root}/bin:' + os.environ['PATH'], CALLS=str(self.log), FIXTURE=str(self.root))
        (self.root / 'connected').write_text('')
        self.socket = socket.socket(socket.AF_UNIX)
        self.socket.bind(str(self.root / 'run/dbus/system_bus_socket'))

    def tearDown(self):
        self.socket.close(); self.tmp.cleanup()

    def owned(self):
        for pid, name in ((101, 'bluetoothd'), (102, 'bluealsa')):
            proc = self.root / f'proc/{pid}'; proc.mkdir()
            (proc / 'stat').write_text(' '.join(['1'] * 21 + ['999']) + '\n')
            (proc / 'exe').symlink_to('/usr/bin/' + name)
            (self.root / f'run/radio4g-bluetooth/{name}.pid').write_text(str(pid))
            (self.root / f'run/radio4g-bluetooth/{name}.start').write_text('999\n')

    def run_service(self, action):
        return subprocess.run([self.script, action], env=self.env, text=True, capture_output=True, timeout=3)

    def test_unowned_refused_without_kill(self):
        r = self.run_service('start')
        self.assertNotEqual(r.returncode, 0); self.assertIn('Unowned bluetoothd', r.stdout)
        self.assertNotIn('KILL', self.log.read_text())

    def test_quiesce_preserves_uncertain_owner(self):
        active=self.root/'run/radio4g-bluetooth/reconnect.active'
        active.mkdir()
        r=self.run_service('quiesce')
        self.assertNotEqual(r.returncode,0)
        self.assertIn('confirmed=0',r.stdout)
        self.assertTrue(active.exists())
        self.assertTrue((active.parent/'reconnect.cancel').exists())

    def test_quiesce_idle_and_start_race(self):
        r=self.run_service('quiesce')
        self.assertEqual(r.returncode,0,r.stderr)
        self.assertIn('confirmed=1',r.stdout)
        (self.root/'run/radio4g-bluetooth/lock').mkdir()
        self.assertNotEqual(self.run_service('quiesce').returncode,0)

    @unittest.skipUnless(RUNNER, 'real runner supplied by CTest')
    def test_real_pending_helper_reaped_before_release(self):
        self.owned()
        (self.root/'proc/uptime').write_text('12.34 0\n')
        (self.root/'bin/radio4g-data').write_text('#!/bin/sh\necho 01:02:03:04:05:06\n')
        (self.root/'bin/sleep').write_text('#!/bin/sh\nexec /bin/sleep "$@"\n')
        (self.root/'bin/bluetoothctl').write_text('#!/bin/sh\nif [ "$3" = connect ]; then echo $$ > "$FIXTURE/helper.pid"; exec /bin/sleep 20; fi\necho Controller\n')
        self.script.write_text(self.script.read_text().replace('command timeout', '"'+RUNNER+'" --bt-run'))
        with (self.root/'start.log').open('w') as log:
            start=subprocess.Popen([self.script,'start'],env=self.env,stdout=log,stderr=log)
            self.assertEqual(start.wait(timeout=5),0)
            for _ in range(100):
                if (self.root/'helper.pid').exists(): break
                time.sleep(.02)
            pid=int((self.root/'helper.pid').read_text())
            self.assertTrue(Path(f'/proc/{pid}').exists())
            r=subprocess.run([self.script,'quiesce'],env=self.env,text=True,capture_output=True,timeout=8)
            self.assertEqual(r.returncode,0,r.stdout+r.stderr)
            self.assertFalse(Path(f'/proc/{pid}').exists())
            self.assertFalse((self.root/'run/radio4g-bluetooth/reconnect.active').exists())
            self.assertIn('release_confirmed=1',(self.root/'run/radio4g-bluetooth/reconnect.status').read_text())

    def test_unowned_stop_refused(self):
        self.assertNotEqual(self.run_service('stop').returncode, 0)
        self.assertFalse(self.log.exists())

    def test_owned_reused(self):
        self.owned()
        r = self.run_service('start')
        self.assertEqual(r.returncode, 0, r.stderr); self.assertIn('U27_SERVICES_READY', r.stdout)
        self.assertNotIn('KILL', self.log.read_text())

    def test_pid_reuse_refused(self):
        self.owned(); (self.root / 'proc/101/stat').write_text(' '.join(['1'] * 22))
        self.assertNotEqual(self.run_service('start').returncode, 0)
        self.assertNotIn('KILL', self.log.read_text())

    def test_early_exit_record_failure_retries_are_bounded(self):
        self.owned()
        (self.root/'proc/uptime').write_text('12.34 0\n')
        (self.root/'bin/pidof').write_text('#!/bin/sh\n[ "$1" != bluetoothd ] || echo 101\n')
        launch=self.root/'bin/bluealsa'
        launch.write_text('#!/bin/sh\necho launch >> "$CALLS"\nexit 42\n')
        launch.chmod(0o755)
        code=self.script.read_text()
        code=re.sub(r'record\(\) \{.*?\n\}', 'record() { return 1; }', code, flags=re.S)
        self.script.write_text(code)
        r=self.run_service('start')
        self.assertNotEqual(r.returncode,0)
        self.assertEqual(self.log.read_text().splitlines().count('launch'),3)
        self.assertEqual(r.stdout.count('status=42'),3)
        self.assertIn('unavailable after retries',r.stdout)
        self.assertNotIn('U27_SERVICES_READY',r.stdout)
        self.assertFalse((self.root/'run/radio4g-bluetooth/lock').exists())

    def test_running_unready_is_not_replaced(self):
        self.owned()
        (self.root/'bin/bluealsa-cli').write_text('#!/bin/sh\nexit 1\n')
        r=self.run_service('start')
        self.assertNotEqual(r.returncode,0)
        self.assertIn('running but not ready',r.stdout)
        self.assertNotIn('stage=bluealsa-launch',r.stdout)
        self.assertNotIn('KILL',self.log.read_text())

    def test_absent_hci_no_rebind(self):
        (self.root / 'sys/class/bluetooth/hci0').rmdir()
        r = self.run_service('start')
        self.assertNotEqual(r.returncode, 0); self.assertIn('POR required', r.stdout)
        self.assertFalse(self.log.exists())

    def test_foreign_connection_prevents_stop(self):
        self.owned(); (self.root / 'connected').write_text('Device 01:02:03:04:05:07 Foreign\n')
        r = self.run_service('stop')
        self.assertNotEqual(r.returncode, 0); self.assertIn('Connections remain', r.stdout)
        self.assertNotIn('KILL', self.log.read_text())

    def test_running_ui_prevents_stop(self):
        self.owned(); (self.root / 'run/radio4g-ui.lock').mkdir()
        self.assertNotEqual(self.run_service('stop').returncode, 0)
        self.assertFalse(self.log.exists())

    def test_owned_stop_preserves_bus_bonds_and_hci(self):
        self.owned()
        bonds = self.root / 'var/lib/bluetooth/foreign'; bonds.mkdir(parents=True)
        (bonds / 'info').write_text('existing bond')
        kill = self.root / 'bin/test-kill'
        kill.write_text('#!/bin/sh\necho "KILL $*" >> "$CALLS"\nrm "$FIXTURE/proc/$2/stat"\n')
        r = self.run_service('stop')
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertIn('bus=retained hci=bound wifi=untouched', r.stdout)
        self.assertEqual((bonds / 'info').read_text(), 'existing bond')
        self.assertTrue((self.root / 'run/dbus/system_bus_socket').is_socket())
        self.assertTrue((self.root / 'sys/class/bluetooth/hci0').is_dir())

if __name__ == '__main__': unittest.main()
