#!/usr/bin/env python3
"""PC-only Radio Browser snapshot. No station playback or radio writes."""
import argparse
import datetime
import hashlib
import json
from pathlib import Path
import random
import socket
import urllib.request
from urllib.parse import urlsplit


def fetch():
    servers = set()
    for info in socket.getaddrinfo('all.api.radio-browser.info', 443):
        try:
            host = socket.gethostbyaddr(info[4][0])[0]
            if host.endswith('.api.radio-browser.info'):
                servers.add(host)
        except OSError:
            pass
    servers = sorted(servers)
    random.shuffle(servers)
    for host in servers:
        url = f'https://{host}/json/stations/bycountrycodeexact/IT?limit=10000&order=name'
        try:
            request = urllib.request.Request(url, headers={'User-Agent': 'RadioNovelli-CatalogBuilder/1.0'})
            with urllib.request.urlopen(request, timeout=30) as response:
                raw = response.read(20_000_001)
            if (len(raw) > 20_000_000 or not isinstance(json.loads(raw), list)
                    or len(json.loads(raw)) >= 10000):
                raise ValueError('Invalid or oversized catalog')
            return url, raw
        except (OSError, ValueError) as error:
            print(f'{host}: {type(error).__name__}')
    raise RuntimeError('No available Radio Browser server')


def valid_url(value):
    if not isinstance(value, str):
        return False
    try:
        parsed = urlsplit(value)
        return (parsed.scheme in ('http', 'https') and bool(parsed.hostname)
                and not parsed.username and not parsed.password
                and (parsed.port is None or 0 < parsed.port <= 65535)
                and not any(char.isspace() or ord(char) < 32 for char in value))
    except ValueError:
        return False


def normalize(rows):
    if not isinstance(rows, list) or len(rows) > 10000:
        raise ValueError('Invalid source catalog')
    stations, seen, ids = [], set(), set()
    for row in sorted((r for r in rows if isinstance(r, dict)),
                      key=lambda r: str(r.get('stationuuid', ''))):
        url = row.get('url_resolved') or row.get('url', '')
        name = row.get('name', '')
        name = name.strip() if isinstance(name, str) else ''
        identifier = row.get('stationuuid')
        if (row.get('countrycode') != 'IT' or not isinstance(identifier, str)
                or not identifier or identifier in ids or not name
                or not valid_url(url) or url in seen):
            continue
        seen.add(url)
        ids.add(identifier)
        stations.append(dict(id=identifier, name=name, url=url,
            homepage=row.get('homepage', ''), region_reported=row.get('state', ''),
            tags_reported=row.get('tags', ''), codec_reported=row.get('codec', ''),
            bitrate_reported=row.get('bitrate', 0), hls_reported=row.get('hls', 0),
            directory_check_ok=row.get('lastcheckok') == 1,
            directory_check_at=row.get('lastchecktime_iso8601', ''),
            device_verified=False))
    return sorted(stations, key=lambda row: (row['name'].casefold(), row['id']))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    parser.add_argument('--input', type=Path, help='Rebuild offline from saved source JSON')
    args = parser.parse_args()
    if args.input:
        source, raw = 'offline Radio Browser snapshot', args.input.read_bytes()
    else:
        source, raw = fetch()
    rows = json.loads(raw)
    stations = normalize(rows)
    args.output.mkdir(parents=True, exist_ok=True)
    (args.output / 'radio-browser-it.json').write_bytes(raw)
    catalog = dict(schema_version=1, source=source,
        source_sha256=hashlib.sha256(raw).hexdigest(),
        prepared_at=datetime.datetime.now(datetime.timezone.utc).isoformat(),
        location='Roma, Italia', completeness='Directory snapshot; not exhaustive',
        stations=stations)
    (args.output / 'catalog-it.json').write_text(
        json.dumps(catalog, ensure_ascii=False, indent=2) + '\n', encoding='utf-8')
    print(f'{len(rows)} source entries; {len(stations)} distinct stream URLs; '
          f'{sum(s["directory_check_ok"] for s in stations)} directory checks OK; '
          '0 verified on device')


if __name__ == '__main__':
    main()
