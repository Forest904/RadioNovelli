from pathlib import Path

from django.conf import settings
from django.core.management.base import BaseCommand

from radio.music import import_day
from radio.observability import measured_job


class Command(BaseCommand):
    help = "Import a local AcoustID daily JSONL.GZ batch and activate its index"

    def add_arguments(self, parser):
        parser.add_argument("directory", type=Path)
        parser.add_argument("day")

    @measured_job
    def handle(self, directory, day, **options):
        import_day(settings.STATE, directory, day)
