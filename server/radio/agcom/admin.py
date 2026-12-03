from django import forms
from django.contrib import admin, messages
from django.core.exceptions import PermissionDenied
from django.core.paginator import Paginator
from django.http import FileResponse, Http404, JsonResponse
from django.shortcuts import get_object_or_404, redirect
from django.template.response import TemplateResponse
from django.urls import path, reverse
from django.utils import timezone
from django.views.decorators.http import require_safe
from io import BytesIO
from zoneinfo import ZoneInfo

from ..models import AgcomRun
from .browser import load_profile
from .geography import PROVINCES, REGIONS, area_name
from .pipeline import EDITABLE, Status, activate, active_revision, changes, queue, read_original, required_scopes, upload
from .workbook import MAX_BYTES, MAX_COUNT, InvalidExport


def local_today():
    return timezone.localdate(timezone=ZoneInfo("Europe/Rome"))


class SnapshotForm(forms.Form):
    date = forms.DateField(label="Data dello snapshot", widget=forms.DateInput(attrs={"type": "date"}))

    def clean_date(self):
        value = self.cleaned_data["date"]
        if value > local_today():
            raise forms.ValidationError("Usare la data dell’acquisizione")
        return value


class ExportForm(forms.Form):
    area = forms.ChoiceField(label="Area")
    count = forms.IntegerField(label="Totale mostrato dalla ricerca FM per l’intera area", min_value=0, max_value=MAX_COUNT)
    file = forms.FileField(label="Export XLS originale", required=False)
    attest = forms.BooleanField(label="Confermo il filtro FM, l’area e il totale della ricerca")

    def __init__(self, *args, **kwargs):
        super().__init__(*args, **kwargs)
        self.fields["area"].choices = [
            (name, [(region, name), *[(f"{region}-{province}", area_name(region, province))
                                     for province in PROVINCES[region]]])
            for region, (name, _) in REGIONS.items()
        ]

    def clean(self):
        data = super().clean()
        file = data.get("file")
        if file and file.size > MAX_BYTES:
            self.add_error("file", "Dimensione massima 16 MiB")
        if not file and data.get("count", 0):
            self.add_error("file", "Caricare l’export originale per un totale positivo")
        return data


class AgcomAdmin(admin.ModelAdmin):
    """The Django OTP admin supplies CSRF protection and the verified session."""

    def has_module_permission(self, request):
        return request.user.is_superuser

    def has_view_permission(self, request, obj=None):
        return request.user.is_superuser

    def has_add_permission(self, request):
        return False

    def has_change_permission(self, request, obj=None):
        return False

    def has_delete_permission(self, request, obj=None):
        return False

    def get_urls(self):
        wrap = self.admin_site.admin_view
        return [
            path("", wrap(self.overview), name="radio_agcomrun_changelist"),
            path("<int:run_id>/", wrap(self.detail), name="agcom_detail"),
            path("<int:run_id>/report/", wrap(require_safe(self.report)), name="agcom_report"),
            path("<int:run_id>/original/<int:export_id>/", wrap(require_safe(self.original)), name="agcom_original"),
        ]

    def context(self, request, **context):
        return dict(self.admin_site.each_context(request), opts=self.model._meta, **context)

    def overview(self, request):
        if not self.has_view_permission(request):
            raise PermissionDenied
        form = SnapshotForm(request.POST if request.method == "POST" else None, initial={"date": local_today()})
        if request.method == "POST" and form.is_valid():
            run = AgcomRun.objects.create(snapshot_date=form.cleaned_data["date"], author=request.user.get_username())
            return redirect(reverse("radio_admin:agcom_detail", args=[run.pk]))
        runs = Paginator(AgcomRun.objects.order_by("-pk"), 30).get_page(request.GET.get("page"))
        return TemplateResponse(request, "agcom_overview.html", self.context(
            request, title="Catasto FM AGCOM", form=form, active=active_revision(), runs=runs,
        ))

    def detail(self, request, run_id):
        if not self.has_view_permission(request):
            raise PermissionDenied
        run = get_object_or_404(AgcomRun.objects.select_related("revision"), pk=run_id)
        form = ExportForm()
        active = active_revision()
        if request.method == "POST":
            action = request.POST.get("action")
            author = request.user.get_username()
            try:
                if action == "upload":
                    form = ExportForm(request.POST, request.FILES)
                    if form.is_valid():
                        cleaned = form.cleaned_data
                        region, _, province = cleaned["area"].partition("-")
                        file = cleaned["file"]
                        upload(run.pk, region, province, file.read() if file else b"",
                               cleaned["count"], file.name if file else "", author)
                        return redirect(request.path)
                elif action == "crawl":
                    load_profile()
                    queue(run.pk, "crawl")
                    return redirect(request.path)
                elif action == "validate":
                    queue(run.pk, "validate")
                    return redirect(request.path)
                elif action == "activate":
                    try:
                        base = int(request.POST.get("base", ""))
                    except ValueError as exc:
                        raise InvalidExport("Riesaminare le differenze prima di attivare") from exc
                    activate(run.pk, base, author)
                    self.message_user(request, "Revisione AGCOM attiva")
                    return redirect(request.path)
                else:
                    raise Http404
            except (InvalidExport, OSError) as exc:
                self.message_user(request, str(exc), messages.ERROR)
        exports = {(item.region, item.province): item for item in run.exports.order_by("region", "province")}
        coverage = [(area_name(*key), exports.pop(key, None), True) for key in required_scopes(run)]
        coverage.extend((area_name(*key), item, False) for key, item in exports.items())
        diff = changes(run.revision, active) if run.revision else {}
        plants = None
        if run.revision:
            rows = run.revision.plants.order_by("region", "province", "frequency_khz", "plant_id")
            plants = Paginator(rows, 50).get_page(request.GET.get("page"))
        try:
            load_profile()
            crawl_enabled = True
        except InvalidExport:
            crawl_enabled = False
        return TemplateResponse(request, "agcom_detail.html", self.context(
            request, title=f"Snapshot AGCOM {run.pk}", run=run, active=active, form=form,
            editable=run.status in EDITABLE, crawl_enabled=crawl_enabled, coverage=coverage,
            diff=[(key, len(values), values[:25]) for key, values in diff.items()], plants=plants,
            events=run.events.order_by("-pk")[:20],
        ))

    def report(self, request, run_id):
        if not self.has_view_permission(request):
            raise PermissionDenied
        run = get_object_or_404(AgcomRun.objects.select_related("revision"), pk=run_id)
        active = active_revision()
        items = run.exports.order_by("region", "province").values(
            "region", "province", "origin", "author", "observed_at", "expected_count", "name", "digest", "size",
        )
        response = JsonResponse(dict(
            run=run.pk, date=run.snapshot_date, author=run.author, status=run.status, error=run.error,
            revision=run.revision_id, base=active.pk if active else None, region_totals=run.region_totals,
            required_areas=required_scopes(run), exports=list(items),
            events=list(run.events.order_by("pk").values("at", "detail")),
            changes=changes(run.revision, active) if run.revision else None,
        ))
        response["Content-Disposition"] = f'attachment; filename="agcom-{run.pk}.json"'
        return response

    def original(self, request, run_id, export_id):
        if not self.has_view_permission(request):
            raise PermissionDenied
        run = get_object_or_404(AgcomRun, pk=run_id)
        item = get_object_or_404(run.exports.exclude(digest=""), pk=export_id)
        try:
            content = read_original(item.digest, item.size)
        except InvalidExport as exc:
            raise Http404 from exc
        return FileResponse(BytesIO(content), as_attachment=True, filename=item.name or "agcom.xls",
                            content_type="application/vnd.ms-excel")
