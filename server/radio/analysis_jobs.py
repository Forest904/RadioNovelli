import hashlib
from datetime import timedelta

from django.core.exceptions import ValidationError
from django.db import transaction
from django.db.models import Case, CharField, F, Func, OuterRef, Subquery, Value, When
from django.db.models.functions import Coalesce, NullIf, SHA256
from django.utils import timezone

from .models import DirectoryStation, StreamAcknowledgment, StreamAnalysis
from .catalog import catalog_lock
from .stability import ACTIVE, GREEN, LABELS, PROFILE


def fingerprint(url):
    return hashlib.sha256(url.encode()).hexdigest()


def latest(item, url, lock=False):
    rows = StreamAnalysis.objects.filter(fingerprint=fingerprint(url), profile=PROFILE)
    if lock:
        rows = rows.select_for_update()
    return rows.order_by("-pk").first()


def state(job):
    if not job:
        return "missing"
    if job.deadline <= timezone.now():
        return "unknown" if job.grade in ACTIVE else "expired"
    return job.grade


@transaction.atomic
def enqueue(item, url, mode, *, automatic=False, retry=False):
    catalog_lock()
    now = timezone.now()
    job = latest(item, url, lock=True)
    if job and job.deadline > now:
        if job.grade in ACTIVE:
            if not automatic and job.automatic and job.grade == "queued":
                job.automatic = False
                job.available = now
                job.save(update_fields=["automatic", "available"])
            return job
        if mode == "auto" and job.grade != "unknown":
            return job
    if job and job.grade in ACTIVE:
        # A fresh request supersedes this expired lease. Do not retry both.
        job.grade = "unknown"
        job.finished = now
        job.metrics = {"reason": "superseded"}
        job.save(update_fields=["grade", "finished", "metrics"])
    return StreamAnalysis.objects.create(
        source=item if isinstance(item, DirectoryStation) else None,
        station_id=item.station_id if isinstance(item, DirectoryStation) else item.pk,
        fingerprint=fingerprint(url), profile=PROFILE, automatic=automatic, retry=retry,
        origin="system" if automatic else "open" if mode == "auto" else "staff",
        duration=300 if mode == "deep" else 60, available=now,
        deadline=now + timedelta(days=1))


def describe(job):
    grade = state(job)
    metrics = job.metrics if job else {}
    if job and job.grade in ACTIVE and (grade not in ACTIVE or
                                        timezone.now().timestamp() - metrics.get("sampled", 0) > 4):
        metrics = {}
    return dict(grade=grade, label=LABELS[grade], green=grade in GREEN,
                origin=job.get_origin_display() if job else "", started=job.started if job else None,
                active=grade in ACTIVE, revision=f"{job.pk if job else 0}-{grade}",
                duration=job.duration if job else 60, progress=job.progress if job else 0,
                metrics=metrics, finished=job.finished if job else None)


def check_publication(item, url, data, operator, *, require_listen=False):
    job = latest(item, url, lock=True)
    current = describe(job)
    if data.get("analysis_revision") != current["revision"]:
        raise ValidationError("La verifica è cambiata. Controlla il nuovo esito.")
    if not current["green"]:
        if require_listen and data.get("heard") != fingerprint(url):
            raise ValidationError("Avvia l’ascolto oppure attendi un esito Buona o Eccellente.")
        if data.get("accept_risk") != "yes":
            raise ValidationError("Conferma di aver preso visione del rischio di buffering.")
        StreamAcknowledgment.objects.create(source=item if isinstance(item, DirectoryStation) else None,
                                            station_id=item.station_id if isinstance(item, DirectoryStation) else item.pk,
                                            analysis=job, fingerprint=fingerprint(url),
                                            grade=current["grade"], operator=operator)


class URLDigest(SHA256):
    def as_postgresql(self, compiler, connection, **extra):
        return Func.as_sql(self, compiler, connection,
                           template="encode(sha256(convert_to(%(expressions)s, 'UTF8')), 'hex')")


def with_stability(rows):
    # Use the published URL while it still belongs to this source, otherwise the first option.
    chosen = Case(When(published_url=F("url"), then="url"),
                  default=Coalesce(NullIf("resolved_url", Value("")), "url"), output_field=CharField())
    jobs = StreamAnalysis.objects.filter(profile=PROFILE,
                                         fingerprint=URLDigest(OuterRef("chosen"))).order_by("-pk")
    jobs = jobs.annotate(status=Case(
        When(deadline__lte=timezone.now(), grade__in=ACTIVE, then=Value("unknown")),
        When(deadline__lte=timezone.now(), then=Value("expired")), default="grade"))
    completed = jobs.filter(started__isnull=False, finished__gte=timezone.now() - timedelta(days=30))
    return rows.annotate(chosen=chosen).annotate(
        stability=Coalesce(Subquery(jobs.values("status")[:1]), Value("missing")),
        test_origin=Subquery(jobs.values("origin")[:1]),
        prior_origin=Subquery(completed.values("origin")[:1]),
        prior_grade=Subquery(completed.values("grade")[:1]),
        prior_time=Subquery(completed.values("finished")[:1]))


@transaction.atomic
def enqueue_many(items):
    """Manual repeat for a filtered selection, sharing active leases by URL."""
    catalog_lock()
    requests = {fingerprint(url): item for item, url in items}
    now = timezone.now()
    active = StreamAnalysis.objects.filter(profile=PROFILE, fingerprint__in=requests,
                                            grade__in=ACTIVE)
    active.filter(deadline__lte=now).update(grade="unknown", finished=now, metrics={"reason": "superseded"})
    active.filter(grade="queued", automatic=True).update(automatic=False, available=now)
    running = set(active.select_for_update().values_list("fingerprint", flat=True))
    pending = []
    for key, item in requests.items():
        if key in running:
            continue
        source = item if isinstance(item, DirectoryStation) else None
        pending.append(StreamAnalysis(
            source=source, station_id=source.station_id if source else item.pk, fingerprint=key,
            profile=PROFILE, origin="staff", duration=60, available=now, deadline=now+timedelta(days=1)))
    StreamAnalysis.objects.bulk_create(pending, batch_size=500)
    return len(requests)
