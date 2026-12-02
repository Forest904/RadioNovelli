"""Bounded public stream evidence for directory candidates."""
import ipaddress
import re
import socket
import subprocess
from urllib.parse import urljoin, urlsplit

from django.utils import timezone

from .directory import web_url
from .models import DirectoryStation

PREFIX = 256 * 1024


def public_address(url):
    parsed = urlsplit(url)
    port = parsed.port or (443 if parsed.scheme == "https" else 80)
    if not web_url(url) or port not in (80, 443, 8000, 8080, 8443):
        raise ValueError("URL esterno non valido")
    for item in socket.getaddrinfo(parsed.hostname, port, type=socket.SOCK_STREAM):
        address = ipaddress.ip_address(item[4][0])
        if address.is_global and not address.is_multicast and not address.is_reserved:
            host, addr = parsed.hostname, str(address)
            if ":" in host:
                host = "[" + host + "]"
            if address.version == 6:
                addr = "[" + addr + "]"
            return f"{host}:{port}:{addr}"
    raise ValueError("Destinazione pubblica assente")


def read_prefix(url):
    for _ in range(4):
        address = public_address(url)
        command = [
            "curl", "--disable", "--noproxy", "*", "--silent", "--include",
            "--proto", "=http,https", "--resolve", address, "--connect-timeout", "4",
            "--max-time", "8", "--", url,
        ]
        with subprocess.Popen(command, stdout=subprocess.PIPE) as process:
            try:
                payload = process.stdout.read(PREFIX)
            finally:
                process.kill()
        header, marker, data = payload.partition(b"\r\n\r\n")
        status = re.match(rb"HTTP/[0-9.]+ (\d{3})", header)
        if not marker or not status:
            raise ValueError("Risposta HTTP incompleta")
        code = int(status[1])
        if code in (301, 302, 303, 307, 308):
            location = re.search(rb"^location:[ \t]*(.+?)\r?$", header, re.I | re.M)
            if not location:
                raise ValueError("Redirect senza destinazione")
            url = urljoin(url, location[1].decode("ascii"))
        elif code in (200, 206) and data:
            return url, data
        else:
            raise ValueError("Stream non raggiungibile")
    raise ValueError("Troppi redirect")


def audio_prefix(url):
    for _ in range(4):
        url, data = read_prefix(url)
        prefix = data.lstrip()
        if prefix.startswith(b"#EXTM3U"):
            if b"#EXT-X-KEY:" in prefix or b"#EXT-X-MAP:" in prefix:
                return None
            entries = [line.strip() for line in prefix.splitlines()
                       if line.strip() and not line.startswith(b"#")]
            if not entries:
                return None
            url = urljoin(url, entries[0].decode("utf-8"))
        elif prefix.lower().startswith(b"[playlist]"):
            entry = re.search(rb"^file1\s*=\s*(.+?)\r?$", prefix, re.I | re.M)
            if not entry:
                return None
            url = urljoin(url, entry[1].decode("utf-8"))
        else:
            return data
    return None


def inspect(candidate):
    url = candidate.resolved_url or candidate.url
    result = {"url": url, "checked_at": timezone.now().isoformat(),
              "reachable": False, "decodable": None}
    try:
        data = audio_prefix(url)
        result["reachable"] = True
        if data:
            decoded = subprocess.run(
                ["ffmpeg", "-nostdin", "-v", "error", "-protocol_whitelist", "pipe",
                 "-threads", "1", "-i", "pipe:0", "-map", "0:a:0", "-t", "1",
                 "-f", "s16le", "pipe:1"],
                input=data, capture_output=True, timeout=8, check=False,
            )
            result["decodable"] = bool(decoded.stdout)
    except (OSError, ValueError, subprocess.TimeoutExpired):
        pass
    DirectoryStation.objects.filter(
        pk=candidate.pk, url=candidate.url, resolved_url=candidate.resolved_url,
    ).update(probe=result)
