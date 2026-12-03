"""Run one manually requested operation at a time for this server."""
import asyncio
import fcntl
import time
from contextlib import contextmanager

from django.conf import settings
from django.db import close_old_connections, transaction

from ..models import AgcomRun
from ..observability import log
from .browser import RegionalLimit, TransientPortalError, Portal, browser_context, load_profile
from .geography import PROVINCES, area_name
from .pipeline import Status, event, finalize, read_export, record_export
from .workbook import CountMismatch, InvalidExport


@contextmanager
def exclusive_worker():
    with (settings.STATE / "agcom-worker.lock").open("a") as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError as exc:
            raise InvalidExport("Un altro worker AGCOM ha già il lock") from exc
        yield


def acquire_scope(run, query, region, province=""):
    existing = run.exports.filter(region=region, province=province).first()
    if existing:
        try:
            read_export(existing)
        except InvalidExport as exc:
            event(run, "checkpoint_invalid", region=region, province=province, error=str(exc))
        else:
            event(run, "checkpoint_reused", region=region, province=province,
                  sha256=existing.digest, count=existing.expected_count)
            return
    for attempt in (1, 2):
        started = time.monotonic()
        try:
            result = query(region, province)
        except InvalidExport as exc:
            event(run, "query_failed", region=region, province=province, attempt=attempt,
                  duration_ms=round((time.monotonic() - started) * 1000), error=str(exc))
            if attempt == 2 or not isinstance(exc, TransientPortalError):
                raise
            time.sleep(10)
        else:
            event(run, "query_completed", region=region, province=province, attempt=attempt,
                  duration_ms=round((time.monotonic() - started) * 1000), count=result.count)
            try:
                record_export(run, region, province, result.content, result.count, result.name, "browser")
            except CountMismatch as exc:
                if province:
                    raise
                raise RegionalLimit(result.count) from exc
            return


def acquire_run(run, query, force_provincial):
    for region, provinces in PROVINCES.items():
        if region not in run.provincial_regions:
            if region in force_provincial:
                run.provincial_regions = sorted([*run.provincial_regions, region])
                run.save(update_fields=["provincial_regions"])
            else:
                try:
                    acquire_scope(run, query, region)
                except RegionalLimit as limit:
                    # If the portlet explicitly reports truncation, its total
                    # may be absent. The complete province inventory is required.
                    if limit.total is not None:
                        run.region_totals[region] = limit.total
                    run.provincial_regions = sorted([*run.provincial_regions, region])
                    run.save(update_fields=["provincial_regions", "region_totals"])
                    event(run, "province_fallback", region=region, expected=limit.total)
        if region in run.provincial_regions:
            for province in provinces:
                try:
                    acquire_scope(run, query, region, province)
                except InvalidExport as exc:
                    raise InvalidExport(f"{area_name(region, province)}: {exc}") from exc


def crawl(run):
    profile = load_profile()
    with asyncio.Runner() as loop:
        browser = browser_context()
        context, temporary = loop.run(browser.__aenter__())
        try:
            portal = Portal(context, temporary, profile)

            def query(region, province):
                return loop.run(portal.acquire(region, province))

            acquire_run(run, query, profile["force_provincial"])
        finally:
            loop.run(browser.__aexit__(None, None, None))


def recover_interrupted():
    for run in AgcomRun.objects.filter(status=Status.RUNNING):
        run.status = Status.INTERRUPTED
        run.error = "Il worker precedente si è fermato. È possibile riprendere la run"
        run.save(update_fields=["status", "error"])
        event(run, "interrupted")


def next_run():
    with transaction.atomic():
        run = AgcomRun.objects.select_for_update().filter(status=Status.QUEUED).first()
        if not run:
            return False
        run.status = Status.RUNNING
        run.save(update_fields=["status"])
        event(run, "started", operation=run.job)
    started = time.monotonic()
    try:
        if run.job == "crawl":
            crawl(run)
        finalize(run)
    except (InvalidExport, OSError) as exc:
        fail(run, str(exc))
    except Exception:
        log.exception("job=agcom run=%s event=unexpected_failure", run.pk)
        close_old_connections()
        fail(run, "Errore operativo del worker. Consultare i log del server")
    log.info("job=agcom run=%s event=finished duration_ms=%s", run.pk,
             round((time.monotonic() - started) * 1000))
    return True


def fail(run, error):
    with transaction.atomic():
        AgcomRun.objects.filter(pk=run.pk, status=Status.RUNNING).update(status=Status.INCOMPLETE, error=error)
        event(run, "incomplete", error=error)
