"""Public player services and staff triage. No history of songs or listening sessions."""
from datetime import timedelta
from uuid import UUID

from django import forms
from django.conf import settings
from django.contrib import messages
from django.contrib.auth.decorators import login_required
from django.contrib.auth.models import User
from django.core.paginator import Paginator
from django.db import transaction
from django.db.models import Count
from django.http import HttpResponse, JsonResponse
from django.shortcuts import get_object_or_404, redirect, render
from django.utils import timezone
from django.views.decorators.cache import never_cache
from django.views.decorators.http import require_GET, require_http_methods, require_POST

from .access import form_id, operation
from .analysis_jobs import fingerprint
from .catalog import catalog_lock
from .catalog_payload import stream_url_valid
from .favorites import catalog_index
from .models import IssueNote, LiveMetadata, Station, WebIssue


@login_required
@require_POST
@transaction.atomic
def report_issue(request, pk):
    category = request.POST.get("category")
    text = request.POST.get("description", "").strip()
    if category not in WebIssue.CATEGORIES or len(text) > 500:
        return HttpResponse(status=400)
    # Serialize duplicate checks and grouping, including simultaneous reports by different users.
    catalog_lock()
    row = catalog_index().get(str(pk))
    if not row:
        return HttpResponse(status=404)
    user = User.objects.select_for_update().get(pk=request.user.pk)
    recent = IssueNote.objects.filter(user=user, created__gte=timezone.now() - timedelta(days=1))
    if recent.count() >= 10 or recent.filter(issue__station_id=pk, issue__category=category).exists():
        return HttpResponse(status=429)
    issue, _ = WebIssue.objects.get_or_create(
        station_id=pk, category=category, closed=None, fingerprint=fingerprint(row["url"]),
        defaults={"name": row["name"]})
    IssueNote.objects.create(issue=issue, user=user, description=text)
    return HttpResponse(status=201)


@operation("staff", "admin")
@require_http_methods(["GET", "POST"])
def inbox(request):
    from . import workflows
    step = workflows.step(request)
    if step and request.method == "POST" and request.POST.get("issue") != step["key"]:
        raise Http404
    if request.method == "POST":
        state = request.POST.get("state")
        if state not in WebIssue.STATES:
            return HttpResponse(status=400)
        with transaction.atomic():
            catalog_lock()
            issue = get_object_or_404(WebIssue, pk=form_id(request.POST.get("issue")))
            if state in ("resolved", "archived"):
                issue.closed = issue.closed or timezone.now()
            else:
                if issue.closed and WebIssue.objects.exclude(pk=issue.pk).filter(
                        station_id=issue.station_id, fingerprint=issue.fingerprint,
                        category=issue.category, closed=None).exists():
                    messages.error(request, "Una nuova segnalazione è già aperta.")
                    return redirect("ops_inbox")
                issue.closed = None
            issue.state = state
            issue.operator = request.user.get_username()
            issue.save()
        messages.success(request, f"{issue.name} · {issue.get_state_display()}")
        return redirect(request.get_full_path())
    issues = WebIssue.objects.annotate(users=Count("notes__user", distinct=True)).order_by("-created", "-pk")
    state = request.GET.get("state", "")
    rows = issues.filter(state=state) if state in WebIssue.STATES else issues.filter(closed=None)
    station = request.GET.get("station", "")
    if station:
        try:
            rows = rows.filter(station_id=UUID(station))
        except ValueError:
            return HttpResponse(status=400)
    if step:
        rows = issues.filter(pk=step["key"])
    params = request.GET.copy()
    params.pop("page", None)
    page = Paginator(rows.prefetch_related("notes"), 30).get_page(request.GET.get("page"))
    catalog = catalog_index()
    for issue in page:
        row = catalog.get(str(issue.station_id))
        issue.users += issue.archived_users
        issue.online = bool(row)
        issue.audio = row["url"] if row else ""
        issue.changed = row and fingerprint(row["url"]) != issue.fingerprint
    return render(request, "operations/inbox.html", dict(
        title="Assistenza", step=step, page_obj=page, page_params=params.urlencode(),
        states=WebIssue.STATES.items(), totals=[(k, name, issues.filter(state=k).count())
                                               for k, name in WebIssue.STATES.items()]))


class MetadataForm(forms.ModelForm):
    class Meta:
        model = LiveMetadata
        fields = ("url", "format", "artist_path", "title_path")
        labels = {"url": "Indirizzo ufficiale dei metadati", "format": "Formato",
                  "artist_path": "Percorso artista", "title_path": "Percorso titolo o testo completo"}
        help_texts = {"title_path": "Esempi JSON: icestats.source.title, icestats.source.0.title, songtitle."}

    def clean_url(self):
        value = self.cleaned_data["url"]
        if not stream_url_valid(value):
            raise forms.ValidationError("Indirizzo non valido.")
        return value

    def clean(self):
        values = super().clean()
        if values.get("format") == "json" and not values.get("title_path"):
            self.add_error("title_path", "Indica un percorso per il titolo.")
        return values


@operation("staff", "admin")
@require_http_methods(["GET", "POST"])
def configure(request, pk):
    station = get_object_or_404(Station, pk=pk, kind="web")
    config = LiveMetadata.objects.filter(station=station).first()
    if request.method == "POST" and request.POST.get("delete"):
        if config:
            config.delete()
        return redirect("ops_metadata", pk)
    form = MetadataForm(request.POST if request.method == "POST" else None, instance=config)
    if request.method == "POST" and form.is_valid():
        config = form.save(commit=False)
        config.station = station
        config.title = ""
        config.checked = config.received = None
        config.requested = timezone.now() if settings.LIVE_METADATA else None
        config.save()
        messages.success(request, "Configurazione salvata.")
        return redirect("ops_metadata", pk)
    return render(request, "operations/live.html", dict(
        title="Metadati in diretta · " + station.name, form=form, station=station, config=config,
        enabled=settings.LIVE_METADATA))


@require_GET
@never_cache
def now_playing(request, pk):
    if not settings.LIVE_METADATA or str(pk) not in catalog_index():
        return HttpResponse(status=204)
    config = LiveMetadata.objects.filter(station_id=pk).first()
    if not config:
        return HttpResponse(status=204)
    now = timezone.now()
    if not config.requested or config.requested < now - timedelta(seconds=10):
        LiveMetadata.objects.filter(pk=pk).update(requested=now)
    if config.received and config.received > now - timedelta(seconds=60) and config.title:
        return JsonResponse({"title": config.title, "ttl": max(0, 60 - (now - config.received).total_seconds())})
    return JsonResponse({"title": "", "pending": not config.checked or config.checked < now - timedelta(seconds=20)})
