import hashlib
import json
import os
import re
import sqlite3
import subprocess
import time
from contextlib import closing
from datetime import timedelta
from functools import wraps
from urllib.error import URLError
from urllib.parse import urlencode
from urllib.request import urlopen

from django.conf import settings
from django.db import transaction
from django.db.models import F
from django.http import FileResponse, HttpResponse, JsonResponse
from django.shortcuts import get_object_or_404, render
from django.utils import timezone
from django.utils.http import parse_etags
from django.views.decorators.csrf import csrf_exempt, csrf_protect
from django.views.decorators.http import require_GET, require_POST

from .audd import recognize_clip
from .catalog import encode
from .models import Artifact, Device, Metric, Publication, Recording
from .music import audio_slot, fingerprint, match, validate_clip
from .observability import log
from .support import exchange


def limited(view):
    @wraps(view)
    def wrapped(request, *args, **kwargs):
        header = request.headers.get("Authorization", "")
        if header.startswith("Bearer "):
            digest = hashlib.sha256(header[7:].encode()).hexdigest()
        else:
            digest = (
                request.session.get("device")
                if view.__name__ in {"youtube", "search_page"}
                else None
            )
        with transaction.atomic():
            device = (
                Device.objects.select_for_update()
                .filter(pk=digest, enabled=True)
                .first()
            )
            if not device:
                return HttpResponse(status=401)
            window = int(time.time()) // 60
            scope = view.__name__
            if window != device.window:
                device.budgets = {}
                device.window = window
            if device.budgets.get(scope, 0) >= 24:
                return HttpResponse(status=429, headers={"Retry-After": "60"})
            device.budgets[scope] = device.budgets.get(scope, 0) + 1
            device.save(update_fields=["window", "budgets"])
        request.device = device
        return view(request, *args, **kwargs)

    return wrapped


@require_GET
def sync(request):
    if not request.GET.get("model") or not request.GET.get("app"):
        return HttpResponse(status=400)
    result = {"schema": 1, "catalogs": {}}
    for kind in ["fm", "web", "release"]:
        if request.GET.get("schema") != "1":
            continue
        pubs = Publication.objects.filter(kind=kind, active=True)
        if kind == "release":
            pubs = pubs.filter(model=request.GET["model"])
        ordered = pubs.order_by("-pk")
        if kind == "release":
            cohort = request.GET.get("cohort", "")
            number = int(cohort) if re.fullmatch("[0-9]{1,2}", cohort) else 100
            pub = next(
                (
                    item
                    for item in ordered.iterator()
                    if request.GET["app"] in item.compatible_apps
                    and item.version != request.GET["app"]
                    and (item.rollout_percent == 100 or number < item.rollout_percent)
                ),
                None,
            )
        else:
            pub = ordered.first()
        if not pub:
            continue
        from django.db.models.functions import Length

        size = (
            Artifact.objects.filter(pk=pub.artifact_id)
            .annotate(n=Length("content"))
            .values_list("n", flat=True)
            .get()
        )
        info = {
            "url": "/artifacts/" + pub.artifact_id,
            "sha256": pub.artifact_id,
            "size": size,
        }
        if kind == "release":
            result["release"] = dict(info, version=pub.version)
        else:
            result["catalogs"][kind] = info
    body = encode(result)
    tag = '"' + hashlib.sha256(body).hexdigest() + '"'
    headers = {"ETag": tag, "Cache-Control": "no-cache"}
    if tag in parse_etags(request.headers.get("If-None-Match", "")):
        return HttpResponse(status=304, headers=headers)
    return HttpResponse(body, content_type="application/json", headers=headers)


@require_GET
def download(request, digest):
    item = get_object_or_404(Artifact.objects.defer("content"), pk=digest)
    if item.file_size is not None:
        path = settings.STATE / "bundles" / digest
        if not path.is_file():
            return HttpResponse(status=503)
        headers = {"Cache-Control": "public, max-age=31536000, immutable"}
        if os.getenv("RADIO_ACCEL_BUNDLES") == "1":
            headers["X-Accel-Redirect"] = "/_radio_bundles/" + digest
            return HttpResponse(content_type=item.mime, headers=headers)
        return FileResponse(path.open("rb"), content_type=item.mime, headers=headers)
    return HttpResponse(
        bytes(item.content),
        content_type=item.mime,
        headers={"Cache-Control": "public, max-age=31536000, immutable"},
    )


@csrf_exempt
@require_POST
@limited
def recognize(request):
    if request.content_type != "audio/wav":
        return HttpResponse(status=415)
    body = request.read(716801)
    if len(body) > 716800:
        return HttpResponse(status=413)
    try:
        with audio_slot(settings.STATE):
            return analyze_clip(body)
    except BlockingIOError:
        log.info("audio_pool=saturated")
        return HttpResponse(status=429, headers={"Retry-After": "5"})


def analyze_clip(body):
    try:
        validate_clip(body)
        song = recognize_clip(body)
        if song:
            return JsonResponse(song)
        words = fingerprint(body)
        index = (settings.STATE / "music.sqlite3").as_uri() + "?mode=ro&immutable=1"
        with closing(sqlite3.connect(index, uri=True)) as db:
            song = match(
                db,
                words,
                lambda uid: (
                    Recording.objects.filter(pk=uid)
                    .values_list("metadata", flat=True)
                    .first()
                ),
            )
    except ValueError:
        return HttpResponse(status=400)
    except (OSError, sqlite3.Error, subprocess.SubprocessError):
        return HttpResponse(status=503, headers={"Retry-After": "30"})
    return JsonResponse(song) if song else HttpResponse(status=204)


def resolve(query):
    params = {
        "part": "id",
        "type": "video",
        "videoEmbeddable": "true",
        "order": "relevance",
        "maxResults": 1,
        "q": query,
        "key": os.environ["YOUTUBE_API_KEY"],
    }
    started = time.monotonic()
    try:
        with urlopen(
            "https://www.googleapis.com/youtube/v3/search?" + urlencode(params), timeout=4
        ) as response:
            items = json.load(response)["items"]
    finally:
        log.info("youtube_upstream duration_ms=%d", (time.monotonic() - started) * 1000)
    if items:
        video = items[0]["id"]["videoId"]
        if re.fullmatch(r"[a-zA-Z0-9_-]{11}", video):
            return "https://www.youtube.com/embed/" + video + "?autoplay=1"
    return None


@require_GET
@limited
def search_page(request):
    request.session["device"] = request.device.pk
    return render(request, "search.html")


@require_GET
def youtube_player_page(request):
    response = render(request, "youtube_player.html")
    response["Referrer-Policy"] = "strict-origin-when-cross-origin"
    return response


@csrf_exempt
@require_POST
@limited
def youtube(request):
    if not request.headers.get("Authorization", "").startswith("Bearer "):
        return csrf_protect(youtube_result)(request)
    return youtube_result(request)


def youtube_result(request):
    browser = request.content_type == "application/x-www-form-urlencoded"
    try:
        data = request.POST if browser else json.loads(request.read(4097))
        q = data.get("query")
        if not isinstance(q, str) or not 0 < len(q.strip()) <= 180:
            raise ValueError
    except (AttributeError, ValueError, UnicodeError):
        return HttpResponse(status=400)
    try:
        with transaction.atomic():
            budget, _ = Metric.objects.select_for_update().get_or_create(
                day=timezone.now().date(), name="youtube_attempts"
            )
            if budget.count >= int(
                os.getenv("RADIO_YOUTUBE_SEARCHES_PER_UTC_DAY", "100")
            ):
                log.info("youtube_budget=exhausted")
                if browser:
                    raise ValueError("Quota")
                return HttpResponse(status=429)
            budget.count += 1
            budget.save(update_fields=["count"])
        url = resolve(q.strip())
    except (KeyError, URLError, TimeoutError, ValueError):
        if browser:
            return render(
                request,
                "search.html",
                {"error": "Ricerca temporaneamente indisponibile."},
                status=503,
            )
        return HttpResponse(status=503)
    if browser:
        if url:
            response = render(request, "player.html", {"url": url})
            # YouTube embeds require the embedding site's HTTPS origin. Send
            # only the origin across sites; never disclose a query or session.
            response["Referrer-Policy"] = "strict-origin-when-cross-origin"
            return response
        return render(request, "search.html", {"error": "Nessun video disponibile."})
    return JsonResponse({"url": url}) if url else HttpResponse(status=204)


@csrf_exempt
@require_POST
@limited
def diagnostics(request):
    try:
        raw = request.read(4097)
        if len(raw) > 4096:
            return HttpResponse(status=413)
        data = json.loads(raw)
        if (
            not isinstance(data, dict)
            or not data
            or any(
                key
                not in {"crash", "error", "slow_ui", "update_failed", "catalog_failed"}
                or type(n) is not int
                or not 1 <= n <= 100
                for key, n in data.items()
            )
        ):
            raise ValueError
    except (ValueError, UnicodeError):
        return HttpResponse(status=400)
    today = timezone.localdate()
    with transaction.atomic():
        Metric.objects.filter(day__lte=today - timedelta(days=30)).delete()
        for key, n in sorted(data.items()):
            entry, _ = Metric.objects.get_or_create(day=today, name=key)
            Metric.objects.filter(pk=entry.pk).update(count=F("count") + n)
    return HttpResponse(status=204)


@csrf_exempt
@limited
def support_report(request):
    response = exchange(request)
    response["Cache-Control"] = "no-store"
    return response


@require_GET
def health_sync(request):
    # Reading the publication table also verifies migrations and DB connectivity.
    from django.db import DatabaseError

    try:
        latest = {
            kind: Publication.objects.filter(kind=kind, active=True)
            .order_by("-pk")
            .values_list("created_at", flat=True)
            .first()
            for kind in ("fm", "web")
        }
    except DatabaseError:
        return HttpResponse(status=503)
    return JsonResponse({"catalog_published_at": latest})


@require_GET
def health_music(request):
    try:
        path = settings.STATE / "music.sqlite3"
        with closing(
            sqlite3.connect(path.as_uri() + "?mode=ro&immutable=1", uri=True)
        ) as db:
            day = db.execute("SELECT max(day) FROM checkpoint").fetchone()[0]
        return JsonResponse(
            {"index_day": day, "bytes": path.stat().st_size}, status=200 if day else 503
        )
    except (OSError, sqlite3.Error):
        return HttpResponse(status=503)
