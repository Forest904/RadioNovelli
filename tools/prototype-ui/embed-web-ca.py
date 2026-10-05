import sys
from pathlib import Path
data = Path(sys.argv[1]).read_bytes()
Path(sys.argv[2]).write_text('const unsigned char radio_web_ca[] = {\n' +
    ',\n'.join(','.join(str(b) for b in data[i:i+32]) for i in range(0,len(data),32)) +
    '\n};\nconst unsigned int radio_web_ca_size = sizeof(radio_web_ca);\n')
