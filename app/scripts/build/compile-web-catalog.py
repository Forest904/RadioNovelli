#!/usr/bin/env python3
"""Compile a local snapshot into the app; never contacts streams or the network."""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path

spec = importlib.util.spec_from_file_location('prepare', Path(__file__).resolve().parents[2]/'scripts/dependencies/prepare-web-catalog.py')
prepare = importlib.util.module_from_spec(spec)
spec.loader.exec_module(prepare)


def compile_catalog(source, roma):
    raw = source.read_bytes()
    if len(raw) > 20_000_000:
        raise ValueError('Source too large')
    rows = prepare.normalize(json.loads(raw))
    selection = json.loads(roma.read_text(encoding='utf-8'))
    if selection.get('schema_version') != 1:
        raise ValueError('Invalid Roma schema')
    ids = {s['id'] for s in selection['stations'] if s.get('location_source')}
    def field(value, limit):
        if not isinstance(value, str):
            return ''
        value = ' '.join(value.split())
        # The current UI font covers Latin-1. Preserve the source JSON separately.
        value = value.encode('latin-1', errors='replace').decode('latin-1')
        if len(value.encode('utf-8')) > limit:
            raise ValueError('Catalog field exceeds runtime limit')
        return value
    lines = ['RADIO4G-WEB-1']
    for s in rows:
        if len(s['url'].encode('utf-8')) > 2048:
            raise ValueError('URL exceeds runtime limit')
        lines.append('\t'.join([field(s['id'], 80), field(s['name'], 256),
            s['url'], field(s['region_reported'], 128), field(s['codec_reported'], 32),
            str(int(s['directory_check_ok'])), str(int(s['id'] in ids))]))
    payload = ('\n'.join(lines) + '\n').encode('utf-8')
    if len(payload) > 4_000_000:
        raise ValueError('Catalog too large')
    return payload, hashlib.sha256(raw).hexdigest()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('source', type=Path)
    p.add_argument('roma', type=Path)
    p.add_argument('output', type=Path)
    args = p.parse_args()
    payload, digest = compile_catalog(args.source, args.roma)
    text = '/* Local snapshot SHA256: ' + digest + ' */\n'
    text += 'const unsigned char web_catalog_embedded[] = {\n'
    text += ',\n'.join(','.join(str(b) for b in payload[i:i+32]) for i in range(0,len(payload),32))
    text += '\n};\nconst unsigned long web_catalog_embedded_size = sizeof(web_catalog_embedded);\n'
    args.output.write_text(text, encoding='ascii')
    args.output.with_suffix('.tsv').write_bytes(payload)


if __name__ == '__main__':
    main()
