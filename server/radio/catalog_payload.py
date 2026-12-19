"""Limits of the RADIO4G snapshot and connected-client cache formats."""

import json
from urllib.parse import urlsplit

from django.core.exceptions import ValidationError

MAX_STATIONS = 10000
MAX_SNAPSHOT = 4_000_000
MAX_ASSETS = 1024
MAX_IMAGE = 524_288
MAX_TOTAL = 16_000_000


def encode(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, separators=(",", ":")).encode()


def stream_url_valid(url):
    try:
        split = urlsplit(url)
        return (
            url.startswith(("http://", "https://")) and bool(split.hostname)
            and len(url.encode()) <= 2048
            and not any(ord(ch) <= 32 or ord(ch) == 127 or ch in "@\\" for ch in url)
            and (split.port is None or split.port > 0)
        )
    except (ValueError, UnicodeError):
        return False


def cell(value, limit, required=False):
    return (isinstance(value, str) and (value or not required)
            and len(value.encode()) <= limit and not any(ord(ch) < 32 or ord(ch) == 127 for ch in value))


def snapshot_bytes(kind, rows):
    body = encode({"schema": 1, "kind": kind, "stations": rows})
    if len(rows) > MAX_STATIONS or len(body) > MAX_SNAPSHOT:
        raise ValidationError("Il catalogo supera i limiti del client radio.")
    urls = set()
    for row in rows:
        if not cell(row["id"], 80, True) or not cell(row["name"], 256, True):
            raise ValidationError("Identificativo o nome stazione incompatibile con la radio.")
        if kind == "web":
            stream = row["streams"][0]
            url = stream["url"]
            if not stream_url_valid(url) or not cell(row.get("region", ""), 128) or not cell(stream.get("codec", ""), 32):
                raise ValidationError(f"Indirizzo, regione o codec incompatibile con la radio: {row['name']}.")
            if url in urls:
                raise ValidationError(f"Lo stream principale di {row['name']} è già presente nel catalogo Web.")
            urls.add(url)
    return body


def validate_assets(snapshots):
    logos = {
        row["logo"]["sha256"]: row["logo"]["size"]
        for _, rows in snapshots for row in rows if row.get("logo")
    }
    if (len(logos) + 2 > MAX_ASSETS or sum(logos.values()) + sum(len(body) for body, _ in snapshots) > MAX_TOTAL
            or any(size > MAX_IMAGE for size in logos.values())):
        raise ValidationError("Il catalogo e i loghi superano i limiti del client radio.")
