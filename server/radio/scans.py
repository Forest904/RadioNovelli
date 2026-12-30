"""One local-day scan per catalog, sharing jobs with interactive checks."""
from datetime import timedelta
from zoneinfo import ZoneInfo

from django.db import transaction
from django.utils import timezone

from .analysis_jobs import enqueue, fingerprint
from .catalog import catalog_lock, live_rows, stream_row
from .models import StaffWorkSession, CatalogScan, EditorialEvent, IssueNote, Station, Stream, StreamAnalysis, WebIssue
from .stability import ACTIVE


def candidates(job):
    if job.source:
        yield job.source.resolved_url
        yield job.source.url
    if job.station_id:
        for row in live_rows("web")[1]:
            if row["id"] == str(job.station_id):
                yield from (stream["url"] for stream in row["streams"])
                break
        streams = Stream.objects.filter(station_id=job.station_id, station__kind="web")
        yield from (stream_row(stream)["url"] for stream in streams)


@transaction.atomic
def schedule(now):
    local = now.astimezone(ZoneInfo("Europe/Rome"))
    if local.hour < 4 or CatalogScan.objects.filter(day=local.date()).exists():
        return
    catalog_lock()
    revision, rows = live_rows("web")
    if not revision:
        return
    scan, created = CatalogScan.objects.get_or_create(day=local.date(), defaults={"revision": revision})
    if not created:
        return
    jobs = {}
    for row in rows:
        job = enqueue(Station(pk=row["id"]), row["streams"][0]["url"], "repeat", automatic=True)
        jobs[row["id"]] = job.pk
    scan.jobs = jobs
    scan.save(update_fields=["jobs"])


@transaction.atomic
def reconcile(now):
    catalog_lock()
    for scan in CatalogScan.objects.select_for_update().filter(finished=None):
        jobs = StreamAnalysis.objects.in_bulk(scan.jobs.values())
        complete = True
        for pk, job_id in scan.jobs.items():
            job = jobs.get(job_id)
            if not job:
                continue
            if job.grade in ACTIVE:
                complete = False
            elif (not job.retry and job.finished and
                  (job.metrics.get("reason") in ("network", "timeout", "end") or
                   (job.grade == "unknown" and not job.metrics))):
                complete = False
                if now >= job.finished + timedelta(minutes=15):
                    url = next((u for u in candidates(job) if fingerprint(u) == job.fingerprint), None)
                    if url:
                        retry = enqueue(Station(pk=pk), url, "repeat", automatic=True, retry=True)
                        scan.jobs[pk] = retry.pk
                    else:
                        job.metrics = {"reason": "changed"}
                        job.save(update_fields=["metrics"])
        if complete:
            scan.finished = now
        scan.save(update_fields=["jobs", "finished"])


def cleanup(now):
    cutoff = now - timedelta(days=30)
    StaffWorkSession.objects.filter(updated__lt=cutoff).delete()
    CatalogScan.objects.filter(day__lt=cutoff.date()).delete()
    StreamAnalysis.objects.filter(finished__lt=cutoff).delete()
    EditorialEvent.objects.filter(created__lt=cutoff).delete()
    with transaction.atomic():
        for issue in WebIssue.objects.select_for_update().filter(closed__lt=now - timedelta(days=90)):
            notes = IssueNote.objects.filter(issue=issue)
            if notes.exists():
                issue.archived_users = notes.values("user_id").distinct().count()
                issue.operator = ""
                issue.save(update_fields=["archived_users", "operator"])
                notes.delete()
