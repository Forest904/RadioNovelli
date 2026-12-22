"""Exercise the actual BlueZ snapshot helper with isolated host paths."""
import pathlib
import subprocess
import tempfile

SOURCE = pathlib.Path(__file__).resolve().parents[2] / 'packaging/persistent/data.sh'

def main():
    with tempfile.TemporaryDirectory(prefix='radio4g-u27-') as temporary:
        base = pathlib.Path(temporary)
        runtime = base / 'var/lib/bluetooth'
        runtime.mkdir(parents=True)
        store = base / 'persist/radio4g-data/v1'
        script = base / 'data.sh'
        script.write_text(SOURCE.read_text().replace('root=/persist/radio4g-data/v1', f'root={store}')
                          .replace('/var/lib/bluetooth', str(runtime))
                          .replace('/run/radio4g-bond-list', str(base / 'bond-list')))
        def run(*args):
            return subprocess.run(['sh', str(script), *args], check=True, capture_output=True, text=True).stdout
        adapter = runtime / 'AA:BB:CC:DD:EE:FF'
        device = adapter / '11:22:33:44:55:66'
        device.mkdir(parents=True)
        (device / 'info').write_text('[LinkKey]\nKey=private-test-value\n')
        run('save', '11:22:33:44:55:66')
        assert run('preferred').strip() == '11:22:33:44:55:66'
        (device / 'info').write_text('[LinkKey]\nKey=new-test-value\n')
        run('save', '11:22:33:44:55:66')
        active = (store / 'bt-current').resolve()
        (active / 'bond.tar').write_bytes(b'corrupted')
        for child in (device / 'info',): child.unlink()
        device.rmdir(); adapter.rmdir()
        assert 'restored=' in run('restore')
        assert (runtime / 'AA:BB:CC:DD:EE:FF/11:22:33:44:55:66/info').read_text().endswith('private-test-value\n')
        assert run('preferred').strip() == '11:22:33:44:55:66'
        assert 'private-test-value' not in run('restore')
        print('U27 BlueZ slots: save, corruption fallback, restore, private output passed')

if __name__ == '__main__': main()
