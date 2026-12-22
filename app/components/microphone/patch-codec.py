"""Expose the existing MAX98089 EXTMIC selector as an ALSA mixer control.

The vendor-derived driver declares an orphan DAPM mux with no routes. Its
control is consequently absent on the observed radio. This adds a normal
regmap-backed enum for the same register bits, without changing DAPM or FM.
"""
import hashlib
import sys
from pathlib import Path


def main():
    codec = Path(sys.argv[1]) / 'sound/soc/codecs/max98088.c'
    data = codec.read_bytes()
    expected = 'a00f4ee61c9e4cbade80fffbb793935c3a46aa525ec77f8b90c0423414b05f1d'
    assert hashlib.sha256(data).hexdigest() == expected, 'unexpected codec source'
    marker = b'       SOC_ENUM("DAI1 Filter Mode", max98088_filter_mode_enum),'
    assert data.count(marker) == 1
    data = data.replace(marker, b'       SOC_ENUM("External MIC Route", max98088_extmic_enum),\n' + marker)
    codec.write_bytes(data)
    print('MAX98089 External MIC Route control added; original source SHA-256', expected)


if __name__ == '__main__':
    main()
