"""Private export archive and transactional AGCOM source revisions."""
import hashlib
import json
import os
import tempfile
from pathlib import Path

from django.conf import settings
from django.db import IntegrityError, connection, transaction
from django.utils import timezone

from ..catalog import encode
from ..models import AgcomEvent, AgcomExport, AgcomPlant, AgcomRevision, AgcomRun
from ..observability import log
from .geography import PROVINCES, area_name
from .workbook import MAX_BYTES, InvalidExport, parse

Status = AgcomRun.Status
EDITABLE = (Status.DRAFT, Status.INCOMPLETE, Status.INTERRUPTED)


def event(run, name, **details):
    detail = dict(job="agcom", run=run.pk, event=name, **details)
    AgcomEvent.objects.create(run=run, detail=detail)
    log.info("%s", json.dumps(detail, ensure_ascii=False))


def archive_path(digest):
    return settings.STATE / "agcom" / "originals" / f"{digest}.xls"


def read_original(digest, size):
    try:
        with archive_path(digest).open("rb") as source:
            data = source.read(MAX_BYTES + 1)
    except OSError as exc:
        raise InvalidExport("Originale mancante o illeggibile") from exc
    if len(data) != size or hashlib.sha256(data).hexdigest() != digest:
        raise InvalidExport("Dimensione o SHA-256 dell’originale non corrispondono")
    return data


def private_open(path, flags):
    return os.open(path, flags, 0o600)


def archive(content):
    if not content or len(content) > MAX_BYTES:
        raise InvalidExport("Dimensione dell’originale non valida")
    digest = hashlib.sha256(content).hexdigest()
    target = archive_path(digest)
    target.parent.mkdir(parents=True, exist_ok=True, mode=0o700)
    with tempfile.TemporaryDirectory(dir=target.parent, prefix=".agcom-") as temporary:
        staged = Path(temporary) / "original.xls"
        with open(staged, "wb", opener=private_open) as output:
            output.write(content)
            output.flush()
            os.fsync(output.fileno())
        try:
            os.link(staged, target)
        except FileExistsError:
            try:
                read_original(digest, len(content))
            except InvalidExport:
                # The exact bytes named by the digest repair a corrupt original.
                os.replace(staged, target)
        directory = os.open(target.parent, os.O_RDONLY | os.O_DIRECTORY)
        try:
            os.fsync(directory)
        finally:
            os.close(directory)
    return digest


def record_export(run, region, province, content, count, filename, origin, author=""):
    digest = archive(content) if content and origin == "browser" else ""
    try:
        rows = parse(content, region, province, count)
    except InvalidExport as exc:
        event(run, "export_rejected", region=region, province=province, origin=origin,
              filename=Path(filename).name[:255], sha256=digest, size=len(content),
              expected=count, error=str(exc))
        raise
    if content and not digest:
        digest = archive(content)
    AgcomExport.objects.update_or_create(
        run=run, region=region, province=province,
        defaults=dict(observed_at=timezone.now(), origin=origin, author=author,
                      expected_count=count, name=Path(filename).name[:255],
                      digest=digest, size=len(content)),
    )
    event(run, "export_validated", region=region, province=province, origin=origin,
          sha256=digest, expected=count, observed=len(rows), size=len(content))


def read_export(item):
    data = read_original(item.digest, item.size) if item.digest else b""
    return parse(data, item.region, item.province, item.expected_count)


@transaction.atomic
def upload(run_id, region, province, content, count, filename, author):
    run = AgcomRun.objects.select_for_update().get(pk=run_id)
    if run.status not in EDITABLE:
        raise InvalidExport("La run non accetta modifiche")
    if province and region not in run.provincial_regions:
        run.provincial_regions = sorted([*run.provincial_regions, region])
    if not province and region in run.provincial_regions:
        raise InvalidExport("Regione già configurata per il dettaglio provinciale")
    record_export(run, region, province, content, count, filename, "manual", author)
    run.status = Status.DRAFT
    run.error = ""
    run.save(update_fields=["provincial_regions", "status", "error"])


def queue(run_id, job):
    try:
        with transaction.atomic():
            run = AgcomRun.objects.select_for_update().get(pk=run_id)
            if run.status not in EDITABLE:
                raise InvalidExport("La run non è modificabile")
            run.status, run.job, run.error = Status.QUEUED, job, ""
            run.save(update_fields=["status", "job", "error"])
            event(run, "queued", operation=job)
    except IntegrityError as exc:
        raise InvalidExport("Un’altra acquisizione o verifica è già in coda o in esecuzione") from exc


def required_scopes(run):
    return [(region, province) for region, provinces in PROVINCES.items()
            for province in (provinces if region in run.provincial_regions else ("",))]


def collect(run):
    files = {(item.region, item.province): item for item in run.exports.all()}
    scopes = required_scopes(run)
    missing = [area_name(*scope) for scope in scopes if scope not in files]
    if missing:
        raise InvalidExport("Aree mancanti: " + ", ".join(missing))
    plants = {}
    totals = {}
    for scope in scopes:
        region, province = scope
        rows = read_export(files[scope])
        if plants.keys() & rows.keys():
            raise InvalidExport(f"ID impianto presente in più aree: {area_name(region, province)}")
        plants.update(rows)
        totals[region] = totals.get(region, 0) + len(rows)
    for region, total in run.region_totals.items():
        if totals[region] != total:
            raise InvalidExport(f"Totale provinciale discordante in {area_name(region)}: {totals[region]} su {total}")
    if not plants:
        raise InvalidExport("Snapshot nazionale vuoto")
    return plants.values()


@transaction.atomic
def finalize(run):
    run = AgcomRun.objects.select_for_update().get(pk=run.pk)
    if run.status != Status.RUNNING:
        raise InvalidExport("La run non è in esecuzione")
    plants = [(hashlib.sha256(encode(row)).hexdigest(), row) for row in collect(run)]
    digest = hashlib.sha256(encode(sorted(key for key, _ in plants))).hexdigest()
    revision, created = AgcomRevision.objects.get_or_create(digest=digest)
    if created:
        AgcomPlant.objects.bulk_create(
            [AgcomPlant(digest=key, **row) for key, row in plants],
            batch_size=500, ignore_conflicts=True,
        )
        membership = AgcomRevision.plants.through
        membership.objects.bulk_create(
            [membership(agcomrevision_id=revision.pk, agcomplant_id=key) for key, _ in plants],
            batch_size=500,
        )
    run.status, run.revision = Status.READY, revision
    run.save(update_fields=["status", "revision"])
    event(run, "ready", revision=revision.pk, sha256=digest, count=len(plants), new_revision=created)


def active_revision():
    return AgcomRevision.objects.filter(active=True).first()


def changes(revision, active):
    before = dict(active.plants.values_list("plant_id", "digest")) if active else {}
    after = dict(revision.plants.values_list("plant_id", "digest"))
    return {
        "Aggiunti": sorted(after.keys() - before.keys()),
        "Modificati": sorted(key for key in after.keys() & before.keys() if after[key] != before[key]),
        "Assenti": sorted(before.keys() - after.keys()),
    }


@transaction.atomic
def activate(run_id, expected_active, author):
    if connection.vendor == "postgresql":
        with connection.cursor() as cursor:
            cursor.execute("SELECT pg_advisory_xact_lock(%s)", [870003])
    run = AgcomRun.objects.select_for_update().get(pk=run_id)
    if run.status != Status.READY or not run.revision_id:
        raise InvalidExport("Verificare la run prima di attivarla")
    active = active_revision()
    if (active.pk if active else 0) != expected_active:
        raise InvalidExport("La revisione attiva è cambiata. Riesaminare le differenze")
    if active and active.pk == run.revision_id:
        return
    scopes = set(required_scopes(run))
    for item in run.exports.exclude(digest=""):
        if (item.region, item.province) in scopes:
            read_original(item.digest, item.size)
    if active:
        AgcomRevision.objects.filter(pk=active.pk).update(active=False)
    AgcomRevision.objects.filter(pk=run.revision_id).update(
        active=True, activated_at=timezone.now(), activated_by=author,
    )
    event(run, "activated", revision=run.revision_id, previous=expected_active, author=author)
