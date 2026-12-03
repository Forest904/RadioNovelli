import json
import re
from datetime import timedelta

from django.db import transaction
from django.http import HttpResponse, JsonResponse
from django.utils import timezone

from .models import Device, SupportReport

MAX_BYTES = 48 * 1024
SOURCES = {"ui", "previous_ui", "browser_runtime", "bluetooth", "kernel"}
EVENT = re.compile(r"(?:BROWSER|YOUTUBE|UI|WEB|WIFI|CELL|CAM|MIC|BT|U27|KERNEL)(?:_[A-Z0-9]+)+")
FIELD = re.compile(r"[a-z][a-z0-9_]{0,30}")
ATOM = re.compile(r"-?[0-9]{1,14}(?:\.[0-9]{1,6})?")


@transaction.atomic
def request_report(device, operator):
    device = Device.objects.select_for_update().filter(pk=device.pk, enabled=True).first()
    if not device:
        return False
    now = timezone.now()
    SupportReport.objects.filter(expires_at__lte=now - timedelta(days=7)).delete()
    if SupportReport.objects.filter(device=device, expires_at__gt=now, received_at=None).exists():
        return False
    SupportReport.objects.create(device=device, operator=operator, expires_at=now + timedelta(minutes=15))
    return True


def valid_report(report):
    if not isinstance(report, dict) or set(report) != {"app", "sources"}:
        return False
    app, sources = report["app"], report["sources"]
    if (not isinstance(app, str) or not re.fullmatch(r"[a-zA-Z0-9_.-]{1,48}", app)
            or not isinstance(sources, dict) or set(sources) != SOURCES):
        return False
    for entries in sources.values():
        if not isinstance(entries, list) or len(entries) > 40:
            return False
        for entry in entries:
            if not isinstance(entry, str) or len(entry) > 200:
                return False
            event, *fields = entry.split(" ")
            if not EVENT.fullmatch(event) or len(fields) > 12:
                return False
            for field in fields:
                key, _, value = field.partition("=")
                if not FIELD.fullmatch(key) or not ATOM.fullmatch(value):
                    return False
    return True


def exchange(request):
    pending = SupportReport.objects.filter(device=request.device, expires_at__gt=timezone.now())
    if request.method == "GET":
        uid = pending.filter(received_at=None).values_list("pk", flat=True).first()
        return JsonResponse({"request": uid.hex}) if uid else HttpResponse(status=204)
    if request.method != "POST":
        return HttpResponse(status=405, headers={"Allow": "GET, POST"})
    if request.content_type != "application/json":
        return HttpResponse(status=415)
    raw = request.read(MAX_BYTES + 1)
    if len(raw) > MAX_BYTES:
        return HttpResponse(status=413)
    try:
        body = json.loads(raw)
        if not isinstance(body, dict) or set(body) != {"request", "report"}:
            raise ValueError
        uid = body["request"]
        if not isinstance(uid, str) or not re.fullmatch(r"[a-f0-9]{32}", uid) or not valid_report(body["report"]):
            raise ValueError
    except (ValueError, UnicodeError, RecursionError):
        return HttpResponse(status=400)
    with transaction.atomic():
        entry = pending.select_for_update().filter(pk=uid).first()
        if not entry:
            return HttpResponse(status=404)
        if entry.received_at is None:
            entry.report = body["report"]
            entry.received_at = timezone.now()
            entry.save(update_fields=["report", "received_at"])
        elif entry.report != body["report"]:
            return HttpResponse(status=409)
    return HttpResponse(status=204)
