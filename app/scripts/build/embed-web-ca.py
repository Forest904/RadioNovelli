import sys
from pathlib import Path
data = Path(sys.argv[1]).read_bytes()
symbol = sys.argv[3] if len(sys.argv) > 3 else "radio_web_ca"
if not symbol.isascii() or not symbol.isidentifier():
    raise SystemExit("Invalid C symbol")
Path(sys.argv[2]).write_text(f'const unsigned char {symbol}[] = {{\n' +
    ',\n'.join(','.join(str(b) for b in data[i:i+32]) for i in range(0,len(data),32)) +
    f'\n}};\nconst unsigned int {symbol}_size = sizeof({symbol});\n')
