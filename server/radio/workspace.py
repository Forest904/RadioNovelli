"""Staff Web tables, controlled image previews and the compact editor."""

import http.client
from io import BytesIO
import json

from django.conf import settings
from django.contrib import messages
from django.core.exceptions import ValidationError
from django.db import transaction
from django.db.models import Case, When, Value, IntegerField, F, CharField
from django.db.models.functions import Lower, NullIf, Cast
from django.http import Http404, HttpResponse, JsonResponse
from django.shortcuts import get_object_or_404, redirect, render
from django.urls import reverse
from django.views.decorators.clickjacking import xframe_options_sameorigin
from django.views.decorators.http import require_http_methods, require_POST
from PIL import Image, ImageOps

from . import analysis_jobs as jobs, editorial, guidance, maintenance, stream_history
from .catalog import catalog_lock, station_row, stream_row, update_catalog
from .models import DirectoryStation, StaffWorkspace, Station
from .operation_forms import StationForm
from .stream_measure import open_stream

COMMON = dict(name="Stazione", country="Paese", region="Regione", stability="Stabilità", state="Stato")
COLUMNS = {
    "stations": dict(COMMON, genre="Genere", completeness="Completezza"),
    "sources": dict(COMMON, codec="Codec", bitrate="kbps"),
}
SIZES = (25, 50, 100)


@maintenance.staff
@require_POST
def preferences(request, kind):
    if kind not in COLUMNS:
        raise Http404
    data = request.POST
    if data.get("mode") not in ("list", "grid", "table") or data.get("size") not in {"25", "50", "100"}:
        return JsonResponse({}, status=400)
    prefs = dict(
        mode=data["mode"],
        size=int(data["size"]),
        compact=data.get("compact") == "on",
        hidden=[key for key in data.getlist("hidden") if key in COLUMNS[kind] and key != "name"],
    )
    StaffWorkspace.objects.update_or_create(owner=request.user, section=kind, defaults={"preferences": prefs})
    return JsonResponse(prefs)


def table_rows(kind, params, user, public):
    from .operations import catalog_rows
    from django.db.models import Q

    if kind == "stations":
        rows = catalog_rows(False, public)
        if params.get("state") in ("draft", "online", "withdrawn"):
            rows = rows.filter(state=params["state"])
        if params.get("completion") == "missing":
            rows = rows.filter(completion="missing")
        if params.get("alert") or params.get("level"):
            alerts = guidance.checks(public, user)
            ids = [
                pk
                for pk, flags in alerts.items()
                if any(
                    (params.get("alert") == "all" or not params.get("alert") or f["kind"] == params["alert"])
                    and (not params.get("level") or str(f["level"]) == params["level"])
                    for f in flags
                )
            ]
            rows = rows.filter(pk__in=ids)
    else:
        rows = DirectoryStation.objects.select_related("station")
        if settings.STREAM_STABILITY:
            rows = jobs.with_stability(rows)
            if params.get("stability") in jobs.LABELS:
                rows = rows.filter(stability=params["stability"])
    if params.get("country"):
        rows = rows.filter(country=params["country"].upper())
    if params.get("q"):
        rows = rows.filter(name__icontains=params["q"].strip()[:180])
    order = params.get("order", "name")
    key = order.lstrip("-")
    if key not in COLUMNS[kind]:
        key = "name"
    if key == "state" and kind == "sources" and not public:
        return rows.order_by(Lower("name"), "pk")
    if key == "completeness":
        missing = [Q(name=""), Q(country=""), Q(language=""), Q(genre=""), Q(logo=b""), Q(has_audio=False)]
        expr = sum(Case(When(q, then=Value(0)), default=Value(1)) for q in missing)
    elif key == "state" and kind == "sources":
        urls = {s["url"] for r in public.values() for s in r["streams"]}
        expr = Case(
            When(Q(station_id__in=public) | Q(url__in=urls) | Q(resolved_url__in=urls), then=1), default=0
        )
    elif key in ("codec", "bitrate"):
        from django.db.models.fields.json import KT

        if key == "bitrate":
            expr = Case(
                When(
                    metadata__bitrate__regex=r"^[1-9][0-9]{0,6}$",
                    then=Cast(KT("metadata__bitrate"), IntegerField()),
                ),
                output_field=IntegerField(),
            )
        else:
            expr = Lower(NullIf(KT("metadata__codec"), Value("")))
    elif key == "stability" and settings.STREAM_STABILITY:
        if kind == "stations":
            keys = {pk: jobs.fingerprint(row["streams"][0]["url"]) for pk, row in public.items()}
            grades = stream_history.summaries(keys.values())
            by_grade = {g: [pk for pk, k in keys.items() if grades[k]["grade"] == g] for g in jobs.LABELS}
            rows = rows.annotate(
                stability=Case(
                    *(When(pk__in=ids, then=Value(g)) for g, ids in by_grade.items() if ids),
                    default=Value("missing"),
                    output_field=CharField(),
                )
            )
        expr = Case(
            *(
                When(stability=g, then=Value(i))
                for i, g in enumerate(
                    (
                        "unsupported",
                        "unstable",
                        "risk",
                        "good",
                        "excellent",
                        "unknown",
                        "expired",
                        "queued",
                        "running",
                    )
                )
            ),
            output_field=IntegerField(),
        )
    else:
        expr = Lower(NullIf(F("name" if key == "stability" else key), Value("")))
    return rows.order_by(
        expr.desc(nulls_last=True) if order.startswith("-") else expr.asc(nulls_last=True),
        Lower("name"),
        "pk",
    )


def options(request, kind):
    prefs = (
        StaffWorkspace.objects.filter(owner=request.user, section=kind)
        .values_list("preferences", flat=True)
        .first()
        or {}
    )
    size = request.GET.get("size")
    size = int(size) if size in ("25", "50", "100") else prefs.get("size", 25)
    columns = []
    order = request.GET.get("order", "name")
    for key, label in COLUMNS[kind].items():
        params = request.GET.copy()
        params.pop("page", None)
        params["order"] = "-" + key if order == key else key
        direction = "ascending" if order == key else "descending" if order == "-" + key else "none"
        columns.append((key, label, params.urlencode(), direction))
    return dict(
        kind=kind, columns=columns, prefs=prefs, size=size, sizes=SIZES, tests=settings.STREAM_STABILITY
    )


@maintenance.staff
@require_POST
def remote_logo(request, pk):
    source = get_object_or_404(DirectoryStation, pk=pk)
    try:
        with open_stream(source.metadata.get("favicon") or "") as response:
            data = response.read(4 * 1024 * 1024 + 1)
        if len(data) > 4 * 1024 * 1024:
            raise ValueError
        with Image.open(BytesIO(data), formats=["PNG", "JPEG", "WEBP", "GIF", "ICO"]) as image:
            if image.width * image.height > 12000000:
                raise ValueError
            image.thumbnail((1024, 1024))
            out = BytesIO()
            ImageOps.exif_transpose(image).convert("RGBA").save(out, "PNG")
        return HttpResponse(out.getvalue(), content_type="image/png")
    except (ValueError, OSError, SyntaxError, http.client.HTTPException, Image.DecompressionBombError):
        return JsonResponse({"error": "Logo non disponibile. Carica un’immagine locale."}, status=422)


def advice(request, item, source=None):
    if not source and not item._state.adding:
        source = DirectoryStation.objects.filter(station=item).order_by("-imported_at").first()
    return dict(
        suggestions=guidance.suggestions(source, item, guidance.ignored(request.user)),
        favicon=source.pk if source and source.metadata.get("favicon") else None,
        alerts=guidance.checks(maintenance.published(), request.user).get(str(item.pk), [])
        if not item._state.adding
        else [],
    )


@maintenance.staff
@xframe_options_sameorigin
@require_http_methods(["GET", "POST"])
@transaction.atomic
def panel(request, kind, pk):
    from . import operations as ops

    if kind not in COLUMNS:
        raise Http404
    post = request.method == "POST"
    if post:
        catalog_lock()
    public = maintenance.published()
    source = None
    if kind == "sources":
        source = get_object_or_404(DirectoryStation, pk=pk)
        matches = ops.source_matches(source, ops.public_web_index())
        item = source.station or Station(
            kind="web",
            directory_only=True,
            source="Radio Browser",
            rights="Logo soggetto a revisione",
            **guidance.seed(source),
        )
        urls = ops.source_urls(source)
        editable = not matches and item.kind == "web"
        endpoint = reverse("ops_stability", args=[pk])
    else:
        item = get_object_or_404(Station, pk=pk, kind="web")
        urls = [stream_row(s)["url"] for s in item.streams.order_by("priority", "pk")]
        matches = []
        editable = True
        endpoint = reverse("ops_compare", args=[pk])
    before = public.get(str(item.pk))
    version = (
        ops.station_version(item, before)
        if not item._state.adding
        else guidance.token(str(pk), source.metadata, source.name, source.region, source.country, urls)
    )
    data = request.POST if post else None
    form = StationForm(data, request.FILES or None, instance=item, fixed_kind="web")
    status = 200
    if post:
        if not editable:
            raise Http404
        if data.get("version") != version:
            form.add_error(None, "La scheda è cambiata. Riaprila prima di salvare.")
            status = 409
        elif form.is_valid():
            try:
                with transaction.atomic():
                    form.save()
                    if source and not source.station_id:
                        source.station = item
                        source.save(update_fields=["station"])
                    if before:
                        after = station_row(item)
                        if after["streams"][0]["url"] != before["streams"][0]["url"]:
                            raise ValidationError("Lo stream principale è cambiato. Apri la scheda completa.")
                        delta = editorial.difference(before, after)
                        if delta:
                            editorial.record(request.user, "Modifica rapida", {str(item.pk): delta})
                        update_catalog([item])
            except (ValidationError, IndexError) as error:
                form.add_error(None, str(error))
            else:
                if request.headers.get("Accept") == "application/json":
                    return JsonResponse({"saved": True})
                return redirect(request.path + "?saved=1")
        if request.headers.get("Accept") == "application/json":
            return JsonResponse({"errors": form.errors.get_json_data()}, status=409 if status == 409 else 422)
    reports = stream_history.summaries([jobs.fingerprint(u) for u in urls])
    analyses = (
        {
            u: dict(
                selection=jobs.fingerprint(u),
                **stream_history.describe(jobs.latest(item, u), u, urls, reports),
            )
            for u in urls
        }
        if settings.STREAM_STABILITY
        else {}
    )
    return render(
        request,
        "operations/panel.html",
        dict(
            title=item.name,
            source=source or item,
            matches=matches,
            conflict=True,
            endpoint=endpoint,
            directory=bool(source),
            choices=[(u, jobs.fingerprint(u)) for u in urls],
            analyses=analyses,
            form=form,
            editable=editable,
            version=version,
            logo=ops.logo_preview(item),
            logo_name=item.name,
            essential=maintenance.ESSENTIAL,
            languages=ops.language_options(item.language),
            genre_options=editorial.genre_options(),
            online=before,
            web_station=item,
            **advice(request, item, source),
        ),
        status=status,
    )


@maintenance.staff
@require_POST
@transaction.atomic
def batch(request, kind):
    from . import operations as ops, workflows

    if kind not in COLUMNS:
        raise Http404
    action = request.POST.get("action")
    if action == "test":
        catalog_lock()
    public = maintenance.published()
    rows = table_rows(kind, request.GET, request.user, public)
    if not request.POST.get("all"):
        try:
            ids = json.loads(request.POST.get("selection", "[]"))
            if not isinstance(ids, list) or not all(isinstance(k, str) for k in ids):
                raise ValueError
            rows = rows.filter(pk__in=ids)
        except (ValueError, ValidationError):
            return JsonResponse({}, status=400)
    back = reverse("ops_" + kind) + "?" + request.GET.urlencode()
    if action == "review":
        return workflows.start(request, kind, selected=[str(pk) for pk in rows.values_list("pk", flat=True)])
    if action == "edit" and kind == "stations":
        selected = [str(pk) for pk in rows.values_list("pk", flat=True) if str(pk) in public]
        if not selected:
            messages.warning(request, "Seleziona stazioni pubblicate per modificare i metadati.")
            return redirect(back)
        key = guidance.token(selected)
        request.session["bulk_selection"] = [key, selected]
        return redirect(reverse("ops_quick") + "?selection=" + key)
    if action != "test" or not settings.STREAM_STABILITY:
        raise Http404

    def requests():
        for item in rows.select_related(None).iterator(chunk_size=200):
            if kind == "sources":
                urls = ops.source_urls(item)
            else:
                urls = [s["url"] for s in public.get(str(item.pk), {}).get("streams", [])]
            if urls:
                yield item, urls[0]

    count = jobs.enqueue_many(requests())
    messages.info(request, f"Verifiche richieste per {count} stream disponibili.")
    return redirect(back)
