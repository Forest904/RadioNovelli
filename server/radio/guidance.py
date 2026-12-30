"""Conservative suggestions and advisory checks. Never publish from this module."""

from collections import defaultdict
import csv
from functools import cache
import json
from pathlib import Path
import re
import unicodedata

from django.http import Http404, JsonResponse
from django.views.decorators.http import require_GET, require_POST

from . import analysis_jobs, editorial, stream_history
from .access import operation
from .directory import REGIONS
from .editorial_v1 import LANGUAGES, VOCAB, normalize, split
from .models import StaffWorkspace, Stream
from .stability import GREEN

staff = operation("staff", "admin")
DATA = Path(__file__).with_name("data")
COUNTRIES = (DATA / "countries.txt").read_text().split()
LANG = {**json.loads((DATA / "languages.json").read_text()), **LANGUAGES, "nl": "Olandese", "ro": "Rumeno"}
LANG.update({v.casefold(): v for v in LANG.values()})
CATEGORIES = {
    "place": "Località",
    "genre": "Generi",
    "logo": "Logo condiviso",
    "format": "Incompatibilità",
    "alternative": "Stream migliore",
    "rate": "Bitrate",
}


def fold(value):
    return "".join(c for c in unicodedata.normalize("NFD", value.casefold()) if not unicodedata.combining(c))


@cache
def places():
    index = defaultdict(list)
    with (DATA / "municipalities.csv").open(encoding="utf-8") as file:
        for name, province, region in csv.reader(file):
            index[fold(name)].append((name, province, region))
    return dict(index)


@staff
@require_GET
def geography(request):
    if "city" not in request.GET:
        return JsonResponse(dict(countries=COUNTRIES, regions=list(REGIONS)))
    query = fold(request.GET["city"].strip()[:100])
    region = request.GET.get("region", "")
    rows = (
        r
        for name, group in places().items()
        if name.startswith(query)
        for r in group
        if not region or r[2] == region
    )
    from itertools import islice

    return JsonResponse(dict(results=list(islice(rows, 30)), exact=places().get(query, [])))


def token(*data):
    return analysis_jobs.fingerprint(json.dumps(data, sort_keys=True))


def ignored(user):
    return set(
        StaffWorkspace.objects.filter(owner=user, section="checks")
        .values_list("dismissed", flat=True)
        .first()
        or []
    )


@staff
@require_POST
def dismiss(request):
    from django.db import transaction

    key = request.POST.get("key", "")
    if not re.fullmatch("[0-9a-f]{64}", key):
        raise Http404
    with transaction.atomic():
        pref, _ = StaffWorkspace.objects.select_for_update().get_or_create(
            owner=request.user, section="checks"
        )
        pref.dismissed = list(dict.fromkeys([key, *pref.dismissed]))[:2000]
        pref.save()
    return JsonResponse({"ok": True})


def seed(source):
    meta = source.metadata
    row = normalize(dict(name=source.name, genre=meta.get("tags", []), language=meta.get("languages", [])))
    mapping = editorial.genres()
    chosen = []
    for term in split(editorial.canonical(row["genre"], mapping)):
        if term.casefold() in mapping and len(",".join([*chosen, term])) <= 100:
            chosen.append(term)
    languages = [LANG[s.casefold()] for s in split(meta.get("languagecodes", [])) if s.casefold() in LANG]
    if not languages:
        languages = [LANG[s.casefold()] for s in split(row["language"]) if s.casefold() in LANG]
    language = ",".join(dict.fromkeys(languages))
    region = source.region if source.country != "IT" or source.region in REGIONS else ""
    return dict(
        name=source.name,
        country=source.country,
        region=region,
        website=meta.get("homepage", ""),
        language=language if len(language) <= 40 else "",
        genre=",".join(chosen),
        **{k: row[k] for k in ("aliases", "program_type", "decade", "coverage") if k in row},
    )


def suggestions(source, item, dismissed):
    if not source:
        return []
    initial = seed(source)
    raw = normalize(dict(name=source.name, genre=source.metadata.get("tags", [])))
    proposals = []

    def offer(field, value, reason, certain=False):
        if not value or getattr(item, field, None):
            return
        key = token(str(source.pk), field, value, reason, source.name, item.country, item.region)
        if key in dismissed:
            return
        label = ", ".join(VOCAB[field][v] for v in value) if field in VOCAB else value
        proposals.append(
            dict(
                field=field,
                title=editorial.TRACKED.get(field, "Sito"),
                value=value,
                label=label,
                reason=reason,
                certain=certain,
                key=key,
            )
        )

    for field in ("country", "language", "genre", "website", "program_type", "decade"):
        offer(field, initial.get(field), "Radio Browser", True)
    if item.country == source.country:
        offer("region", initial["region"] or source.region, "Radio Browser", source.region in REGIONS)
    for field in ("activity", "mood"):
        offer(field, raw.get(field), "Tag della fonte")
    if item.country == source.country == "IT":
        words = fold(source.name).split()
        for size in range(min(5, len(words)), 0, -1):
            matches = [
                r
                for i in range(len(words) - size + 1)
                for r in places().get(" ".join(words[i : i + size]), [])
                if not item.region or r[2] == item.region
            ]
            if matches:
                if len(matches) == 1:
                    offer("city", matches[0][0], "Nome emittente · " + matches[0][1])
                break
    if not item.genre and not initial["genre"]:
        mapping = editorial.genres()
        possible = {
            mapping[part]
            for tag in source.metadata.get("tags", [])
            for part in tag.casefold().split()
            if len(part) >= 3 and part in mapping
        }
        if possible:
            offer("genre", ",".join(sorted(possible)[:3]), "Parole nei tag")
    return proposals


def checks(rows, user=None):
    result = defaultdict(list)
    logos = defaultdict(list)
    keys = set()
    alternatives = defaultdict(list)
    for station_id, url, resolved, approved in Stream.objects.filter(station_id__in=rows.keys()).values_list(
        "station_id", "url", "resolved_url", "directory_approved_url"
    ):
        key = analysis_jobs.fingerprint(url if approved == url else resolved or url)
        keys.add(key)
        alternatives[str(station_id)].append(key)
    for pk, row in rows.items():
        logo = (row.get("logo") or {}).get("sha256")
        if logo:
            logos[logo].append(pk)
        keys.update(analysis_jobs.fingerprint(s["url"]) for s in row["streams"])
    reports = stream_history.summaries(keys)
    rates = defaultdict(list)
    for key, metrics in (
        stream_history.recent(keys)
        .filter(
            grade__in=(*GREEN, "risk"), started__isnull=False, finished__isnull=False, metrics__bitrate__gt=0
        )
        .values_list("fingerprint", "metrics__bitrate")
    ):
        if len(rates[key]) < 2 and isinstance(metrics, (float, int)):
            rates[key].append(metrics)
    hidden = ignored(user) if user else set()
    mapping = editorial.genres()
    for pk, row in rows.items():

        def flag(kind, text, evidence, level=1):
            key = token(pk, kind, evidence)
            if key not in hidden:
                result[pk].append(dict(kind=kind, text=text, level=level, key=key))

        country, region, city = (row.get(k, "") for k in ("country", "region", "city"))
        locations = places().get(fold(city), [])
        if (
            region in REGIONS
            and country != "IT"
            or (
                country == "IT"
                and region
                and (region not in REGIONS or locations and not any(r[2] == region for r in locations))
            )
        ):
            flag("place", "Verifica Paese, regione e comune", [country, region, city])
        genre = row.get("genre", "")
        canonical = editorial.canonical(genre, mapping)
        if canonical != ",".join(split(genre)):
            flag("genre", "Uniforma i generi · " + canonical, [genre, canonical])
        logo = (row.get("logo") or {}).get("sha256")
        if logo and len(logos[logo]) > 1:
            other = next(k for k in logos[logo] if k != pk)
            flag("logo", "Logo condiviso con " + rows[other]["name"], [logo, other], 2)
        main = row["streams"][0]
        fingerprints = [analysis_jobs.fingerprint(s["url"]) for s in row["streams"]]
        key = fingerprints[0]
        grade = reports[key]["grade"]
        if grade == "unsupported":
            flag("format", "Stream incompatibile", key, 0)
        if grade not in ("queued", "running"):
            for alt in alternatives[pk] + fingerprints[1:]:
                quality = reports[alt]["grade"]
                if quality in GREEN and stream_history.SCORES[quality] > stream_history.SCORES.get(grade, 0):
                    flag("alternative", "Confronta lo stream migliore", [key, grade, alt, quality])
                    break
        rate = main.get("bitrate")
        if rate and len(rates[key]) == 2 and all(abs(v - rate) > rate * 0.25 for v in rates[key]):
            flag(
                "rate",
                f"Bitrate dichiarato {rate} kbps, misurati {rates[key][0]} e {rates[key][1]} kbps",
                [key, rate, rates[key]],
            )
    return result
