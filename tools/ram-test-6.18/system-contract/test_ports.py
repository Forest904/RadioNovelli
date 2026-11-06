import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[3]


class Ports(unittest.TestCase):
    def test_parent_and_interface_order(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp); sysfs = root / 'sys/class/tty'; sysfs.mkdir(parents=True)
            run = root / 'run'; run.mkdir()
            source = ROOT / 'tools/prototype-ui/persistent/cellular-common.sh'
            script = root / 'common.sh'
            script.write_text(source.read_text().replace('/sys/class/tty/', str(sysfs) + '/'))

            def port(parent, vendor, interface, tty):
                device = root / 'devices' / parent; device.mkdir(parents=True, exist_ok=True)
                (device / 'idVendor').write_text(vendor); (device / 'idProduct').write_text('0036')
                iface = device / ('interface-' + interface); iface.mkdir(exist_ok=True)
                (iface / 'bInterfaceNumber').write_text(interface)
                node = sysfs / tty; node.mkdir(); (node / 'device').symlink_to(iface)

            def select(kind):
                return subprocess.run(['sh', '-c', '. "$1"; "cellular_${2}_port"', 'test', str(script), kind],
                    env=dict(os.environ, CELLULAR_RUN=str(run)), capture_output=True, text=True)

            port('telit', '1bc7', '03', 'ttyACM1')
            port('telit', '1bc7', '00', 'ttyACM9')
            port('telit', '1bc7', '02', 'ttyACM2')
            port('telit', '1bc7', '01', 'ttyACM7')
            port('unrelated', 'ffff', '00', 'ttyACM0')
            self.assertEqual(select('at').stdout.strip(), '/dev/ttyACM9')
            self.assertEqual(select('data').stdout.strip(), '/dev/ttyACM1')
            (run / 'at-port').write_text('/dev/unverified')
            self.assertNotEqual(select('at').returncode, 0); (run / 'at-port').unlink()
            port('second-telit', '1bc7', '00', 'ttyACM4')
            self.assertNotEqual(select('at').returncode, 0)
            self.assertNotEqual(select('data').returncode, 0)


if __name__ == '__main__': unittest.main()
