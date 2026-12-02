import uuid

from django.core.management.base import BaseCommand, CommandError

from radio.directory_probe import inspect
from radio.models import DirectoryStation


class Command(BaseCommand):
    help = "Check reachability and a short sample of the audio for one Radio Browser station"

    def add_arguments(self, parser):
        parser.add_argument("stationuuid", type=uuid.UUID)

    def handle(self, *args, **options):
        try:
            candidate = DirectoryStation.objects.get(pk=options["stationuuid"])
        except DirectoryStation.DoesNotExist as exc:
            raise CommandError("Stazione Radio Browser assente") from exc
        inspect(candidate)
        candidate.refresh_from_db()
        self.stdout.write(str(candidate.probe))
