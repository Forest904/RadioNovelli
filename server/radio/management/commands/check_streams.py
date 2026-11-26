import configparser
import subprocess
from urllib.parse import urljoin, urlsplit

from django.core.management.base import BaseCommand
from django.utils import timezone

from radio.models import Stream
from radio.observability import measured_job


def probe(url, depth=0):
    # Stream only a bounded prefix, also for endless live broadcasts.
    if depth > 2 or urlsplit(url).scheme not in {"http", "https"}:
        raise ValueError("Playlist")
    with subprocess.Popen(
        [
            "curl",
            "--disable",
            "--silent",
            "--fail",
            "--location",
            "--max-redirs",
            "3",
            "--proto",
            "=http,https",
            "--proto-redir",
            "=http,https",
            "--max-time",
            "6",
            "--",
            url,
        ],
        stdout=subprocess.PIPE,
    ) as process:
        try:
            prefix = process.stdout.read(2048)
        finally:
            process.kill()
    if not prefix:
        raise ValueError("Stream vuoto")
    path = urlsplit(url).path.lower()
    if prefix.lstrip().startswith(b"#EXTM3U") or path.endswith((".m3u", ".m3u8")):
        lines = prefix.decode("utf-8-sig").splitlines()
        if any(line.startswith("#EXT-X-") for line in lines):
            return url
        entry = next(
            (s.strip() for s in lines if s.strip() and not s.startswith("#")), None
        )
        if not entry:
            raise ValueError("Playlist vuota")
        return probe(urljoin(url, entry), depth + 1)
    if prefix.lower().startswith(b"[playlist]"):
        cfg = configparser.ConfigParser(interpolation=None, strict=False)
        cfg.read_string(prefix.decode())
        return probe(urljoin(url, cfg["playlist"]["file1"]), depth + 1)
    if prefix.lstrip().lower().startswith((b"<html", b"<!doctype")):
        raise ValueError("Pagina HTML")
    return url


class Command(BaseCommand):
    help = (
        "Check curator-supplied streams and resolve M3U/PLS drafts before publication"
    )

    @measured_job
    def handle(self, **options):
        for stream in Stream.objects.order_by("pk").iterator():
            try:
                resolved = probe(stream.url)
            except (ValueError, OSError, KeyError, configparser.Error):
                values = {"reachable": False}
            else:
                values = {"reachable": True, "resolved_url": resolved}
            Stream.objects.filter(pk=stream.pk, url=stream.url).update(
                checked_at=timezone.now(), **values
            )
