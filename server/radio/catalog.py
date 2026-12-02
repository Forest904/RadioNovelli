import hashlib
import json
import re
from collections import defaultdict

from django.core.exceptions import ValidationError
from django.db import connection, transaction
from django.utils import timezone

from .models import Artifact, Publication, Station


def encode(value):
    return json.dumps(
        value, ensure_ascii=False, sort_keys=True, separators=(",", ":")
    ).encode()


def artifact(content, mime):
    digest = hashlib.sha256(content).hexdigest()
    return Artifact.objects.get_or_create(
        digest=digest, defaults={"content": content, "mime": mime}
    )[0]


def descriptor(item):
    return {
        "url": "/artifacts/" + item.digest,
        "sha256": item.digest,
        "size": len(item.content),
    }


@transaction.atomic
def prepare(kind):
    rows = []
    station_kind = "web" if kind == "web-directory" else kind
    for s in (
        Station.objects.filter(kind=station_kind).order_by("pk").prefetch_related("streams", "directorystation_set")
    ):
        source = next(iter(s.directorystation_set.all()), None) if station_kind == "web" else None
        if kind == "web" and s.directory_only:
            continue
        if kind == "web-directory" and not s.directory_only:
            continue
        if not isinstance(s.aliases, list) or not all(
            isinstance(a, str) for a in s.aliases
        ):
            raise ValidationError("Alias non validi")
        row = {
            key: getattr(s, key)
            for key in (
                "name",
                "country",
                "region",
                "language",
                "genre",
                "website",
                "source",
                "rights",
            )
        }
        row.update(id=str(s.pk), aliases=s.aliases)
        if s.logo:
            row["logo"] = descriptor(artifact(bytes(s.logo), "image/png"))
        if station_kind == "web":
            if source:
                metadata = source.metadata
                for field in ("votes", "clickcount"):
                    value = metadata.get(field)
                    row[field] = value if type(value) is int and value >= 0 else 0
                row["genre"] = s.genre or ",".join(metadata.get("tags", []))
                row["language"] = s.language or ",".join(metadata.get("languages", []))
            if s.city:
                row["city"] = s.city
            streams = s.streams.order_by("priority", "pk")
            if kind == "web-directory":
                streams = [
                    stream for stream in streams
                    if stream.url == stream.directory_approved_url
                    and (not stream.resolved_url or stream.resolved_url == stream.directory_approved_url)
                    and stream.reachable is not False
                ]
                if not streams:
                    continue
            row["streams"] = [
                {
                    "url": stream.resolved_url or stream.url,
                    "codec": stream.codec,
                    "bitrate": stream.bitrate,
                    "priority": stream.priority,
                }
                for stream in streams
            ]
            if not row["streams"]:
                raise ValidationError("Stream mancante: " + s.name)
        else:
            if not isinstance(s.frequencies_khz, list) or not all(
                type(f) is int and 87500 <= f <= 108000 for f in s.frequencies_khz
            ):
                raise ValidationError("Frequenze FM non valide")
            if s.pi and not re.fullmatch("[A-Fa-f0-9]{4}", s.pi):
                raise ValidationError("PI non valido")
            row.update(
                pi=s.pi.upper(),
                frequencies_khz=s.frequencies_khz,
                match_names=sorted(
                    {
                        " ".join(a.casefold().split())
                        for a in [s.name, *s.aliases]
                        if a.strip()
                    }
                ),
            )
        rows.append(row)
    payload = artifact(
        encode({"schema": 1, "kind": kind, "stations": rows}), "application/json"
    )
    return payload


def current(kind):
    return Publication.objects.filter(kind=kind, active=True).order_by("-pk").first()


def review(kind, payload):
    active = current(kind)
    old = json.loads(bytes(active.artifact.content))["stations"] if active else []
    before = {s["id"]: s for s in old}
    rows = json.loads(bytes(payload.content))["stations"]
    after = {s["id"]: s for s in rows}
    changes = []
    names = defaultdict(list)
    for uid, station in after.items():
        if uid not in before:
            changes.append("Aggiunta: " + station["name"])
        elif before[uid] != station:
            changes.append(
                "Modificata: "
                + station["name"]
                + " ("
                + ", ".join(
                    k
                    for k in sorted(set(station) | set(before[uid]))
                    if station.get(k) != before[uid].get(k)
                )
                + ")"
            )
        if uid in before and station.get("streams") != before[uid].get("streams"):
            old_urls = [x["url"] for x in before[uid].get("streams", [])]
            new_urls = [x["url"] for x in station.get("streams", [])]
            if old_urls != new_urls:
                changes.append(f"Stream {station['name']}: {old_urls} -> {new_urls}")
        if not station.get("logo"):
            changes.append("Logo assente: " + station["name"])
        for alias in station.get("match_names", []):
            names[alias].append(station["name"])
    changes.extend(
        "Rimossa: " + s["name"] for uid, s in before.items() if uid not in after
    )
    changes.extend(
        "Alias condiviso " + k + ": " + ", ".join(v)
        for k, v in names.items()
        if len(v) > 1
    )
    from .models import Stream

    for stream in Stream.objects.filter(
        station__kind="web" if kind == "web-directory" else kind, reachable=False
    ).select_related("station"):
        changes.append(
            f"Stream irraggiungibile: {stream.station.name} {stream.url} ({stream.checked_at})"
        )
    return active.pk if active else 0, changes


def lock_catalog(kind):
    if connection.vendor == "postgresql":
        with connection.cursor() as cursor:
            cursor.execute(
                "SELECT pg_advisory_xact_lock(%s)", [870001 if kind == "fm" else 870002]
            )


@transaction.atomic
def activate(kind, payload, author, expected=None):
    lock_catalog(kind)
    active = current(kind)
    if expected is not None and expected != (active.pk if active else 0):
        raise ValidationError("Il catalogo attivo e cambiato. Ripetere la revisione.")
    return Publication.objects.create(
        kind=kind, artifact=payload, author=author, created_at=timezone.now()
    )


@transaction.atomic
def publish(kind):
    return activate(kind, prepare(kind), "")
