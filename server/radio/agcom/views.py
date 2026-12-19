from io import BytesIO
from urllib.parse import urlencode
from zoneinfo import ZoneInfo

from django import forms
from django.contrib import messages
from django.core.paginator import Paginator
from django.http import FileResponse, Http404, JsonResponse
from django.shortcuts import get_object_or_404, redirect, render
from django.urls import reverse
from django.utils import timezone
from django.views.decorators.http import require_http_methods, require_safe

from ..access import operation
from ..models import AgcomEvent, AgcomRun, Station
from .browser import PORTAL, load_profile
from .geography import PROVINCES, REGIONS, area_name
from .pipeline import EDITABLE, Status, activate, active_revision, changes, queue, read_export, read_original, required_scopes, upload
from .selection import broadcast_name
from .workbook import MAX_BYTES, MAX_COUNT, InvalidExport


def local_today():
    return timezone.localdate(timezone=ZoneInfo("Europe/Rome"))


class SnapshotForm(forms.Form):
    date = forms.DateField(label="Data di acquisizione AGCOM",
                           help_text="Scegli la data degli export che userai.",
                           widget=forms.DateInput(format="%Y-%m-%d", attrs={"type": "date"}))

    def clean_date(self):
        value = self.cleaned_data["date"]
        if value > local_today():
            raise forms.ValidationError("Usare la data dell’acquisizione")
        return value


class ExportForm(forms.Form):
    area = forms.ChoiceField(label="Area dell’export")
    count = forms.IntegerField(label="Totale indicato da AGCOM", min_value=0, max_value=MAX_COUNT,
                               help_text="Usa il totale della ricerca FM per l’intera area.")
    file = forms.FileField(label="File XLS originale", required=False,
                           help_text="Se la ricerca restituisce zero risultati, inserisci 0 e lascia vuoto il file.")
    attest = forms.BooleanField(label="Confermo il filtro FM, l’area e il totale mostrato da AGCOM")

    def __init__(self, *args, **kwargs):
        super().__init__(*args, **kwargs)
        self.fields["area"].choices = [("", "Seleziona un’area")] + [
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


@operation("staff", "admin")
@require_http_methods(["GET", "POST"])
def overview(request):
    form = SnapshotForm(request.POST if request.method == "POST" else None, initial={"date": local_today()})
    if request.method == "POST" and form.is_valid():
        run = AgcomRun.objects.create(snapshot_date=form.cleaned_data["date"], author=request.user.get_username())
        return redirect("ops_agcom_detail", run_id=run.pk)
    history = AgcomRun.objects.order_by("-pk")
    busy = history.filter(status__in=(Status.QUEUED, Status.RUNNING)).first()
    resume = busy or history.filter(status__in=EDITABLE).first()
    active = active_revision()
    active_run = None
    if active:
        activation = AgcomEvent.objects.filter(
            run__revision=active, detail__event="activated"
        ).select_related("run").order_by("-pk").first()
        if activation:
            active_run = activation.run
    return render(request, "agcom_overview.html", {
        "title": "Catasto FM AGCOM", "form": form, "active": active, "active_run": active_run,
        "resume": resume, "busy": busy, "portal_url": PORTAL,
        "runs": Paginator(history, 30).get_page(request.GET.get("page")),
    })


def next_step(run, active, missing, crawl_enabled):
    if run.status == Status.READY and run.revision_id:
        return "active" if active and active.pk == run.revision_id else "activate"
    if run.status in (Status.QUEUED, Status.RUNNING):
        return "wait"
    if run.status == Status.INCOMPLETE and not missing:
        return "correct"
    if not missing:
        return "validate"
    return "crawl" if crawl_enabled else "upload"


@operation("staff", "admin")
@require_http_methods(["GET", "POST"])
def detail(request, run_id):
    run = get_object_or_404(AgcomRun.objects.select_related("revision"), pk=run_id)
    action = request.POST.get("action") if request.method == "POST" else None
    form = ExportForm(request.POST, request.FILES) if action == "upload" else ExportForm()
    if request.method == "POST":
        author = request.user.get_username()
        try:
            if action == "upload":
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
                messages.success(request, "Revisione AGCOM attiva")
                return redirect(request.path)
            else:
                raise Http404
        except (InvalidExport, OSError) as exc:
            messages.error(request, str(exc))
        run.refresh_from_db()
    active = active_revision()
    exports = {(item.region, item.province): item for item in run.exports.order_by("region", "province")}
    scopes = required_scopes(run)
    coverage = [(area_name(*key), exports.pop(key, None), True) for key in scopes]
    missing = [label for label, item, _ in coverage if item is None]
    coverage.extend((area_name(*key), item, False) for key, item in exports.items())
    diff = changes(run.revision, active) if run.revision else {}
    plants = None
    if run.revision:
        rows = run.revision.plants.order_by("region", "province", "frequency_khz", "plant_id")
        plants = Paginator(rows, 50).get_page(request.GET.get("page"))
    crawl_enabled = False
    editable = run.status in EDITABLE
    if editable:
        try:
            load_profile()
            crawl_enabled = True
        except InvalidExport:
            pass
    step = next_step(run, active, missing, crawl_enabled)
    events = list(run.events.order_by("-pk")[:20])
    progress_area = next((
        area_name(event.detail["region"], event.detail.get("province", ""))
        for event in events
        if event.detail.get("region") in REGIONS
        and event.detail.get("event") in {"export_validated", "checkpoint_reused"}
    ), "")
    phase = (
        "activate" if step in ("active", "activate")
        else "verify" if step in ("validate", "correct") or (step == "wait" and run.job == "validate")
        else "acquire"
    )
    return render(request, "agcom_detail.html", {
        "title": f"Acquisizione AGCOM #{run.pk}", "run": run, "active": active, "form": form,
        "editable": editable, "crawl_enabled": crawl_enabled, "coverage": coverage,
        "diff": [(key, len(values), values[:25]) for key, values in diff.items()], "plants": plants,
        "events": events, "progress_area": progress_area, "step": step, "phase": phase, "portal_url": PORTAL,
        "covered_count": len(scopes) - len(missing), "required_count": len(scopes),
        "available_exports": [(label, export) for label, export, required in coverage
                              if required and export and export.digest],
        "missing_count": len(missing), "missing_preview": missing[:5],
        "can_verify": editable and not missing,
        "resume_crawl": run.job == "crawl" and run.status in (Status.INCOMPLETE, Status.INTERRUPTED),
        "open_import": action == "upload" or step in ("upload", "correct"),
    })


@operation("staff", "admin")
@require_safe
def export_plants(request, run_id, export_id):
    run = get_object_or_404(AgcomRun, pk=run_id)
    export = get_object_or_404(run.exports.exclude(digest=""), pk=export_id)
    query = request.GET.get("q", "").strip()[:180]
    try:
        plants = read_export(export)
    except InvalidExport as exc:
        messages.error(request, str(exc))
        return redirect("ops_agcom_detail", run_id=run.pk)
    rows = []
    for plant in plants.values():
        details = plant["details"]
        name = broadcast_name(details)
        frequency = f"{plant['frequency_khz'] / 1000:.3f}".rstrip("0")
        if frequency.endswith("."):
            frequency += "0"
        frequency = frequency.replace(".", ",")
        search = " ".join((plant["plant_id"], name, details.get("operator", ""),
                           details.get("site", ""), frequency, frequency.replace(",", ".")))
        if not query or query.casefold() in search.casefold():
            rows.append({**plant, "name": name, "frequency": frequency})
    rows.sort(key=lambda row: (row["frequency_khz"], row["plant_id"]))
    page = Paginator(rows, 30).get_page(request.GET.get("page"))
    names = {row["name"].casefold() for row in page if row["name"]}
    existing = {}
    if names:
        for station in Station.objects.filter(kind="fm").only("name").order_by("name", "pk"):
            if station.name.casefold() in names:
                existing.setdefault(station.name.casefold(), []).append(station)
    for row in page:
        row["catalog_matches"] = existing.get(row["name"].casefold(), [])
        row["reference"] = urlencode({
            "agcom_export": export.pk, "impianto": row["plant_id"], "export_sha256": export.digest,
        })
    return render(request, "agcom_export_plants.html", {
        "title": f"Impianti FM · {area_name(export.region, export.province)}",
        "run": run, "export": export, "page_obj": page, "query": query,
        "page_params": urlencode({"q": query}) if query else "",
    })

@operation("staff", "admin")
@require_safe
def report(request, run_id):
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

@operation("staff", "admin")
@require_safe
def original(request, run_id, export_id):
    run = get_object_or_404(AgcomRun, pk=run_id)
    item = get_object_or_404(run.exports.exclude(digest=""), pk=export_id)
    try:
        content = read_original(item.digest, item.size)
    except InvalidExport as exc:
        raise Http404 from exc
    return FileResponse(BytesIO(content), as_attachment=True, filename=item.name or "agcom.xls",
                        content_type="application/vnd.ms-excel")
