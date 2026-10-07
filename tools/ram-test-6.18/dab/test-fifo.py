"""Check bounded FIFO writes and refusal of non-FIFOs without hardware."""
import os
from pathlib import Path
import subprocess
import tempfile

with tempfile.TemporaryDirectory() as directory:
    root = Path(directory); fifo = root / 'board.fifo'; binary = root / 'writer'
    subprocess.run(['gcc', '-std=c11', '-Wall', '-Wextra', '-Werror',
                    f'-DBOARD_FIFO="{fifo}"', str(Path(__file__).with_name('dab-fifo.c')),
                    '-o', str(binary)], check=True)
    def run(expected, name='dab_power'):
        result = subprocess.run([str(binary), name, '0'], capture_output=True, timeout=1)
        assert result.returncode == expected, result
    os.mkfifo(fifo)
    run(1)  # No reader: must not block in open.
    reader = os.open(fifo, os.O_RDONLY | os.O_NONBLOCK)
    run(0)
    assert os.read(reader, 100) == b'dab_power 0\n'
    writer = os.open(fifo, os.O_WRONLY | os.O_NONBLOCK)
    try:
        while True:
            os.write(writer, b'x' * 4096)
    except BlockingIOError:
        pass
    run(1)  # Full pipe: must not block in write.
    os.close(writer); os.close(reader)
    fifo.unlink(); fifo.write_text('preserve')
    run(1); assert fifo.read_text() == 'preserve'
    fifo.unlink(); fifo.symlink_to(root / 'absent')
    run(1); run(2, 'unknown_gpio')
    print('PASS FIFO: absent reader, atomic write, full pipe, regular file, symlink, invalid name')
