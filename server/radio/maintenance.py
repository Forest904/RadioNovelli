from collections import Counter, defaultdict
from datetime import timedelta
from difflib import SequenceMatcher
from itertools import combinations
import re
import unicodedata
from urllib.parse import urlsplit

from django.conf import settings
from django.contrib import messages
from django.core.exceptions import ValidationError
from django.core.paginator import Paginator
from django.db import transaction
from django.db.models import Count
from django.urls import reverse
from django.http import Http404
from django.shortcuts import get_object_or_404, redirect, render
from django.utils import timezone
from django.views.decorators.http import require_http_methods

from . import analysis_jobs as jobs, editorial as edits, stream_history, guidance
from .access import form_id, operation
from .catalog import catalog_lock, live_rows, stream_row, update_catalog
from .editorial_v1 import VOCAB, split
from .models import (CatalogScan, DistinctPair, Genre, MaintenanceClock, Station, Stream,
                     DirectoryStation, WebIssue)
from .stability import GREEN

staff = operation("staff", "admin")
GROUPS = {"all": "Pubblicate", "stable": "Stabili", "risk": "A rischio", "critical": "Critiche",
          "pending": "Da verificare", "missing": "Schede da completare", "logo": "Senza logo",
          "worse": "In peggioramento", "better": "In miglioramento", "recurring": "Problemi ricorrenti",
          "expired": "Verifica scaduta", "never": "Mai verificate", "unknown": "Esito incerto", "unknown_genre": "Generi da rivedere"}


def published():
    return {r["id"]: r for r in live_rows("web")[1]}


ESSENTIAL = {"name": "Nome", "logo": "Logo", "country": "Paese",
             "language": "Lingua", "genre": "Genere", "streams": "Stream"}


def missing_fields(row):
    return [label for key, label in ESSENTIAL.items() if not row.get(key)]


def completeness(row):
    return round(100 * (1 - len(missing_fields(row)) / len(ESSENTIAL)))


def quality_order(row):
    order = {"unstable": 0, "unsupported": 0, "risk": 1, "good": 3, "excellent": 4}
    return order.get(row["stability"], 2), row["name"].casefold()


def summary(rows):
    keys = [jobs.fingerprint(row["streams"][0]["url"]) for row in rows.values()]
    reports = stream_history.summaries(keys)
    vocabulary = edits.genres()
    counts = Counter()
    items = []
    for row, key in zip(rows.values(), keys):
        report = reports[key]
        grade = report["grade"]
        category = ("stable" if grade in GREEN else "risk" if grade == "risk" else
                    "critical" if grade in ("unstable", "unsupported") else "pending")
        groups = {"all", category}
        if report["trend"] in ("up", "down"):
            groups.add("better" if report["trend"] == "up" else "worse")
        if report["recurring"]:
            groups.add("recurring")
        if grade in ("missing", "unknown", "expired"):
            groups.add("never" if grade == "missing" else grade)
        if not row.get("logo"):
            groups.add("logo")
        if missing_fields(row):
            groups.add("missing")
        if any(g.casefold() not in vocabulary for g in split(row.get("genre", ""))):
            groups.add("unknown_genre")
        counts.update(groups)
        items.append(dict(row, groups=groups, stability=grade, label=jobs.LABELS[grade],
                          report=report, completeness=completeness(row)))
    return items, counts


def folded(text):
    return " ".join(re.findall(r"[a-z0-9]+", unicodedata.normalize("NFKD", text.casefold())))


def duplicates(rows):
    ignored = set(DistinctPair.objects.values_list("signature", flat=True))
    addresses = defaultdict(set)
    for pk, url, resolved in Stream.objects.filter(station_id__in=rows.keys()).values_list(
            "station_id", "url", "resolved_url"):
        addresses[str(pk)].update(filter(None, (url, resolved)))
    buckets = defaultdict(set)
    info = {}
    for pk, r in rows.items():
        urls = addresses[pk] | {s["url"] for s in r["streams"]}
        names = {folded(n) for n in [r["name"], *r.get("aliases", [])]} - {""}
        try:
            domain = (urlsplit(r.get("website", "")).hostname or "").removeprefix("www.")
        except ValueError:
            domain = ""
        for u in urls:
            buckets["url", u].add(pk)
        for n in names:
            buckets["name", n].add(pk)
            for word in n.split():
                if len(word) > 2 and word not in ("radio", "music", "web", "star"):
                    buckets[r.get("country"), word[:4]].add(pk)
        info[pk] = (urls, names, domain)
    seen = set()
    for ids in buckets.values():
        for left, right in combinations(sorted(ids), 2):
            if (left, right) in seen:
                continue
            seen.add((left, right))
            a, b = rows[left], rows[right]
            ua, na, da = info[left]
            ub, nb, db = info[right]
            local = any(a.get(k) and a[k] == b.get(k) for k in ("city", "region"))
            if ua & ub:
                reason = "Indirizzo condiviso"
            elif a.get("country") != b.get("country"):
                continue
            elif na & nb and (local or (da and da == db)):
                reason = "Probabile · nome e località o sito"
            elif na & nb or (local and SequenceMatcher(None, folded(a["name"]), folded(b["name"])).ratio() >= .85):
                reason = "Possibile · nomi simili"
            else:
                continue
            signature = jobs.fingerprint(str([(pk, sorted(info[pk][0]), sorted(info[pk][1]), info[pk][2],
                                               *(rows[pk].get(k) for k in ("country", "region", "city")))
                                              for pk in (left, right)]))
            if signature not in ignored:
                yield {"signature": signature, "pair": [a, b], "reason": reason}


def dashboard(user=None):
    rows = published()
    items, counts = summary(rows)
    heartbeat = MaintenanceClock.objects.filter(pk="analysis").first()
    online = heartbeat and heartbeat.heartbeat > timezone.now() - timedelta(seconds=90)
    alerts = guidance.checks(rows,user)
    checked = counts["all"] - counts["pending"]
    reports = Counter()
    for pk, count in WebIssue.objects.filter(closed=None).annotate(total=Count("notes")).values_list("station_id", "total"):
        reports[str(pk)] += max(1, count)
    tasks = []
    for row in items:
        pk = row["id"]
        total = reports.pop(pk, 0)
        groups = row["groups"]
        reasons = [GROUPS[key] for key in ("worse", "recurring", "missing", "unknown_genre", "logo") if key in groups]
        if groups & {"risk", "critical"}:
            reasons.insert(0, row["label"])
        if total:
            reasons.insert(0, f"Segnalazioni ricevute · {total}")
        flags = alerts.get(pk, [])
        reasons.extend(f["text"] for f in flags if f["kind"] != "format")
        if not reasons:
            continue
        if total:
            url, action = reverse("ops_inbox") + "?station=" + pk, "Esamina"
        elif groups & {"risk", "critical", "worse", "recurring"}:
            url, action = reverse("ops_compare", args=[pk]), "Verifica stream"
        else:
            url, action = reverse("ops_station", args=[pk]), "Completa"
        level = 0 if "critical" in groups or total > 1 else 1 if total or groups & {"risk", "worse", "recurring"} else 2
        if flags:
            level = min(level, 1)
            if not total and action == "Completa":
                action = "Verifica scheda"
        tasks.append(dict(name=row["name"], level=level, reasons=reasons, url=url, action=action))
    for pk in reports:
        tasks.append(dict(name="Stazione ritirata", level=1, reasons=["Segnalazioni aperte"],
                          url=reverse("ops_inbox") + "?station=" + pk, action="Esamina"))
    tasks.sort(key=lambda t: (t["level"], t["name"].casefold()))

    def cards(*keys):
        return [(key, GROUPS[key], counts[key]) for key in keys]

    return dict(title="Panoramica", alert_count=len(alerts),
                health_cards=cards("all", "stable", "risk", "critical", "pending", "worse"),
                data_cards=cards("missing", "logo", "unknown_genre"),
                stable=counts["stable"], checked=checked, total=len(rows),
                percent=round(100 * counts["stable"] / checked) if checked else None,
                tasks=tasks, recent=edits.events()[:5], duplicates=sum(1 for _ in duplicates(rows)),
                scan=CatalogScan.objects.exclude(finished=None).order_by("-day").first(),
                scanning=CatalogScan.objects.filter(finished=None).exists(),
                worker="Disattivato" if not settings.STREAM_STABILITY else "Attivo" if online else "In attesa",
                task_count=len(tasks), has_incomplete=any(task["level"] == 2 for task in tasks))


@staff
@require_http_methods(["GET"])
def quality(request):
    items, counts = summary(published())
    keys = ("all", "critical", "risk", "worse", "better", "recurring", "expired", "never", "unknown", "pending", "stable")
    group = request.GET.get("group", "all")
    if group not in keys:
        raise Http404
    query = request.GET.get("q", "").strip()[:180]
    results = [r for r in items if group in r["groups"] and query.casefold() in r["name"].casefold()]
    results.sort(key=quality_order)
    params = request.GET.copy()
    params.pop("page", None)
    return render(request, "operations/quality.html", dict(
        title="Qualità degli stream", query=query, group=group, page_params=params.urlencode(),
        groups=[(key, GROUPS[key], counts[key]) for key in keys],
        page_obj=Paginator(results, 30).get_page(request.GET.get("page"))))


def readable(key, value):
    if not value:
        return "—"
    if isinstance(value, list):
        return ", ".join(VOCAB.get(key, {}).get(v, v) for v in value)
    return VOCAB.get(key, {}).get(value, value)


def confirmation(request, changes, action, rows, selected, conflicts=0):
    return render(request, "operations/confirm.html", dict(
        title=action, token=edits.preview(request.user, changes, action), conflicts=conflicts,
        unchanged=selected - len(changes), count=len(changes),
        preview=[(rows[pk]["name"], [(edits.TRACKED[key], readable(key, old), readable(key, new)) for key, (old, new) in fields.items()])
                 for pk, fields in changes.items()]))


@staff
@require_http_methods(["GET", "POST"])
def quick(request):
    rows = published()
    if request.GET.get("selection"):
        key, ids = request.session.get("bulk_selection", ("", []))
        if key != request.GET["selection"]:
            raise Http404
        rows = {pk: rows[pk] for pk in ids if pk in rows}
    items, counts = summary(rows)
    group = request.GET.get("group", "all")
    query = request.GET.get("q", "").strip()
    items = sorted((i for i in items if group in i["groups"] and query.casefold() in i["name"].casefold()),
                   key=lambda r: r["name"].casefold())
    if request.method == "POST":
        data = request.POST
        try:
            if "token" in data:
                edits.apply(request.user, data["token"])
                messages.success(request, "Modifiche pubblicate.", extra_tags="history-link")
                return redirect(request.get_full_path())
            selected = {i["id"] for i in items} if data.get("all") else set(data.getlist("ids"))
            if not selected or not selected <= rows.keys():
                raise ValidationError("Seleziona almeno una stazione disponibile.")
            if data.get("action") == "test":
                if not settings.STREAM_STABILITY:
                    raise ValidationError("Servizio di verifica disattivato.")
                with transaction.atomic():
                    for pk in selected:
                        jobs.enqueue(Station(pk=pk), rows[pk]["streams"][0]["url"], "repeat")
                messages.success(request, "Verifiche richieste.")
                return redirect(request.get_full_path())
            key = data.get("field")
            if key not in edits.FIELDS:
                raise ValidationError("Seleziona un campo.")
            changes = edits.plan(rows, selected, key, data.get("mode"), data.get("value", ""))
            return confirmation(request, changes, "Modifica " + edits.FIELDS[key], rows, len(selected))
        except ValidationError as exc:
            messages.error(request, exc.messages[0])
    page = Paginator(items, 30).get_page(request.GET.get("page"))
    query_args = request.GET.copy()
    query_args.pop("page", None)
    return render(request, "operations/quick.html", dict(
        title="Modifiche multiple", page_obj=page, page_params=query_args.urlencode(), group=group, query=query,
        groups=GROUPS.items(), fields=edits.FIELDS.items(), vocab={k:v for k,v in VOCAB.items() if k != "coverage"}, enabled=settings.STREAM_STABILITY,
        genre_options=edits.genre_options()))


@staff
@require_http_methods(["GET", "POST"])
def history(request):
    events = edits.events()
    if request.method == "POST":
        event = get_object_or_404(events, pk=form_id(request.POST.get("event")))
        rows = published()
        changes, conflicts = edits.restore_plan(event, rows)
        return confirmation(request, changes, "Ripristino", rows, len(event.changes), conflicts)
    page = Paginator(events, 30).get_page(request.GET.get("page"))
    for event in page:
        event.fields = ", ".join(sorted({edits.TRACKED.get(k, "Dati storici") for delta in event.changes.values() for k in delta}))
    return render(request, "operations/history.html", {"title": "Cronologia modifiche", "page_obj": page})


@staff
@require_http_methods(["GET", "POST"])
def pairs(request):
    from . import workflows
    step = workflows.step(request)
    if step and request.method == "POST" and request.POST.get("signature") != step["key"]:
        raise Http404
    if request.method == "POST":
        try:
            with transaction.atomic():
                catalog_lock()
                entry = next((p for p in duplicates(published()) if p["signature"] == request.POST.get("signature")), None)
                if not entry:
                    raise ValidationError("Coppia cambiata. Ripeti il confronto.")
                if request.POST.get("action") == "ignore":
                    DistinctPair.objects.get_or_create(signature=entry["signature"])
                else:
                    a, b = entry["pair"]
                    if request.POST.get("source") == b["id"]:
                        a, b = b, a
                    if request.POST.get("source") != a["id"]:
                        raise Http404
                    if request.POST.get("action") == "retire" and request.POST.get("confirm"):
                        update_catalog(remove=[("web", a["id"])])
                    elif request.POST.get("action") == "copy":
                        stream = next((s for s in a["streams"] if jobs.fingerprint(s["url"]) == request.POST.get("key")), None)
                        if not stream:
                            raise Http404
                        target = get_object_or_404(Station, pk=b["id"], kind="web")
                        if stream["url"] in {stream_row(s)["url"] for s in target.streams.all()}:
                            raise ValidationError("Stream già presente.")
                        add_alternative(target, stream)
                    else:
                        raise ValidationError("Conferma il ritiro.")
            messages.success(request, "Operazione completata.")
        except ValidationError as exc:
            messages.error(request, exc.messages[0])
        return redirect(request.get_full_path())
    entries = [p for p in duplicates(published()) if not step or p["signature"] == step["key"]]
    for entry in entries:
        for row in entry["pair"]:
            for stream in row["streams"]:
                stream["key"] = jobs.fingerprint(stream["url"])
    return render(request, "operations/pairs.html", {"title": "Possibili duplicati", "entries": entries, "step": step})


def add_alternative(item, stream):
    maximum = item.streams.order_by("-priority").values_list("priority", flat=True).first()
    Stream.objects.create(station=item, priority=(maximum or 0) + 1, url=stream["url"],
                          codec=stream.get("codec", ""), bitrate=stream.get("bitrate"))


@staff
@require_http_methods(["GET", "POST"])
def genres(request):
    if request.method == "POST":
        data = request.POST
        try:
            with transaction.atomic():
                catalog_lock()
                rows = published()
                genre = get_object_or_404(Genre, pk=form_id(data["id"])) if data.get("id") else Genre()
                old = [genre.name, *genre.synonyms] if genre.pk else []
                other = None
                if data.get("merge"):
                    other = get_object_or_404(Genre, pk=form_id(data["merge"]), active=True)
                    if not genre.pk or other == genre:
                        raise ValidationError("Seleziona un genere diverso.")
                    old.extend([other.name, *other.synonyms])
                name = data.get("name", "").strip()
                family = data.get("family", genre.family).strip() or "Altri generi"
                if len(family) > 60:
                    raise ValidationError("La famiglia può contenere al massimo 60 caratteri.")
                inherited = [genre.name] if genre.pk else []
                if other:
                    inherited.extend([other.name, *other.synonyms])
                terms = {v.casefold(): v for v in [*inherited, *split(data.get("synonyms", ""))]}
                terms.pop(name.casefold(), None)
                if not name or "," in name or any(len(v) > 80 for v in [name, *terms.values()]):
                    raise ValidationError("Usa nomi di massimo 80 caratteri senza virgole.")
                reserved = {v.casefold() for g in Genre.objects.exclude(pk__in=[i.pk for i in [genre, other] if i and i.pk])
                            for v in [g.name, *g.synonyms]}
                if reserved & ({name.casefold()} | terms.keys()):
                    raise ValidationError("Nome o sinonimo già associato.")
                mapping = {term: name for term in [*terms, name.casefold()]}
                changes = {}
                used = False
                for pk, row in rows.items():
                    value = row.get("genre", "")
                    used |= any(g.casefold() in mapping or g.casefold() in {t.casefold() for t in old} for g in split(value))
                    if any(g.casefold() in mapping for g in split(value)) and (new := edits.canonical(value, mapping)) != value:
                        changes[pk] = {"genre": [value, new]}
                if data.get("disable") and used:
                    raise ValidationError("Il genere è ancora in uso.")
                stamp = jobs.fingerprint(str((genre.pk, old, name, family, terms, changes, data.get("disable"))))
                if (other or changes) and data.get("stamp") != stamp:
                    return render(request, "operations/genres.html", dict(
                        title="Anteprima generi", stamp=stamp, params=[(k,v) for k,v in data.items()
                        if k not in ("csrfmiddlewaretoken", "stamp")], name=name, old=old,
                        affected=[rows[k]["name"] for k in changes]))
                if other:
                    other.delete()
                genre.name, genre.synonyms, genre.active = name, list(terms.values()), not data.get("disable")
                genre.family = family
                genre.save()
                if changes:
                    edits.apply(request.user, edits.preview(request.user, changes, "Generi"))
            messages.success(request, "Vocabolario aggiornato.")
        except ValidationError as exc:
            messages.error(request, exc.messages[0])
        return redirect("ops_genres")
    mapping = edits.genres()
    counts = Counter(term for r in published().values() for term in
                     split(edits.canonical(r.get("genre", ""), mapping)))
    entries = list(Genre.objects.order_by("family", "name"))
    for entry in entries:
        entry.count = counts[entry.name]
    return render(request, "operations/genres.html", dict(title="Generi musicali", entries=entries, families=sorted({g.family for g in entries}),
                  unknown=sorted(set(counts) - set(mapping.values()))))


@staff
@require_http_methods(["GET", "POST"])
@transaction.atomic
def compare(request, pk):
    from . import workflows
    step = workflows.step(request, pk)
    from django.core import signing
    from django.http import JsonResponse
    from .catalog import active_heads, save_catalog_changes

    post = request.method == "POST"
    if post:
        catalog_lock()
    item = get_object_or_404(Station, pk=pk, kind="web")
    rows = published()
    online = rows.get(str(pk))
    streams = list(item.streams.order_by("priority", "pk"))
    options = [stream_row(s) for s in streams]
    urls = [s["url"] for s in options]
    current = online["streams"] if online else []
    observed = [str(pk), request.user.pk, options, current]
    data = request.POST if post else request.GET
    if "selection" in data:
        if not settings.STREAM_STABILITY:
            raise Http404
        url = next((u for u in urls if jobs.fingerprint(u) == data["selection"]), None)
        if not url:
            return JsonResponse({}, status=409)
        if post and data.get("mode") not in {"auto", "repeat", "deep"}:
            return JsonResponse({}, status=400)
        job = jobs.enqueue(item, url, data.get("mode")) if post else jobs.latest(item, url)
        return JsonResponse(stream_history.describe(job, url, urls))
    if post:
        try:
            with transaction.atomic():
                if data.get("action") == "test" and settings.STREAM_STABILITY:
                    for url in urls:
                        jobs.enqueue(item, url, "repeat")
                    messages.success(request, "Verifiche richieste. Gli esiti si aggiornano in questa pagina.")
                else:
                    url = data.get("stream_url")
                    if (not online or url not in urls or data.get("heard") != jobs.fingerprint(url)
                            or signing.loads(data.get("observed", ""), salt="compare", max_age=3600) != observed):
                        raise ValidationError("Riapri il confronto e ascolta lo stream selezionato.")
                    if settings.STREAM_STABILITY:
                        jobs.check_publication(item, url, data, request.user.get_username())
                    index = urls.index(url)
                    streams.insert(0, streams.pop(index))
                    for priority, stream in enumerate(streams):
                        stream.priority = priority
                        stream.save(update_fields=["priority"])
                    # Promote only the reviewed endpoint. Keep other published
                    # fallbacks intact even if their drafts have changed.
                    ordered = [options[index], *(s for s in current if s["url"] != url)]
                    online["streams"] = [dict(s, priority=i) for i, s in enumerate(ordered)]
                    save_catalog_changes(active_heads(), {"web": {str(pk): online}})
                    messages.success(request, "Stream principale aggiornato.")
        except signing.BadSignature:
            messages.error(request, "Confronto scaduto.")
        except ValidationError as exc:
            messages.error(request, exc.messages[0])
        return redirect(request.get_full_path())
    signed = signing.dumps(observed, salt="compare", compress=True)
    analyses = {}
    reports = stream_history.summaries([jobs.fingerprint(u) for u in urls])
    for stream in options:
        url = stream["url"]
        info = stream_history.describe(jobs.latest(item, url), url, urls, reports)
        stream.update(info, key=jobs.fingerprint(url), primary=bool(current and url == current[0]["url"]))
        if settings.STREAM_STABILITY:
            analyses[url] = dict(info, selection=stream["key"])
    return render(request, "operations/compare.html", dict(
        title=item.name, step=step, source=item, endpoints=options, analyses=analyses, conflict=not online,
        endpoint=reverse("ops_compare", args=[pk]), observed=signed))


@staff
@require_http_methods(["GET"])
def history_stream(request, kind, pk):
    from django.http import JsonResponse
    from .operations import source_urls

    if not settings.STREAM_STABILITY:
        raise Http404
    if kind == "source":
        urls = source_urls(get_object_or_404(DirectoryStation, pk=pk))
    elif kind == "station":
        station = get_object_or_404(Station, pk=pk, kind="web")
        urls = [stream_row(s)["url"] for s in station.streams.all()]
        urls.extend(s["url"] for s in published().get(str(pk), {}).get("streams", []))
    else:
        raise Http404
    key = request.GET.get("selection")
    if key not in {jobs.fingerprint(u) for u in urls}:
        raise Http404
    if "detail" in request.GET:
        job = get_object_or_404(stream_history.recent([key]), pk=form_id(request.GET["detail"]),
                                started__isnull=False, finished__isnull=False)
        return JsonResponse({k: job.metrics[k] for k in ("normal", "stress", "reason", "codec", "bitrate")
                             if k in job.metrics})
    return JsonResponse({"records": list(stream_history.records(key))})
