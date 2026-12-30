"""Account-owned maintenance queues. Only explicit POSTs advance the cursor."""
from datetime import timedelta
from urllib.parse import urlencode
from uuid import UUID

from django.contrib import messages
from django.db import transaction
from django.http import Http404
from django.shortcuts import get_object_or_404, redirect
from django.urls import reverse
from django.utils import timezone
from django.views.decorators.http import require_POST

from . import maintenance
from .models import StaffWorkSession, WebIssue

ROUTES = {"sources":"ops_source", "stations": "ops_station", "quick": "ops_station", "quality": "ops_compare",
          "pairs": "ops_pairs", "inbox": "ops_inbox"}
TITLES = {"sources":"Fonti Web", "stations": "Catalogo radio", "quick": "Modifiche multiple", "quality": "Qualità degli stream",
          "pairs": "Possibili duplicati", "inbox": "Assistenza"}


def sessions(user):
    return StaffWorkSession.objects.filter(owner=user, updated__gte=timezone.now()-timedelta(days=30)).order_by("-updated")


def dashboard(user):
    for job in sessions(user):
        if job.position < len(job.items):
            yield job


def snapshot(kind, filters, user):
    if kind in ("stations", "sources"):
        from .workspace import table_rows
        rows = table_rows(kind, filters, user, maintenance.published())
        return [str(pk) for pk in rows.values_list("pk",flat=True)]
    if kind == "inbox":
        state = filters.get("state")
        rows = WebIssue.objects.order_by("-created", "-pk")
        rows = rows.filter(state=state) if state in WebIssue.STATES else rows.filter(closed=None)
        if filters.get("station"):
            try:
                rows = rows.filter(station_id=UUID(filters["station"]))
            except ValueError:
                raise Http404
        return [str(pk) for pk in rows.values_list("pk", flat=True)]
    rows = maintenance.published()
    if kind == "pairs":
        return [p["signature"] for p in maintenance.duplicates(rows)]
    items = maintenance.summary(rows)[0]
    group = filters.get("group") or "all"
    items = [i for i in items if group in i["groups"] and filters.get("q", "").casefold() in i["name"].casefold()]
    items.sort(key=maintenance.quality_order if kind == "quality" else lambda i: i["name"].casefold())
    return [i["id"] for i in items]


def current(job):
    return job.items[job.position] if job.position < len(job.items) else None


def target(job):
    key = current(job)
    if not key:
        return reverse("ops_index")
    route = ROUTES[job.kind]
    args = [key] if route in ("ops_station", "ops_compare", "ops_source") else []
    return reverse(route, args=args) + f"?work={job.pk}&step={job.position}"


def step(request, key=None):
    if "work" not in request.GET:
        return None
    try:
        pk = UUID(request.GET["work"])
    except ValueError:
        raise Http404
    job = get_object_or_404(sessions(request.user), pk=pk)
    if (ROUTES[job.kind] != request.resolver_match.url_name or not current(job)
            or request.GET.get("step") != str(job.position) or key is not None and current(job) != str(key)):
        raise Http404
    back = reverse("ops_" + job.kind)
    if job.filters:
        back += "?" + urlencode(job.filters)
    return dict(job=job, key=current(job), task=job.title, number=job.position+1,
                total=len(job.items), back=back)


def move(request, job, action):
    locked = get_object_or_404(sessions(request.user).select_for_update(), pk=job.pk)
    if locked.position != job.position:
        messages.warning(request, "Percorso già aggiornato in un’altra scheda.")
        return redirect(target(locked))
    job = locked
    if action == "pause":
        job.save()
        return redirect("ops_index")
    direction = -1 if action == "previous" else 1
    if action in ("done", "skip"):
        job.outcomes[current(job)] = action
    eligible = set(snapshot(job.kind, job.filters, request.user))
    index = job.position if action == "resume" else job.position + direction
    while 0 <= index < len(job.items) and job.items[index] not in eligible:
        job.outcomes.setdefault(job.items[index], "gone")
        index += direction
    if index < 0:
        messages.info(request, "Nessun elemento precedente ancora disponibile.")
        return redirect(target(job))
    job.position = index
    job.save()
    if not current(job):
        counts = list(job.outcomes.values())
        messages.info(request, f"{job.title} · Completati {counts.count('done')} · Saltati {counts.count('skip')} · "
                      f"Già risolti o fuori selezione {counts.count('gone')} · "
                      f"Ancora da verificare {sum(k in eligible and job.outcomes.get(k) != 'done' for k in job.items)}")
        return redirect("ops_index")
    return redirect(target(job))


@maintenance.staff
@require_POST
@transaction.atomic
def start(request, kind="quick", selected=None):
    if kind not in ROUTES:
        raise Http404
    allowed = {"stations": ("q","state","completion","country","order","alert","level","size"), "sources":("q","country","order","stability","size"), "quick": ("q", "group"),
               "quality": ("q", "group"), "pairs": (), "inbox": ("state", "station")}
    filters = {k: request.GET[k].strip()[:180] for k in (*allowed[kind], "page") if request.GET.get(k)}
    if request.resolver_match.url_name == "ops_complete":
        filters.setdefault("group", "missing")
    ids = snapshot(kind, filters, request.user) if selected is None else selected
    if not ids:
        messages.info(request, "Nessun elemento in questa selezione.")
        return redirect("ops_index")
    title = TITLES[kind]
    if kind in ("quick", "quality") and filters.get("group") in maintenance.GROUPS:
        title += " · " + maintenance.GROUPS[filters["group"]]
    job = StaffWorkSession.objects.create(owner=request.user, kind=kind, filters=filters, title=title, items=ids)
    return redirect(target(job))


@maintenance.staff
@require_POST
@transaction.atomic
def navigate(request, pk):
    job = get_object_or_404(sessions(request.user).select_for_update(), pk=pk)
    action = request.POST.get("move")
    if action not in ("previous", "pause", "skip", "done", "resume"):
        raise Http404
    if not current(job) or request.POST.get("position") != str(job.position):
        return redirect(target(job))
    return move(request, job, action)
