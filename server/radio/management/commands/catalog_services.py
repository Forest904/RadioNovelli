from datetime import timedelta
import json
import os
from pathlib import Path
import subprocess
import sys
import time

from django.conf import settings
from django.core.management.base import BaseCommand
from django.db import close_old_connections, transaction
from django.db.models import Q
from django.utils import timezone

from radio.models import LiveMetadata
from radio.scans import cleanup


def service_title():
    now = timezone.now()
    with transaction.atomic():
        config = LiveMetadata.objects.select_for_update(skip_locked=True).filter(
            Q(checked=None) | Q(checked__lt=now - timedelta(seconds=20)),
            requested__gt=now - timedelta(seconds=35)).order_by("-requested").first()
        if not config:
            return False
        config.checked = now
        config.save(update_fields=["checked"])
    try:
        result = subprocess.run([sys.executable, "-m", "radio.title_reader"],
                                cwd=Path(__file__).resolve().parents[3], timeout=6,
                                env={"PATH": os.environ["PATH"]}, capture_output=True, text=True,
                                input=json.dumps([config.url, config.format, config.artist_path, config.title_path]))
        title = result.stdout.strip()
        if result.returncode == 0 and title:
            LiveMetadata.objects.filter(pk=config.pk, checked=now).update(title=title, received=timezone.now())
    except (OSError, subprocess.TimeoutExpired):
        pass
    return True


class Command(BaseCommand):
    help = "Scadenze editoriali e cache dei metadati in diretta"

    def add_arguments(self, parser):
        parser.add_argument("--watch", action="store_true")

    def handle(self, *args, **options):
        next_cleanup = 0
        next_expiry = 0
        while True:
            close_old_connections()
            if time.monotonic() >= next_cleanup:
                now = timezone.now()
                cleanup(now)
                next_cleanup = time.monotonic() + 86400
            if time.monotonic() >= next_expiry:
                LiveMetadata.objects.filter(received__lt=timezone.now() - timedelta(seconds=60)).update(
                    title="", received=None)
                next_expiry = time.monotonic() + 10
            busy = settings.LIVE_METADATA and service_title()
            if not options["watch"]:
                return
            time.sleep(.1 if busy else 1 if settings.LIVE_METADATA else 3600)
