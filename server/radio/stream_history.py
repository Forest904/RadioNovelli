"""Presentation of measurements. Never use historical grades for publication."""
from collections import defaultdict
from datetime import timedelta

from django.db.models import Q
from django.utils import timezone

from . import analysis_jobs as jobs
from .models import StreamAnalysis
from .stability import ACTIVE, GREEN, LABELS, PROFILE

SCORES = {"excellent": 4, "good": 3, "risk": 2, "unstable": 1}
TRENDS = {"up": "In miglioramento", "down": "In peggioramento",
          "flat": "Stabile", "": "Storico insufficiente"}
ACTIONS = {
    "missing": "Avvia test", "expired": "Aggiorna verifica", "unknown": "Ripeti test",
    "queued": "Mostra avanzamento", "running": "Mostra avanzamento", "risk": "Analisi di 5 minuti",
    "unstable": "Confronta stream", "unsupported": "Cerca un’alternativa",
}


def recent(keys):
    cutoff = timezone.now() - timedelta(days=30)
    return StreamAnalysis.objects.filter(profile=PROFILE, fingerprint__in=keys).filter(
        Q(finished__gte=cutoff) | Q(grade__in=ACTIVE, finished=None)).order_by("-pk")


def overview(history):
    current = history[0] if history else None
    grade = jobs.state(current)
    completed = [j for j in history if j.finished and j.started]
    scores = [SCORES[j.grade] for j in completed if j.grade in SCORES][:5]
    trend, problems = "", None
    if len(scores) == 5:
        # Six times the difference between the latest two and preceding three.
        delta = 3 * sum(scores[:2]) - 2 * sum(scores[2:])
        trend = "up" if delta >= 3 else "down" if delta <= -3 else "flat"
        problems = sum(score <= 2 for score in scores)
    recurring = problems is not None and problems >= 3
    action = ACTIONS.get(grade, "Approfondisci" if trend == "down" or recurring else "Dettagli")
    last = completed[0] if completed else None
    return dict(grade=grade, label=LABELS[grade], origin=current.get_origin_display() if current else "",
                trend=trend, direction=TRENDS[trend], recurring=recurring, problems=problems, action=action,
                last=dict(label=LABELS[last.grade], finished=last.finished, origin=last.get_origin_display())
                if last else None)


def summaries(keys):
    grouped = defaultdict(list)
    for job in recent(keys).only("fingerprint", "grade", "origin", "started", "finished", "deadline"):
        grouped[job.fingerprint].append(job)
    return {key: overview(grouped[key]) for key in keys}


def describe(job, url, urls, reports=None):
    key = jobs.fingerprint(url)
    keys = [jobs.fingerprint(u) for u in urls]
    reports = reports or summaries(keys)
    info = jobs.describe(job)
    report = reports[key]
    alternatives = [k for k in keys if k != key and reports[k]["grade"] in GREEN and
                    SCORES[reports[k]["grade"]] > SCORES.get(info["grade"], 0)]
    best = max(alternatives, key=lambda k: SCORES[reports[k]["grade"]], default=None)
    return dict(info, report=report, alternative=best)


def records(key):
    for job in recent([key]).filter(started__isnull=False, finished__isnull=False).defer("metrics"):
        yield dict(id=job.pk, label=LABELS[job.grade], score=SCORES.get(job.grade),
                   origin=job.get_origin_display(), started=job.started, finished=job.finished,
                   duration=job.duration, elapsed=max(0, round((job.finished - job.started).total_seconds())))
