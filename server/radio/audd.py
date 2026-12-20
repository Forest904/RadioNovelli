import json
import re
import subprocess
import time
import uuid

from django.conf import settings
from django.db import DatabaseError
from django.db.models import F

from .models import AudDAttempts
from .observability import log


def upload(body, token):
    boundary = uuid.uuid4().hex
    fields = (
        f'--{boundary}\r\nContent-Disposition: form-data; name="api_token"\r\n\r\n'
        f'{token}\r\n--{boundary}\r\n'
        'Content-Disposition: form-data; name="file"; filename="clip.wav"\r\n'
        'Content-Type: audio/wav\r\n\r\n'
    ).encode()
    response = subprocess.run(
        [
            "curl", "--disable", "--silent", "--fail", "--max-time", "3.8",
            "--max-filesize", "65536", "--proto", "=https",
            "--header", f"Content-Type: multipart/form-data; boundary={boundary}",
            "--data-binary", "@-", "https://api.audd.io/",
        ],
        input=fields + body + f"\r\n--{boundary}--\r\n".encode(),
        capture_output=True, timeout=4, check=True,
    )
    return json.loads(response.stdout)


def normalize(payload):
    if not isinstance(payload, dict) or payload.get("status") != "success":
        raise ValueError("AudD error")
    result = payload.get("result")
    if result in (None, []):
        return None
    if not isinstance(result, dict):
        raise ValueError("AudD result")
    song = {}
    for key in ("title", "artist", "album"):
        value = result.get(key)
        if isinstance(value, str) and value.strip():
            song[key] = value.strip()[:180]
    if not {"title", "artist"} <= song.keys():
        raise ValueError("AudD metadata")
    date = result.get("release_date")
    if isinstance(date, str) and re.fullmatch(r"[0-9]{4}(?:-[0-9]{2}-[0-9]{2})?", date):
        song["year"] = int(date[:4])
    song["action"] = {"type": "youtube_search", "query": song["artist"]}
    return song


def recognize_clip(body):
    """Return a match and whether AudD definitively returned no match."""
    token = settings.AUDD_API_TOKEN
    if not token or settings.AUDD_MAX_ATTEMPTS <= 0:
        return None, False
    started = time.monotonic()
    outcome = "error"
    try:
        # A single conditional UPDATE reserves the attempt across workers.
        if not AudDAttempts.objects.filter(
            pk=1, attempted__lt=settings.AUDD_MAX_ATTEMPTS
        ).update(attempted=F("attempted") + 1):
            outcome = "budget_unavailable"
            return None, False
        song = normalize(upload(body, token))
        outcome = "match" if song else "no_match"
        return song, song is None
    except (DatabaseError, OSError, subprocess.SubprocessError, ValueError):
        return None, False
    finally:
        log.info("audd outcome=%s duration_ms=%d", outcome, (time.monotonic() - started) * 1000)
