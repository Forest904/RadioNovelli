import json
import logging
import os
import select
import signal
import subprocess
import sys
import time
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
from datetime import timedelta

from django.conf import settings
from django.core.exceptions import ObjectDoesNotExist, ValidationError
from django.core.management.base import BaseCommand, CommandError
from django.db import close_old_connections, transaction
from django.db.models import Q
from django.utils import timezone

from radio.analysis_jobs import fingerprint
from radio.catalog import catalog_lock
from radio.catalog_payload import stream_url_valid
from radio.models import CatalogScan, MaintenanceClock, StreamAnalysis
from radio.scans import candidates, schedule, reconcile
from radio.stability import ACTIVE, PROFILE

logger = logging.getLogger("radio.operations")


@transaction.atomic
def claim():
    now = timezone.now()
    expired = StreamAnalysis.objects.filter(grade__in=ACTIVE, deadline__lte=now)
    if expired.exists():
        catalog_lock()
        for old in expired.select_for_update():
            restart = old.grade == "running" and not old.retry and old.profile == PROFILE
            old.grade = "unknown"
            old.finished = min(now, old.deadline)
            old.metrics = {"reason": "interrupted" if old.started else "queue_expired"}
            old.save(update_fields=["grade", "finished", "metrics"])
            if restart:
                retry = StreamAnalysis.objects.create(
                    source_id=old.source_id, station_id=old.station_id, automatic=old.automatic,
                    origin="system", retry=True, available=now, fingerprint=old.fingerprint,
                    profile=old.profile, duration=old.duration, deadline=now + timedelta(days=1))
                for scan in CatalogScan.objects.select_for_update().filter(finished=None):
                    if old.pk in scan.jobs.values():
                        scan.jobs = {k: retry.pk if v == old.pk else v for k, v in scan.jobs.items()}
                        scan.save(update_fields=["jobs"])
    job = StreamAnalysis.objects.select_for_update(skip_locked=True).filter(
        Q(available=None) | Q(available__lte=now), grade="queued", profile=PROFILE).order_by("automatic", "pk").first()
    if job:
        job.started = now
        job.grade = "running"
        job.deadline = now + timedelta(seconds=job.duration + 50)
        job.metrics = {"live": {"phase": "connecting"}, "sampled": now.timestamp()}
        job.save(update_fields=["grade", "started", "deadline", "metrics"])
    return job


def run_measurement(job, url, rows):
    proc = subprocess.Popen([sys.executable, "-m", "radio.stream_measure"],
                            cwd=Path(__file__).resolve().parents[3],
                            stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                            stderr=subprocess.DEVNULL, start_new_session=True,
                            env={"PATH": os.environ["PATH"], "OPENBLAS_NUM_THREADS": "1"})
    try:
        proc.stdin.write(json.dumps([url, job.duration]).encode())
        proc.stdin.close()
        end = time.monotonic() + job.duration + 45
        pending = b""
        while time.monotonic() < end:
            if not select.select([proc.stdout], [], [], 1)[0]:
                continue
            block = os.read(proc.stdout.fileno(), 65536)
            if not block:
                break
            pending += block
            while b"\n" in pending:
                line, pending = pending.split(b"\n", 1)
                data = json.loads(line)
                if "grade" in data:
                    return data
                metrics = {"live": data["live"], "sampled": timezone.now().timestamp()}
                if not rows.update(progress=data["progress"], metrics=metrics):
                    return {"grade": "unknown"}
        return {"grade": "unknown"}
    finally:
        try:
            os.killpg(proc.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
        proc.wait()
        proc.stdout.close()


def work():
    job = claim()
    if not job:
        return False
    rows = StreamAnalysis.objects.filter(pk=job.pk, grade="running", started=job.started,
                                         deadline__gt=timezone.now())
    result = {"grade": "unknown"}
    try:
        for url in candidates(job):
            if stream_url_valid(url) and fingerprint(url) == job.fingerprint:
                result = run_measurement(job, url, rows)
                break
    except (OSError, ValueError, ObjectDoesNotExist, ValidationError, KeyError) as exc:
        logger.warning("stream_analysis id=%s error=%s", job.pk, type(exc).__name__)
    now = timezone.now()
    grade = result.pop("grade")
    if rows.filter(deadline__gt=now).update(grade=grade, metrics=result, finished=now,
                                            deadline=now + timedelta(hours=24)):
        logger.info("stream_analysis id=%s grade=%s seconds=%d", job.pk, grade,
                    (now - job.started).total_seconds())
    return True


def worker_slot():
    close_old_connections()
    return work()


class Command(BaseCommand):
    help = "Analizza gli stream richiesti dallo staff"

    def add_arguments(self, parser):
        parser.add_argument("--watch", action="store_true")

    def handle(self, *args, **options):
        if not settings.STREAM_STABILITY:
            raise CommandError("Impostare RADIO_STREAM_STABILITY=1")
        if not options["watch"]:
            work()
            return
        next_tick = 0
        with ThreadPoolExecutor(max_workers=2) as pool:
            slots = set()
            while True:
                if time.monotonic() >= next_tick:
                    now = timezone.now()
                    MaintenanceClock.objects.update_or_create(name="analysis")
                    if settings.DAILY_SCAN:
                        schedule(now)
                    reconcile(now)
                    next_tick = time.monotonic() + 30
                for future in list(slots):
                    if future.done():
                        slots.remove(future)
                        future.result()
                while len(slots) < 2:
                    slots.add(pool.submit(worker_slot))
                time.sleep(1)
