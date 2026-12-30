import hashlib
import json
import re
from collections import defaultdict

from django.core.exceptions import ValidationError
from django.db import connection, transaction

from .catalog_payload import encode, snapshot_bytes, validate_assets
from .editorial_v1 import VOCAB, normalize
from .models import Artifact, CatalogHead, Station

KINDS = ("fm", "web")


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


def stream_row(stream):
    url = stream.url if stream.directory_approved_url == stream.url else (stream.resolved_url or stream.url)
    return dict(url=url, codec=stream.codec, bitrate=stream.bitrate, priority=stream.priority)


def station_row(s):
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
    if s.kind == "web":
        s.clean()
        source = s.directorystation_set.order_by("pk").first()
        if source:
            metadata = source.metadata
            for field in ("votes", "clickcount"):
                value = metadata.get(field)
                row[field] = value if type(value) is int and value >= 0 else 0
            row["language"] = s.language or ",".join(metadata.get("languages", []))
        for field in VOCAB:
            value = getattr(s, field)
            if value:
                row[field] = value
        row = normalize(row)
        if s.city:
            row["city"] = s.city
        streams = s.streams.order_by("priority", "pk")
        row["streams"] = [stream_row(stream) for stream in streams]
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
        transmitters = [
            entry for entry in s.agcom_transmitters if entry["frequency_khz"] in s.frequencies_khz
        ]
        if transmitters:
            row["agcom_transmitters"] = sorted(
                transmitters, key=lambda entry: (entry["frequency_khz"], entry["plant_id"]),
            )
    return row


def catalog_lock():
    # A Web change and an FM change share the radio's total asset budget.
    if connection.vendor == "postgresql":
        with connection.cursor() as cursor:
            cursor.execute("SELECT pg_advisory_xact_lock(870001)")
            cursor.execute("SELECT pg_advisory_xact_lock(870002)")


def active_heads():
    return CatalogHead.objects.select_related("artifact").in_bulk(KINDS)


def snapshot_rows(head):
    return json.loads(bytes(head.artifact.content))["stations"] if head else []


@transaction.atomic
def update_catalog(stations=(), remove=()):
    """Apply only the supplied station edits to the live catalogs."""
    catalog_lock()
    heads = active_heads()
    changes = defaultdict(dict)
    for kind, pk in remove:
        changes[kind][str(pk)] = None
    for station in stations:
        other = "fm" if station.kind == "web" else "web"
        changes[other][str(station.pk)] = None
        changes[station.kind][str(station.pk)] = station_row(station)
    save_catalog_changes(heads, changes)
    for withdrawn in (True, False):
        ids = [pk for pk, row in changes.get("web", {}).items() if (row is None) == withdrawn]
        if ids:
            Station.objects.filter(pk__in=ids, kind="web").exclude(withdrawn=withdrawn).update(withdrawn=withdrawn)


@transaction.atomic
def update_web_logo(station):
    catalog_lock()
    heads = active_heads()
    pk = str(station.pk)
    for row in snapshot_rows(heads.get("web")):
        if row["id"] == pk:
            row["logo"] = descriptor(artifact(bytes(station.logo), "image/png"))
            save_catalog_changes(heads, {"web": {pk: row}})
            return True
    return False


def save_catalog_changes(heads, changes):
    bodies, combined = {}, []
    for kind in KINDS:
        head = heads.get(kind)
        rows = snapshot_rows(head)
        kind_changes = changes.get(kind, {})
        if not head and not any(row is not None for row in kind_changes.values()):
            combined.append((b"", []))
            continue
        if kind in changes:
            index = {row["id"]: row for row in rows}
            for pk, row in kind_changes.items():
                if row is None:
                    index.pop(pk, None)
                else:
                    index[pk] = row
            rows = sorted(index.values(), key=lambda row: row["id"])
            body = bodies[kind] = snapshot_bytes(kind, rows)
        else:
            body = bytes(head.artifact.content) if head else b""
        combined.append((body, rows))
    validate_assets(combined)
    for kind, body in bodies.items():
        head = heads.get(kind)
        digest = hashlib.sha256(body).hexdigest()
        if head and head.artifact_id == digest:
            continue
        CatalogHead.objects.update_or_create(
            kind=kind, defaults={"artifact": artifact(body, "application/json")}
        )


def live_rows(kind):
    head = CatalogHead.objects.select_related("artifact").filter(pk=kind).first()
    return head.artifact_id if head else None, snapshot_rows(head)


def publish(kind):
    """Populate fixtures from explicitly seeded stations."""
    update_catalog(Station.objects.filter(kind=kind).order_by("pk"))
