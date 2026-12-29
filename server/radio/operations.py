import base64
import re

from django import forms
from django.conf import settings
from django.contrib import messages
from django.contrib.auth import update_session_auth_hash
from django.contrib.auth.models import Group, User
from django.core import signing
from django.core.exceptions import PermissionDenied, ValidationError
from django.core.paginator import Paginator
from django.db import IntegrityError, transaction
from django.db.models import Case, CharField, Q, Value, When
from django.http import Http404, HttpResponseNotAllowed, JsonResponse
from django.shortcuts import get_object_or_404, redirect, render
from django.urls import NoReverseMatch, reverse
from django.utils import timezone
from django.views.decorators.http import require_GET, require_http_methods, require_POST
from django.views.decorators.debug import sensitive_post_parameters

from . import analysis_jobs, editorial, maintenance
from .access import OPERATORS, confirm_operator_password, operation, password_pending
from .agcom.pipeline import read_export
from .agcom.selection import station_fields, transmitter_reference
from .agcom.workbook import InvalidExport
from .catalog import catalog_lock, live_rows, station_row, update_catalog, update_web_logo
from .catalog_payload import stream_url_valid
from .editorial_v1 import VOCAB, normalize, split
from .devices import issue_device, release_offer
from .models import AgcomExport, Device, DirectoryStation, OperatorPassword, Publication, Station, Stream, SupportReport
from .operation_forms import AccountForm, DirectoryReviewForm, LogoForm, StationForm, StreamsForm
from .roles import STAFF_GROUP, assigned_role, role
from .support import request_report


@operation("staff", "admin")
@require_GET
def index(request):
    return render(request, "operations/index.html", maintenance.dashboard())


def listing(request, title, rows, entry, *, create=None, filter_by=None, filters=(), cards=False):
    query = request.GET.get("q", "").strip()[:180]
    if filter_by and query:
        lookups = (filter_by,) if isinstance(filter_by, str) else filter_by
        rows = rows.filter(Q(*[Q(**{lookup: query}) for lookup in lookups], _connector=Q.OR))
    fields = []
    for name, label, options in filters:
        value = request.GET.get(name, "")
        if value and value in dict(options):
            rows = rows.filter(**{name: value})
        fields.append((name, label, options, value))
    page = Paginator(rows, 30).get_page(request.GET.get("page"))
    query_params = request.GET.copy()
    query_params.pop("page", None)
    return render(request, "operations/list.html", {
        "title": title, "cards": cards, "entries": [entry(row) for row in page], "page_obj": page,
        "create": create, "search": filter_by, "query": query, "filters": fields,
        "page_params": query_params.urlencode(),
    })


@operation("staff", "admin")
@require_GET
def stations(request):
    published, _ = public_web_index()
    suffix = station_query(request)

    def entry(row):
        return {
            "name": row.name, "url": reverse("ops_station", args=[row.pk]) + suffix,
            "info": " · ".join(filter(None, (row.get_kind_display(), row.city or row.region, row.country))),
            "logo": logo_preview(row), "editable_logo": row.kind == "web",
            "published": str(row.pk) in published,
        }

    missing = (Q(region="") | Q(language="") | Q(program_type=[]) | Q(mood=[]) | Q(activity=[]))
    rows = Station.objects.annotate(completion=Case(
        When(missing, kind="web", then=Value("missing")), default=Value(""), output_field=CharField()
    )).order_by("name", "pk")
    return listing(request, "Stazioni e stream", rows, entry, cards=True,
                   create=reverse("ops_station_add"), filter_by="name__icontains",
                   filters=(("completion", "Metadati Web", [("missing", "Metadati da completare")]),))


def station_query(request):
    params = request.GET.copy()
    for key in list(params):
        if key not in ("q", "page", "completion"):
            del params[key]
    return "?" + params.urlencode() if params else ""


def logo_query(name):
    suffix = " icon jpg" if re.search(r"\bradio\b", name, re.I) else " radio icon jpg"
    return name + suffix


def logo_preview(station):
    return base64.b64encode(station.logo).decode() if station and station.logo else ""


@transaction.atomic
def save_station_logo(station, logo):
    station.logo = logo
    station.save(update_fields=["logo"])
    return update_web_logo(station)


def agcom_station_input(request, station):
    if not request.GET.get("agcom_export"):
        return None, {}
    export_id = request.GET["agcom_export"]
    if not export_id.isascii() or not export_id.isdecimal() or len(export_id) > 18:
        raise Http404
    export = get_object_or_404(AgcomExport.objects.select_related("run"), pk=int(export_id))
    plant_id = request.GET.get("impianto", "")
    if not export.digest or export.digest != request.GET.get("export_sha256") or (station and station.kind != "fm"):
        raise Http404
    try:
        plant = read_export(export).get(plant_id)
    except InvalidExport as exc:
        raise Http404 from exc
    if plant is None:
        raise Http404
    initial = station_fields(export, plant) if station is None else {
        "frequencies_khz": sorted({*station.frequencies_khz, plant["frequency_khz"]}),
    }
    return transmitter_reference(export, plant), initial


@operation("staff", "admin")
@require_http_methods(["GET", "POST"])
@transaction.atomic
def station(request, pk=None):
    data = request.POST if request.method == "POST" else None
    if data is not None:
        catalog_lock()
    rows = Station.objects.select_for_update() if data is not None else Station.objects
    item = get_object_or_404(rows, pk=pk) if pk else Station()
    if data is not None and data.get("action") == "delete":
        if not pk:
            raise Http404
        update_catalog(remove=[(kind, item.pk) for kind in ("fm", "web")])
        item.delete()
        messages.success(request, "Stazione rimossa dal catalogo.")
        return redirect(reverse("ops_stations") + station_query(request))
    supports_logo = bool(pk) and item.kind == "web"
    logo_post = data is not None and data.get("action") == "logo"
    if logo_post and not supports_logo:
        raise Http404
    logo_form = LogoForm(data, request.FILES) if logo_post else LogoForm()
    if logo_post and logo_form.is_valid():
        try:
            online = save_station_logo(item, logo_form.cleaned_data["thumbnail"])
        except ValidationError as exc:
            logo_form.add_error(None, exc)
            item.refresh_from_db(fields=["logo"])
        else:
            messages.success(request, "Logo aggiornato in Esplora." if online else "Logo salvato per la pubblicazione.")
            return redirect(reverse("ops_station", args=[pk]) + station_query(request) + "#logo-stazione")
    changes = None if logo_post else data
    transmitter, initial = agcom_station_input(request, item if pk else None)
    if transmitter and data is None and not pk:
        item.kind = "fm"
    form = StationForm(changes, request.FILES if changes is not None else None, instance=item, initial=initial)
    if supports_logo:
        form.fields.pop("thumbnail")
    streams = StreamsForm(changes, instance=item)
    if changes is not None and form.is_valid() and streams.is_valid():
        try:
            with transaction.atomic():
                if transmitter:
                    if item.kind != "fm" or transmitter["frequency_khz"] not in item.frequencies_khz:
                        raise ValidationError("Per usare questo impianto, mantieni il tipo FM e la frequenza proposta.")
                    item.agcom_transmitters = [
                        entry for entry in item.agcom_transmitters if entry["plant_id"] != transmitter["plant_id"]
                    ] + [transmitter]
                before = maintenance.published().get(str(item.pk)) if item.kind == "web" else None
                form.save()
                streams.save()
                if before:
                    after = station_row(item)
                    if before["streams"][0]["url"] != after["streams"][0]["url"]:
                        raise ValidationError("Aggiungi prima lo stream come alternativa, poi usa il confronto per renderlo principale.")
                    delta = editorial.difference(before, after)
                    if delta:
                        editorial.record(request.user, "Modifica scheda", {str(item.pk): delta})
                update_catalog([item])
        except ValidationError as exc:
            form.add_error(None, exc)
        else:
            messages.success(request, "Catalogo aggiornato.")
            return redirect(reverse("ops_station", args=[item.pk]) + station_query(request))
    return render(request, "operations/edit.html", {
        "title": item.name if pk else "Nuova stazione", "form": form, "streams": streams,
        "logo": logo_preview(item), "logo_form": logo_form if supports_logo else None,
        "logo_name": item.name, "logo_query": logo_query(item.name),
        "back": reverse("ops_stations") + station_query(request), "delete": bool(pk),
        "transmitter": transmitter, "web_station": item if supports_logo else None,
        "genre_options": editorial.genre_options(),
    })


@operation("staff", "admin")
@require_GET
def directory(request):
    countries = DirectoryStation.objects.order_by("country").values_list("country", flat=True).distinct()
    public = public_web_index()
    query = request.GET.urlencode()

    def entry(row):
        matches = source_matches(row, public)
        status = row.get_review_display() or "Da ascoltare"
        url = reverse("ops_source", args=[row.pk])
        href = f"{url}?{query}" if query else url
        single = matches[0] if len(matches) == 1 else None
        linked = row.station if not matches or (single and single["id"] == str(row.station_id)) else None
        return {
            "name": row.name, "url": href, "matches": matches, "published": bool(matches),
            "stability": getattr(row, "stability", ""),
            "quality_label": analysis_jobs.LABELS.get(getattr(row, "stability", "")),
            "checked": getattr(row, "checked", None),
            "info": " · ".join(filter(None, (row.region, row.country))),
            "status": status, "review": row.review, "logo": logo_preview(linked),
            "artifact": (single.get("logo") or {}).get("url") if single else None,
            "editable_logo": len(matches) <= 1 and (not linked or linked.kind == "web"),
        }

    rows = DirectoryStation.objects.select_related("station").order_by("name", "pk")
    filters = [
        ("country", "Paese", [(country, country) for country in countries]),
        ("review", "Esito", DirectoryStation._meta.get_field("review").choices),
    ]
    if settings.STREAM_STABILITY:
        rows = analysis_jobs.with_stability(rows)
        filters.append(("stability", "Stabilità", list(analysis_jobs.LABELS.items())))
    return listing(request, "Fonti web", rows, entry, cards=True, filter_by="name__icontains", filters=filters)


def source_urls(item):
    urls = [url for url in dict.fromkeys((item.resolved_url, item.url)) if stream_url_valid(url)]
    if settings.STREAM_STABILITY and item.reviewed_url in urls:
        urls.sort(key=lambda url: url != item.reviewed_url)
    return urls


@operation("staff", "admin")
@require_http_methods(["GET", "POST"])
@transaction.atomic
def stability(request, pk):
    if not settings.STREAM_STABILITY:
        raise Http404
    post = request.method == "POST"
    if post:
        catalog_lock()
    rows = DirectoryStation.objects.select_for_update() if post else DirectoryStation.objects
    item = get_object_or_404(rows, pk=pk)
    selection = (request.POST if post else request.GET).get("selection")
    urls = source_urls(item)
    url = next((u for u in urls if analysis_jobs.fingerprint(u) == selection), None)
    if not url:
        return JsonResponse({}, status=409)
    if post:
        mode = request.POST.get("mode", "auto")
        if mode not in ("auto", "repeat", "deep"):
            return JsonResponse({}, status=400)
        job = analysis_jobs.enqueue(item, url, mode)
    else:
        job = analysis_jobs.latest(item, url)
    return JsonResponse(analysis_jobs.describe(job), headers={"Cache-Control": "no-store"})


def public_web_index():
    _, rows = live_rows("web")
    by_id, by_url = {}, {}
    for row in rows:
        by_id[row["id"]] = row
        for stream in row["streams"]:
            by_url.setdefault(stream["url"], {})[row["id"]] = row
    return by_id, by_url


def source_matches(item, public):
    by_id, by_url = public
    matches = {}
    linked_id = str(item.station_id)
    if linked_id in by_id:
        matches[linked_id] = by_id[linked_id]
    for url in source_urls(item):
        matches.update(by_url.get(url, {}))
    return list(matches.values())


def source_station(candidate):
    if candidate.station_id is None:
        # Seed editable fields once. Keep the full source metadata on DirectoryStation.
        seed = normalize(dict(name=candidate.name, genre=candidate.metadata.get("tags", []),
                              language=candidate.metadata.get("languages", [])))
        mapping = editorial.genres()
        selected = []
        for term in split(editorial.canonical(seed["genre"], mapping)):
            if term.casefold() in mapping and len(",".join([*selected, term])) <= 100:
                selected.append(term)
        seed["genre"] = ",".join(selected)
        fields = {key: seed[key] for key in (*VOCAB, "aliases", "language", "genre") if key in seed}
        if len(fields["language"]) > Station._meta.get_field("language").max_length:
            del fields["language"]
        candidate.station = Station.objects.create(
            **fields,
            kind="web", name=candidate.name, country=candidate.country,
            region=candidate.region, website=candidate.metadata.get("homepage", ""),
            directory_only=True, source="Radio Browser", rights="Logo soggetto a revisione",
        )
        candidate.save(update_fields=["station"])
    if candidate.station.kind != "web":
        raise ValidationError("La fonte è associata a una stazione FM.")
    return candidate.station


def add_source(candidate, url, operator, matches):
    if any(row["id"] != str(candidate.station_id) for row in matches):
        raise ValidationError("Lo stream è già nel catalogo. Apri la stazione esistente prima di procedere.")
    item = source_station(candidate)
    codec, bitrate = candidate.metadata.get("codec"), candidate.metadata.get("bitrate")
    stream = item.streams.filter(url=url).order_by("priority", "pk").first()
    if not stream:
        stream = Stream.objects.create(
            station=item, url=url, priority=0,
            codec=codec[:32].encode()[:32].decode(errors="ignore") if isinstance(codec, str) else "",
            bitrate=bitrate if type(bitrate) is int and 0 < bitrate <= 1000000 else None,
        )
    others = list(item.streams.exclude(pk=stream.pk).order_by("priority", "pk"))
    if any(other.priority <= stream.priority for other in others) or stream.priority:
        for priority, other in enumerate(others, start=1):
            if other.priority != priority:
                other.priority = priority
                other.save(update_fields=["priority"])
    stream.priority = 0
    stream.directory_approved_url = url
    stream.save(update_fields=["priority", "directory_approved_url"])
    candidate.review = "fluid"
    candidate.reviewed_url = url
    candidate.reviewed_by = operator
    candidate.reviewed_at = timezone.now()
    candidate.save(update_fields=["review", "reviewed_url", "reviewed_by", "reviewed_at"])
    update_catalog([item])


@operation("staff", "admin")
@require_http_methods(["GET", "POST"])
@transaction.atomic
def source(request, pk):
    data = request.POST if request.method == "POST" else None
    if data is not None:
        catalog_lock()
    rows = DirectoryStation.objects.select_for_update() if data is not None else DirectoryStation.objects
    item = get_object_or_404(rows, pk=pk)
    urls = source_urls(item)
    matches = source_matches(item, public_web_index())
    query = request.GET.urlencode()
    suffix = f"?{query}" if query else ""
    back = reverse("ops_sources") + suffix
    here = reverse("ops_source", args=[item.pk]) + suffix
    if data is not None and data.get("action") == "remove":
        target = next((match for match in matches if match["id"] == data.get("station_id")), None)
        if target is None:
            raise Http404
        update_catalog(remove=[("web", target["id"])])
        if item.station_id is None and len(matches) == 1:
            # Keep the existing identity available if this source is added again.
            item.station = Station.objects.filter(pk=target["id"], kind="web").first()
            if item.station_id:
                item.save(update_fields=["station"])
        messages.success(request, f"{target['name']} rimossa da Esplora e dal catalogo della radio.")
        return redirect(back if data.get("return_to") == "list" else here)
    if data is not None and data.get("action") == "add":
        try:
            observed = signing.loads(data.get("observed", ""), salt="directory-listen", max_age=3600)
            url = data.get("stream_url")
            if observed != [str(item.pk), item.url, item.resolved_url] or url not in urls:
                raise ValidationError("Lo stream è cambiato. Ascoltalo di nuovo.")
            with transaction.atomic():
                if settings.STREAM_STABILITY:
                    analysis_jobs.check_publication(item, url, data, request.user.get_username())
                add_source(item, url, request.user.get_username(), matches)
        except signing.BadSignature:
            messages.error(request, "Riapri la scheda e ascolta di nuovo lo stream.")
        except ValidationError as exc:
            messages.error(request, exc.messages[0])
        else:
            messages.success(request, "Stazione disponibile in Esplora e nel catalogo della radio.")
        return redirect(here)
    logo_station = item.station
    if len(matches) == 1 and str(item.station_id) != matches[0]["id"]:
        logo_station = Station.objects.filter(pk=matches[0]["id"], kind="web").first()
    logo_allowed = len(matches) <= 1 and (
        logo_station.kind == "web" if logo_station else not matches
    )
    logo_post = data is not None and data.get("action") == "logo"
    if logo_post and not logo_allowed:
        raise Http404
    logo_form = LogoForm(data, request.FILES) if logo_post else LogoForm()
    if logo_post and logo_form.is_valid():
        try:
            with transaction.atomic():
                target = logo_station or source_station(item)
                online = save_station_logo(target, logo_form.cleaned_data["thumbnail"])
        except ValidationError as exc:
            logo_form.add_error(None, exc)
            if logo_station:
                logo_station.refresh_from_db(fields=["logo"])
        else:
            messages.success(request, "Logo aggiornato in Esplora." if online else "Logo salvato per la pubblicazione.")
            return redirect(here + "#logo-stazione")
    review_post = data is not None and not logo_post
    form = DirectoryReviewForm(data if review_post else None, instance=item)
    if review_post and form.is_valid():
        if form.cleaned_data["confirm_review"]:
            item.reviewed_url = item.resolved_url or item.url
            item.reviewed_by = request.user.get_username()
            item.reviewed_at = timezone.now()
        item.save(update_fields=["review", "reviewed_url", "reviewed_by", "reviewed_at"])
        messages.success(request, "Esito salvato.")
        return redirect(here)
    analyses = {}
    if settings.STREAM_STABILITY:
        for url in urls:
            analyses[url] = dict(selection=analysis_jobs.fingerprint(url),
                                 **analysis_jobs.describe(analysis_jobs.latest(item, url)))
    response = render(request, "operations/source.html", {
        "analyses": analyses,
        "title": item.name, "form": form, "source": item, "back": back, "urls": urls, "here": here,
        "logo_form": logo_form if logo_allowed else None, "logo": logo_preview(logo_station),
        "logo_query": logo_query(logo_station.name if logo_station else item.name),
        "logo_name": logo_station.name if logo_station else item.name,
        "observed": signing.dumps([str(item.pk), item.url, item.resolved_url], salt="directory-listen"),
        "matches": matches, "conflict": any(row["id"] != str(item.station_id) for row in matches),
    })
    response["Referrer-Policy"] = "same-origin"
    return response


@operation("staff", "admin")
@require_GET
def publications(request):
    return listing(request, "Release software", Publication.objects.filter(kind="release").order_by("-pk"),
                   lambda row: (f"{row.kind} · {row.version or row.pk}",
                                f"{row.author} · {'Attiva' if row.active else 'Sospesa'}",
                                reverse("ops_publication", args=[row.pk])))


class RolloutForm(forms.Form):
    rollout_percent = forms.IntegerField(min_value=0, max_value=100)
    pilot_cohort = forms.IntegerField(min_value=0, max_value=99, required=False)
    active = forms.BooleanField(required=False)


@operation("staff", "admin")
@require_http_methods(["GET", "POST"])
@transaction.atomic
def publication(request, pk):
    if request.method == "POST" and role(request.user) != "admin":
        raise PermissionDenied
    rows = Publication.objects.select_for_update() if request.method == "POST" else Publication.objects
    item = get_object_or_404(rows, pk=pk, kind="release")
    if request.method == "POST":
        form = RolloutForm(request.POST)
        if not form.is_valid():
            messages.error(request, "Inserisci una percentuale tra 0 e 100 e una coorte tra 0 e 99, se prevista.")
            return redirect("ops_publication", pk=pk)
        for field, value in form.cleaned_data.items():
            setattr(item, field, value)
        item.save(update_fields=["rollout_percent", "pilot_cohort", "active"])
        messages.success(request, "Distribuzione della release aggiornata.")
        return redirect("ops_publications")
    return render(request, "operations/publication.html", {
        "title": f"Release {item.version}", "publication": item,
    })


@operation("admin")
@require_GET
def accounts(request):
    return listing(request, "Account e ruoli", User.objects.prefetch_related("groups").order_by("username", "pk"),
                   lambda row: (row.username, f"{assigned_role(row).title()}{'' if row.is_active else ' · Disattivato'}",
                                reverse("ops_account", args=[row.pk])),
                   create=reverse("ops_account_add"), filter_by="username__icontains")


def save_account(user, data):
    before = assigned_role(user) if user.pk else "user"
    selected = data["portal_role"]
    user.username = data["username"]
    user.is_active = data["is_active"]
    user.is_superuser = selected == "admin"
    user.is_staff = selected in OPERATORS
    if data["password"]:
        user.set_password(data["password"])
    if user.pk and not data["password"]:
        user.save(update_fields=["username", "is_active", "is_superuser", "is_staff"])
    else:
        user.save()
    group = Group.objects.get(name=STAFF_GROUP)
    if selected == "staff":
        user.groups.add(group)
    else:
        user.groups.remove(group)
    if selected in OPERATORS and data["password"]:
        confirm_operator_password(user)
    elif before != selected:
        OperatorPassword.objects.filter(user=user).delete()


@operation("admin")
@require_http_methods(["GET", "POST"])
@sensitive_post_parameters("password", "confirmation")
@transaction.atomic
def account(request, pk=None):
    data = request.POST if request.method == "POST" else None
    if data is not None:
        admins = list(User.objects.select_for_update().filter(
            is_active=True, is_superuser=True
        ).order_by("pk").values_list("pk", flat=True))
        actor = User.objects.get(pk=request.user.pk)
        if role(actor) != "admin" or password_pending(actor):
            raise PermissionDenied
    users = User.objects.select_for_update() if data is not None else User.objects
    user = get_object_or_404(users, pk=pk) if pk else User()
    form = AccountForm(data, target=user if pk else None)
    if data is not None and form.is_valid():
        if admins == [pk] and (
            form.cleaned_data["portal_role"] != "admin" or not form.cleaned_data["is_active"]
        ):
            form.add_error(None, "Deve rimanere almeno un amministratore attivo.")
        else:
            try:
                with transaction.atomic():
                    save_account(user, form.cleaned_data)
            except IntegrityError:
                form.add_error("username", "Nome utente già in uso.")
            else:
                if user.pk == request.user.pk and user.is_active:
                    update_session_auth_hash(request, user)
                messages.success(request, "Account salvato.")
                return redirect("ops_accounts")
    return render(request, "operations/edit.html", {
        "title": user.username if pk else "Nuovo account", "form": form, "back": reverse("ops_accounts"),
    })


class DeviceNameForm(forms.ModelForm):
    class Meta:
        model = Device
        fields = ("name",)
        labels = {"name": "Nome del dispositivo"}


@operation("staff", "admin")
@require_GET
def devices(request):
    return listing(
        request, "Dispositivi", Device.objects.order_by("name", "pk"),
        lambda row: (
            row.label, " · ".join([
                "Abilitato" if row.enabled else "Disabilitato",
                f"In esecuzione: {row.running_version}" if row.running_version else "Versione sconosciuta",
            ]),
            reverse("ops_device", args=[row.pk]),
        ),
        create=reverse("ops_device_add") if role(request.user) == "admin" else None, filter_by=("name__icontains", "digest__startswith"),
    )


@operation("admin")
@require_http_methods(["GET", "POST"])
def device_add(request):
    form = DeviceNameForm(request.POST if request.method == "POST" else None)
    if request.method == "POST" and form.is_valid():
        item, token = issue_device(name=form.cleaned_data["name"])
        return render(request, "operations/device_add.html", {
            "title": "Token dispositivo", "device": item, "token": token,
        })
    return render(request, "operations/device_add.html", {"title": "Emetti token dispositivo", "form": form})


@operation("staff", "admin")
@require_http_methods(["GET", "POST"])
def device(request, pk):
    if request.method == "POST" and role(request.user) != "admin":
        raise PermissionDenied
    item = get_object_or_404(Device, pk=pk)
    action = request.POST.get("action")
    form = DeviceNameForm(request.POST if action == "rename" else None, instance=item)
    if request.method == "POST":
        if action == "delete":
            item.delete()
            messages.success(request, "Dispositivo e report associati eliminati.")
            return redirect("ops_devices")
        if action == "rename":
            if form.is_valid():
                Device.objects.filter(pk=item.pk).update(name=form.cleaned_data["name"])
                messages.success(request, "Nome salvato.")
                return redirect("ops_device", pk=pk)
        else:
            enabled = request.POST.get("enabled")
            if enabled not in {"0", "1"}:
                raise Http404
            Device.objects.filter(pk=item.pk).update(enabled=enabled == "1")
            messages.success(request, "Dispositivo aggiornato.")
            return redirect("ops_devices")
    offer = None
    if item.enabled and item.running_version and item.update_cohort is not None:
        offer = release_offer(item.running_model, item.running_version, item.update_cohort)
    return render(request, "operations/device.html", {
        "title": item.label, "device": item, "form": form, "offer": offer,
    })


@operation("staff", "admin")
@require_http_methods(["GET", "POST"])
def support(request):
    if request.method == "POST":
        reference = request.POST.get("device", "")
        if len(reference) != 16:
            raise Http404
        try:
            item = Device.objects.get(enabled=True, digest__startswith=reference)
        except (Device.DoesNotExist, Device.MultipleObjectsReturned) as exc:
            raise Http404 from exc
        if request_report(item, request.user.get_username()):
            messages.success(request, "Richiesta valida per 15 minuti.")
        else:
            messages.warning(request, "Dispositivo non abilitato o richiesta già in corso.")
        return redirect("ops_support")
    rows = SupportReport.objects.select_related("device").order_by("-requested_at", "-pk")
    return render(request, "operations/support.html", {
        "title": "Supporto", "page_obj": Paginator(rows, 30).get_page(request.GET.get("page")),
        "device_refs": [(item.pk[:16], item.label)
                        for item in Device.objects.filter(enabled=True).only("name").order_by("name", "pk")],
    })


@operation("staff", "admin")
@require_GET
def report(request, pk):
    item = get_object_or_404(SupportReport, pk=pk)
    return render(request, "operations/report.html", {"title": "Report tecnico", "report": item})


@operation("admin")
@require_POST
def delete_report(request, pk):
    get_object_or_404(SupportReport, pk=pk).delete()
    messages.success(request, "Report eliminato.")
    return redirect("ops_support")


def legacy(request, destination, **kwargs):
    if request.method not in ("GET", "HEAD"):
        return HttpResponseNotAllowed(["GET", "HEAD"])
    try:
        return redirect(destination, **kwargs)
    except NoReverseMatch as exc:
        raise Http404 from exc
