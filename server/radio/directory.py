"""Radio Browser import and read-only search of published Web stations."""
import json
import random
import re
import socket
import uuid
from collections import Counter
from datetime import timedelta
from urllib.parse import urlencode, urlsplit
from urllib.request import HTTPRedirectHandler, Request, build_opener

from django.core import signing
from django.db import transaction
from django.db.models import Q
from django.http import HttpResponseBadRequest, JsonResponse
from django.utils import timezone
from django.views.decorators.http import require_GET

from .catalog import live_rows
from .editorial import genres
from .editorial_v1 import LANGUAGES, VOCAB, split
from .models import DirectoryArea, DirectoryStation

PAGE_SIZE = 25
REGIONS = dict(zip(
    ("Abruzzo", "Basilicata", "Calabria", "Campania", "Emilia-Romagna",
     "Friuli-Venezia Giulia", "Lazio", "Liguria", "Lombardia", "Marche",
     "Molise", "Piemonte", "Puglia", "Sardegna", "Sicilia", "Toscana",
     "Trentino-Alto Adige", "Umbria", "Valle d'Aosta", "Veneto"),
    ("65", "77", "78", "72", "45", "36", "62", "42", "25", "57",
     "67", "21", "75", "88", "82", "52", "32", "55", "23", "34"),
))
REGION_CODES = {f"IT-{code}": name for name, code in REGIONS.items()}


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, *args, **kwargs):
        return None


def mirrors():
    hosts = {"de1.api.radio-browser.info"}
    try:
        for address in {item[4][0] for item in socket.getaddrinfo(
            "all.api.radio-browser.info", 443, type=socket.SOCK_STREAM
        )}:
            try:
                host = socket.gethostbyaddr(address)[0]
            except OSError:
                continue
            if re.fullmatch(r"[a-z0-9-]+\.api\.radio-browser\.info", host):
                hosts.add(host)
    except OSError:
        pass
    result = sorted(hosts)
    random.shuffle(result)
    return result


def fetch_area(area):
    opener = build_opener(NoRedirect())
    for host in mirrors():
        try:
            rows = {}
            for offset in range(0, 10000, 250):
                params = dict(countrycode=area.country, order="name",
                              limit=250, offset=offset)
                if area.region:
                    params.update(state=area.region, stateExact="true")
                path = "/json/stations/search?" + urlencode(params)
                req = Request("https://" + host + path, headers={"User-Agent": "Radio4G/1"})
                with opener.open(req, timeout=8) as response:
                    payload = response.read(2_000_001)
                if len(payload) > 2_000_000:
                    raise ValueError("Risposta Radio Browser troppo grande")
                page = json.loads(payload)
                if not isinstance(page, list) or len(page) > 250:
                    raise ValueError("Pagina Radio Browser non valida")
                for row in page:
                    if not isinstance(row, dict):
                        raise ValueError("Stazione Radio Browser non valida")
                    item = normalize(row, area.country)
                    if item:
                        rows[item[0]] = item[1]
                if len(page) < 250:
                    return rows
            raise ValueError("Area oltre il limite di importazione")
        except (OSError, ValueError):
            continue
    raise ValueError("Mirror Radio Browser indisponibili")


def clean(value, size):
    return " ".join(value.split())[:size] if isinstance(value, str) else ""


def web_url(value):
    value = clean(value, 2049)
    try:
        parsed = urlsplit(value)
        if (len(value) <= 2048 and parsed.scheme in {"http", "https"} and
                parsed.hostname and not parsed.username and not any(c.isspace() for c in value)):
            return value
    except ValueError:
        pass
    return ""


def normalize(row, country):
    try:
        uid = uuid.UUID(str(row.get("stationuuid")))
    except ValueError:
        return None
    name = clean(row.get("name"), 180)
    url = web_url(row.get("url"))
    if not name or not url or row.get("countrycode") != country:
        return None
    state = clean(row.get("state"), 100)
    subdivision = clean(row.get("iso_3166_2"), 12)
    region = REGION_CODES.get(subdivision, state) if country == "IT" else state
    if country == "IT":
        region = next((name for name in REGIONS if name.casefold() == region.casefold()), region)
    metadata = {k: row.get(k) for k in (
        "codec", "bitrate", "hls", "votes", "clickcount", "geo_lat", "geo_long",
        "lastcheckok", "lastchecktime_iso8601", "lastchangetime_iso8601",
    )}
    metadata.update(
        subdivision=subdivision, homepage=web_url(row.get("homepage")),
        favicon=web_url(row.get("favicon")),
        tags=labels(row.get("tags")), languages=labels(row.get("language")),
        languagecodes=labels(row.get("languagecodes")),
    )
    return uid, dict(name=name, country=country, region=region, url=url,
                     resolved_url=web_url(row.get("url_resolved")), metadata=metadata)


def labels(value):
    return list(dict.fromkeys(x.strip() for x in clean(value, 500).lower().split(",") if x.strip()))


def queue(country, region=""):
    key = country + ":" + region.casefold()
    return DirectoryArea.objects.get_or_create(
        pk=key, defaults=dict(country=country, region=region, due_at=timezone.now())
    )[0]


def run_one():
    now = timezone.now()
    with transaction.atomic():
        area = DirectoryArea.objects.select_for_update(skip_locked=True).filter(
            due_at__lte=now
        ).filter(Q(lease_until__isnull=True) | Q(lease_until__lt=now)).order_by("due_at").first()
        if not area:
            return False
        lease = now + timedelta(hours=1)
        area.lease_until = lease
        area.save(update_fields=["lease_until"])
    try:
        rows = fetch_area(area)
    except ValueError:
        failures = area.failures + 1
        DirectoryArea.objects.filter(pk=area.pk, lease_until=lease).update(
            lease_until=None, failures=failures,
            due_at=timezone.now() + timedelta(minutes=min(1440, 5 * 2 ** min(failures, 9))),
        )
        return True
    now = timezone.now()
    with transaction.atomic():
        if not DirectoryArea.objects.filter(pk=area.pk, lease_until=lease).update(
            refreshed_at=now, due_at=now + timedelta(days=1), lease_until=None, failures=0,
        ):
            return True
        DirectoryStation.objects.bulk_create(
            [DirectoryStation(stationuuid=uid, imported_at=now, **row)
             for uid, row in rows.items()],
            update_conflicts=True, unique_fields=["stationuuid"],
            update_fields=["name", "country", "region", "url", "resolved_url", "metadata", "imported_at"],
            batch_size=250,
        )
    return True


FILTERS = ("country", "region", "city", "genre", "language", "codec", *VOCAB, "bitrate_band")
BANDS = ((64, "low"), (127, "medium"), (191, "standard"), (255, "high"), (1000000, "very_high"))


def published():
    revision, rows = live_rows("web")
    for row in rows:
        stream = row["streams"][0]
        row.update(codec=stream["codec"], bitrate=stream["bitrate"], url=stream["url"])
    return [revision] if revision else [], rows


def values(row, key):
    if key == "bitrate_band":
        bitrate = row.get("bitrate")
        if bitrate:
            for limit, band in BANDS:
                if bitrate <= limit:
                    return [band]
        return []
    return split(row.get(key, ""))


def order(rows, sort):
    rows.sort(key=lambda row: row["id"])
    rows.sort(key=lambda row: row["name"].casefold(), reverse=sort == "name_desc")
    if sort == "popular":
        rows.sort(key=lambda row: (-row.get("votes", 0), -row.get("clickcount", 0)))
    elif sort in ("bitrate_desc", "bitrate_asc"):
        sign = -1 if sort == "bitrate_desc" else 1
        rows.sort(key=lambda row: (not row["bitrate"], sign * (row["bitrate"] or 0)))
    elif sort in ("country", "region", "city", "language", "genre", "decade"):
        keys = {"country": ("country", "region", "city"), "region": ("region", "city")}

        def attribute(row, key):
            options = values(row, key)
            if not options:
                return True, ""
            return False, min(options) if key == "decade" else options[0].casefold()

        rows.sort(key=lambda row: tuple(attribute(row, key) for key in keys.get(sort, (sort,))))


@require_GET
def stations(request):
    return search(request, False)


@require_GET
def facets(request):
    return search(request, True)


@require_GET
def discover(request):
    response = search(request, False, random_pick=True)
    response["Cache-Control"] = "no-store"
    return response


def search(request, facets_only, random_pick=False):
    options = {key: sorted({v.strip().casefold() for v in request.GET.getlist(key) if v.strip()})
               for key in FILTERS}
    countries = [code.upper() for code in options["country"]]
    if (any(len(value) > 100 for group in options.values() for value in group)
            or any(not re.fullmatch(r"[A-Z]{2}", code) for code in countries)):
        return HttpResponseBadRequest()
    for key, synonyms in (("language", LANGUAGES), ("genre", genres() if options["genre"] else {})):
        options[key] = sorted({synonyms.get(value, value).casefold() for value in options[key]})
    selected = {key: set(group) for key, group in options.items() if group}
    for key in ("q", "sort"):
        options[key] = request.GET.get(key, "").strip()
        if len(options[key]) > 100:
            return HttpResponseBadRequest()
    try:
        options["min"] = int(request.GET.get("bitrate_min", "0"))
        options["max"] = int(request.GET.get("bitrate_max", "1000000"))
        if not 0 <= options["min"] <= options["max"] <= 1000000:
            raise ValueError
        revision, rows = published()
        offset = 0
        if request.GET.get("cursor"):
            old_revision, old_options, offset = signing.loads(
                request.GET["cursor"], salt="web-directory", max_age=3600
            )
            if old_revision != revision or old_options != options or offset < 0:
                return JsonResponse({"status": "refresh"}, status=409)
    except (ValueError, signing.BadSignature):
        return HttpResponseBadRequest()
    status = "ready"
    if len(countries) == 1:
        area = queue(countries[0])
        if not area.refreshed_at:
            status = "unavailable" if area.failures else "pending"

    results = []
    facets = facets_only or request.GET.get("include_facets") == "1"
    counts = {key: Counter() for key in FILTERS}
    names = {key: {} for key in FILTERS}
    query = options["q"].casefold()
    for row in rows:
        if not options["min"] <= (row.get("bitrate") or 0) <= options["max"]:
            continue
        if query and not any(query in text.casefold() for text in [row["name"], *row.get("aliases", [])]):
            continue
        # A facet counts rows satisfying every other active filter.
        attributes = {key: {v.casefold(): v for v in values(row, key)}
                      for key in (FILTERS if facets else selected)}
        missed = {key for key, wanted in selected.items() if wanted.isdisjoint(attributes[key])}
        if not missed:
            results.append(row)
        if facets and len(missed) <= 1:
            for key in missed or FILTERS:
                counts[key].update(attributes[key].keys())
                names[key].update(attributes[key])

    if random_pick:
        current = request.GET.get("current", "")
        pool = [r for r in results if r["id"] != current] or results
        excluded = set(request.GET.getlist("exclude")[:5])
        pool = [r for r in pool if r["id"] not in excluded] or pool
        return JsonResponse({"station": random.choice(pool) if pool else None})
    display_revision = [int(digest[:13], 16) for digest in revision]
    response = dict(status=status, revision=display_revision, count=len(results))
    if facets:
        response["facets"] = {
            key: [dict(value=names[key][name], count=count) for name, count in sorted(counter.items())]
            for key, counter in counts.items()
        }
    if not facets_only:
        order(results, options["sort"])
        response["stations"] = results[offset:offset + PAGE_SIZE]
        next_offset = offset + PAGE_SIZE
        response["cursor"] = signing.dumps(
            [revision, options, next_offset], salt="web-directory"
        ) if next_offset < len(results) else None
    return JsonResponse(response)
