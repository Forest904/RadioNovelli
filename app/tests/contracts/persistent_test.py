"""Host contract tests: real file/hash/rename operations, simulated mount/GPIO.

No block device access. Live filesystem durability and GPIO remain separate gates.
"""
import hashlib
import os
import re
from pathlib import Path
import subprocess
import tempfile
import shutil
import threading
import time
import unittest

SOURCE = Path(__file__).resolve().parents[2] / 'packaging/persistent/app.sh'


class PersistenceTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = Path(self.tmp.name)
        oldhash = hashlib.sha256(b'old executable').hexdigest()
        self.old = 'releases/' + oldhash
        for name in ('persist/app/' + self.old, 'run', 'tmp', 'proc/sys/kernel', 'sys/kernel/debug', 'bin'):
            (self.root / name).mkdir(parents=True, exist_ok=True)
        (self.root / 'proc/sys/kernel/tainted').write_text('0\n')
        self.gpio = self.root / 'sys/kernel/debug/gpio'
        self.gpio.write_text('ram-amp_unmute out lo\nram-amp_fault out hi\nram-amp_power out lo\nram-dab_power out lo\n')
        self.app = self.root / 'persist/app'
        (self.root / 'mounted').write_text('1')
        (self.app / self.old / 'radio4g-ui').write_bytes(b'old executable')
        (self.app / self.old / 'SHA256SUMS').write_text(f'{oldhash}  radio4g-ui\n')
        (self.app / 'current').symlink_to(self.old)
        for name, body in [('pidof', '[ "$1" = boardctl ] && echo 123'), ('mount', 'if [ "$#" -gt 0 ]; then echo "$*" >> "$TEST_MOUNTS"; fi; if [ "$#" -eq 0 ] && [ -e "' + str(self.root) + '/mounted" ]; then echo "/dev/mmcblk2p10 on ' + str(self.root) + '/persist type ext4 (ro,nosuid,nodev)"; fi'), ('umount', 'echo "umount $*" >> "$TEST_MOUNTS"; rm -f "' + str(self.root) + '/mounted"'), ('sync', ':'), ('radio4g-recover', '[ "$1" = sync-app ] && [ -d /proc/self/fd/7 ]')]:
            p = self.root / 'bin' / name
            p.write_text('#!/bin/sh\n' + body + '\n')
            p.chmod(0o755)
        code = SOURCE.read_text()
        code = re.sub(r'(?<![a-z])/(?:persist|run|proc|sys|tmp)(?=/|\b)',
                      lambda m: str(self.root) + m[0], code)
        code = code.replace('/usr/bin/radio4g-camera-service', str(self.root / 'bin/radio4g-camera-service'))
        code = code.replace('/usr/bin/radio4g-bluetooth', str(self.root / 'bin/radio4g-bluetooth'))
        code = code.replace('/usr/bin/radio4g-browser-runtime', str(self.root / 'bin/radio4g-browser-runtime'))
        code = code.replace('/etc/radio4g-device-identity', str(self.root / 'device-identity'))
        self.script = self.root / 'service'
        self.script.write_text(code)
        self.script.chmod(0o755)
        self.env = dict(os.environ, PATH=f'{self.root}/bin:' + os.environ['PATH'], TEST_MOUNTS=str(self.root / 'mounts'))
        self.new = self.root / 'tmp/new-app'
        self.new.write_bytes(b'new executable')
        self.sha = hashlib.sha256(self.new.read_bytes()).hexdigest()

    def tearDown(self):
        self.tmp.cleanup()

    def run_service(self, *args):
        return subprocess.run([str(self.script), *map(str, args)], env=self.env, capture_output=True, text=True)

    def install(self, data):
        self.new.write_bytes(data)
        digest = hashlib.sha256(data).hexdigest()
        result = self.run_service('update', self.new, digest)
        self.assertEqual(result.returncode, 0, result.stderr)
        return 'releases/' + digest

    def links(self):
        return tuple(os.readlink(self.app / name) for name in ('current', 'previous'))

    def inject(self, name, body):
        path = self.root / 'bin' / name
        path.write_text('#!/bin/sh\n' + body + '\n')
        path.chmod(0o755)
        return path

    def test_interrupted_selection(self):
        # A fresh service process sees only disk state after each fault.
        for operation in ('update', 'rollback'):
            for dest in ('selection.v1', 'previous', 'current'):
                for after in (False, True):
                    with self.subTest(operation=operation, dest=dest, after=after):
                        current = self.install(os.urandom(24))
                        before = self.links()
                        self.new.write_bytes(os.urandom(24))
                        digest = hashlib.sha256(self.new.read_bytes()).hexdigest()
                        target = before[1] if operation == 'rollback' else 'releases/' + digest
                        move = self.inject('mv', f'''
if [ "$3" = "{self.app}/{dest}" ]; then
    {('/usr/bin/mv "$@" || exit 2' if after else ':')}
    exit 1
fi
exec /usr/bin/mv "$@"''')
                        result = self.run_service(operation, self.new, digest)
                        self.assertNotEqual(result.returncode, 0)
                        move.unlink()
                        expected = (target, current) if dest == 'current' and after else before
                        # Retry with the selected binary, which must be idempotent.
                        for _ in range(2):
                            self.install((self.app / expected[0] / 'radio4g-ui').read_bytes())
                            self.assertEqual(self.links(), expected)
                        self.assertEqual(self.run_service('rollback').returncode, 0)
                        self.assertEqual(self.links(), expected[::-1])

    def test_recover_on_start(self):
        current = self.install(b'second')
        self.new.write_bytes(b'third')
        move = self.inject('mv', 'case "$2" in */current.new) exit 1;; esac\nexec /usr/bin/mv "$@"')
        self.assertNotEqual(self.run_service('update', self.new, hashlib.sha256(b'third').hexdigest()).returncode, 0)
        self.assertEqual(self.links(), (current, current))
        move.unlink()
        # No fake touch device: start stops after recovery, before launch.
        self.assertNotEqual(self.run_service('start').returncode, 0)
        self.assertEqual(self.links(), (current, self.old))

    def test_refuse_ambiguous_or_damaged_selection(self):
        (self.app / 'previous').symlink_to(self.old)
        self.assertNotEqual(self.run_service('rollback').returncode, 0)
        self.install(b'second')
        before = self.links()
        path = self.app / 'selection.v1'
        path.write_bytes(path.read_bytes()[:-5])
        self.assertNotEqual(self.run_service('rollback').returncode, 0)
        self.assertEqual(self.links(), before)

    def test_no_space_or_busy_writer(self):
        import fcntl
        with (self.root / 'run/radio4g-data.lock').open('w') as lock:
            fcntl.flock(lock, fcntl.LOCK_EX)
            self.assertNotEqual(self.run_service('update', self.new, self.sha).returncode, 0)
        self.inject('df', 'echo "mock 1 1 0 100% /"')
        self.assertNotEqual(self.run_service('update', self.new, self.sha).returncode, 0)
        self.assertFalse((self.root / 'mounts').exists())

    def test_sync_failure_still_attempts_ro(self):
        self.inject('radio4g-recover', 'if [ -e "$TEST_MOUNTS" ]; then exit 1; fi')
        self.assertNotEqual(self.run_service('update', self.new, self.sha).returncode, 0)
        self.assertIn('remount,ro', (self.root / 'mounts').read_text())
        self.assertEqual(os.readlink(self.app / 'current'), self.old)

    def test_failed_ro_keeps_journal(self):
        with (self.root / 'bin/mount').open('a') as f:
            f.write('if [ "$2" = remount,ro ]; then exit 1; fi\n')
        self.assertNotEqual(self.run_service('update', self.new, self.sha).returncode, 0)
        self.assertTrue((self.app / 'selection.v1').exists())
        self.assertEqual(self.links(), ('releases/' + self.sha, self.old))

    def test_update_and_rollback(self):
        result = self.run_service('update', self.new, self.sha)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(os.readlink(self.app / 'current'), f'releases/{self.sha}')
        self.assertEqual(os.readlink(self.app / 'previous'), self.old)
        self.assertEqual((self.app / 'current/radio4g-ui').read_bytes(), b'new executable')
        self.assertIn('remount,ro', (self.root / 'mounts').read_text())
        personal = self.root / 'persist/radio4g-data/v1'
        personal.mkdir(parents=True)
        records = {'favorites.v1': b'saved stations', 'eq-presets.v1': b'saved curves'}
        for name, body in records.items():
            (personal / name).write_bytes(body)
        result = self.run_service('rollback')
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(os.readlink(self.app / 'current'), self.old)
        result = self.run_service('update', self.new, self.sha)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(os.readlink(self.app / 'current'), f'releases/{self.sha}')
        for name, body in records.items():
            self.assertEqual((personal / name).read_bytes(), body)

    def test_uncertain_reconnect_refuses_all_unmounts(self):
        helper=self.root/'bin/radio4g-bluetooth'
        helper.write_text('#!/bin/sh\n[ "$1" = quiesce ] || exit 2\nexit 1\n')
        helper.chmod(0o755)
        self.assertNotEqual(self.run_service('shutdown').returncode,0)
        self.assertFalse((self.root/'mounts').exists())
        self.assertTrue((self.root/'mounted').exists())

    def test_bad_hash_no_write(self):
        self.assertNotEqual(self.run_service('update', self.new, '0' * 64).returncode, 0)
        self.assertFalse((self.root / 'mounts').exists())
        self.assertEqual(os.readlink(self.app / 'current'), self.old)

    def test_retry_interrupted_copy_and_activation_in_lte_slot(self):
        slot = self.root / 'persist/bundles/p4-bb4720d565220646/app'
        slot.parent.mkdir(parents=True)
        self.app.rename(slot)
        (self.root / 'run/radio4g-app-root').write_text(str(slot) + '\n')
        stage = slot / 'releases' / f'.{self.sha}.staging'
        stage.mkdir()
        (stage / 'radio4g-ui').write_bytes(b'truncated')
        (slot / 'previous.new').symlink_to(self.old)
        (slot / 'current.new').symlink_to(self.old)
        result = self.run_service('update', self.new, self.sha)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertFalse(stage.exists())
        self.assertEqual((slot / 'current/radio4g-ui').read_bytes(), self.new.read_bytes())
        result = self.run_service('rollback')
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual((slot / 'current/radio4g-ui').read_bytes(), b'old executable')

    def test_copy_failure_preserves_current_and_retries(self):
        copy = self.root / 'bin/cp'
        copy.write_text('#!/bin/sh\nprintf partial > "$2"\nexit 1\n')
        copy.chmod(0o755)
        self.assertNotEqual(self.run_service('update', self.new, self.sha).returncode, 0)
        self.assertFalse((self.app / 'releases' / self.sha).exists())
        self.assertEqual(os.readlink(self.app / 'current'), self.old)
        self.assertIn('remount,ro', (self.root / 'mounts').read_text())
        copy.unlink()
        self.assertEqual(self.run_service('update', self.new, self.sha).returncode, 0)

    def identity_helpers(self):
        (self.root / 'device-identity').write_text('radio4g-device-v1 current current-p4\n')
        for name in ('radio4g-camera-service', 'radio4g-camera', 'radio4g-microphone'):
            helper = self.root / 'bin' / name
            helper.write_text('#!/bin/sh\necho "radio4g-device-v1 current current-p4"\n')
            helper.chmod(0o755)

    def test_old_device_update_refused_before_stop_or_write(self):
        self.identity_helpers()
        self.new.write_text('#!/bin/sh\ncase "$1" in --camera-api) echo radio4g-camera-v1;; *) echo "radio4g-device-v1 old old-p4";; esac\n')
        self.new.chmod(0o755)
        digest = hashlib.sha256(self.new.read_bytes()).hexdigest()
        self.assertNotEqual(self.run_service('update', self.new, digest).returncode, 0)
        self.assertFalse((self.root / 'mounts').exists())

    def test_current_device_update_accepted(self):
        self.identity_helpers()
        self.new.write_text('#!/bin/sh\ncase "$1" in --camera-api) echo radio4g-camera-v1;; *) echo "radio4g-device-v1 current current-p4";; esac\n')
        self.new.chmod(0o755)
        digest = hashlib.sha256(self.new.read_bytes()).hexdigest()
        result = self.run_service('update', self.new, digest)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_unsafe_gpio_no_write(self):
        self.gpio.write_text('ram-amp_power out hi\n')
        self.assertNotEqual(self.run_service('update', self.new, self.sha).returncode, 0)
        self.assertFalse((self.root / 'mounts').exists())

    def test_stale_lock_no_write(self):
        (self.root / 'run/radio4g-ui.lock').mkdir()
        self.assertNotEqual(self.run_service('update', self.new, self.sha).returncode, 0)
        self.assertFalse((self.root / 'mounts').exists())

    def stopped_process(self, confirmed):
        executable = self.app / self.old / 'radio4g-ui'
        shutil.copyfile('/bin/sleep', executable)
        executable.chmod(0o755)
        child = subprocess.Popen([str(executable), '30'])
        proc = self.root / 'proc' / str(child.pid)
        proc.mkdir()
        (proc / 'exe').symlink_to(executable)
        lock = self.root / 'run/radio4g-ui.lock'
        lock.mkdir()
        (lock / 'pid').write_text(str(child.pid))
        def reap():
            child.wait()
            (proc / 'exe').unlink()
            if confirmed:
                # The service parent may publish its receipt after wait().
                time.sleep(.3)
                (self.root / 'run/radio4g-app.clean').touch()
                (lock / 'pid').unlink()
                lock.rmdir()
        watcher = threading.Thread(target=reap)
        watcher.start()
        try:
            result = subprocess.run([str(self.script), 'stop'], env=self.env,
                capture_output=True, text=True, timeout=4)
        finally:
            if child.poll() is None: child.terminate()
            watcher.join(timeout=2)
        self.assertEqual(lock.exists(), not confirmed)
        self.assertFalse((self.root / 'mounts').exists())
        return result

    def test_failed_exit_does_not_wait_six_minutes(self):
        result = self.stopped_process(False)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('process exited', result.stdout)
        self.assertFalse((self.root / 'run/radio4g-app.clean').exists())

    def test_stop_waits_for_delayed_cleanup_receipt(self):
        result = self.stopped_process(True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_corrupt_rollback_no_write(self):
        (self.app / 'previous').symlink_to(self.old)
        (self.app / self.old / 'radio4g-ui').write_bytes(b'corrupted')
        self.assertNotEqual(self.run_service('rollback').returncode, 0)
        self.assertFalse((self.root / 'mounts').exists())

    def test_shutdown_sync_and_unmount(self):
        result = self.run_service('shutdown')
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('U24_STORAGE_UNMOUNTED', result.stdout)
        self.assertIn('umount', (self.root / 'mounts').read_text())
        self.assertFalse((self.root / 'mounted').exists())

    def test_shutdown_refuses_unmounted_storage(self):
        (self.root / 'mounted').unlink()
        self.assertNotEqual(self.run_service('shutdown').returncode, 0)

    def test_shutdown_runtime_before_storage(self):
        helper = self.root / 'bin/radio4g-browser-runtime'
        helper.write_text('#!/bin/sh\n[ "$1" = stop ] || exit 2\necho runtime-stop >> "$TEST_MOUNTS"\n')
        helper.chmod(0o755)
        result = self.run_service('shutdown')
        self.assertEqual(result.returncode, 0, result.stderr)
        events = (self.root / 'mounts').read_text()
        self.assertLess(events.index('runtime-stop'), events.index('umount'))

    def test_shutdown_runtime_failure_preserves_storage(self):
        helper = self.root / 'bin/radio4g-browser-runtime'
        helper.write_text('#!/bin/sh\nexit 1\n')
        helper.chmod(0o755)
        result = self.run_service('shutdown')
        self.assertNotEqual(result.returncode, 0)
        self.assertNotIn('U24_STORAGE_UNMOUNTED', result.stdout)
        self.assertTrue((self.root / 'mounted').exists())

    def test_shutdown_refuses_unmount_error(self):
        unmount = self.root / 'bin/umount'
        unmount.write_text('#!/bin/sh\nexit 1\n')
        self.assertNotEqual(self.run_service('shutdown').returncode, 0)
        self.assertTrue((self.root / 'mounted').exists())

    def test_shutdown_refuses_residual_player(self):
        pidof = self.root / 'bin/pidof'
        pidof.write_text('#!/bin/sh\necho 123\n')
        self.assertNotEqual(self.run_service('shutdown').returncode, 0)
        self.assertTrue((self.root / 'mounted').exists())


if __name__ == '__main__':
    unittest.main()
