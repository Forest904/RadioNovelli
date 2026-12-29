"""Isolated text-only metadata adapter, run with a hard timeout by the worker."""
import json
import sys

from .stream_measure import open_stream


def field(obj, path):
    if not path:
        return ""
    for key in path.split("."):
        obj = obj[int(key)] if isinstance(obj, list) else obj[key]
    return " ".join(obj.split()) if isinstance(obj, str) else ""


def extract(payload, kind, artist_path, title_path):
    if len(payload) > 65536:
        return ""
    raw = payload.decode("utf-8-sig").strip()
    if kind == "json":
        obj = json.loads(raw)
        artist, title = field(obj, artist_path), field(obj, title_path)
    else:
        artist, title = "", " ".join(raw.split())
    if not title or any(c in artist + title for c in "<>") or "://" in artist + title:
        return ""
    value = f"{artist} — {title}" if artist else title
    return value if len(value) <= 300 else ""


if __name__ == "__main__":
    try:
        url, *options = json.load(sys.stdin)
        with open_stream(url) as response:
            if response.headers.get_content_type() in ("application/json", "text/plain", "text/json"):
                print(extract(response.read(65537), *options))
    except (ValueError, KeyError, IndexError, TypeError, OSError):
        pass
