import json
from pathlib import Path

from django.core.management.base import BaseCommand
from django.db import transaction

from radio.models import Recording
from radio.observability import measured_job


class Command(BaseCommand):
    help = "Load recording entities from an extracted MusicBrainz JSON lines dump"

    def add_arguments(self, parser):
        parser.add_argument("recordings", type=Path)

    @transaction.atomic
    @measured_job
    def handle(self, recordings, **options):
        batch = []
        with recordings.open(encoding="utf-8") as source:
            for line in source:
                entity = json.loads(line)
                credits = entity.get("artist-credit", [])
                if not credits or not entity.get("title"):
                    continue
                artist = "".join(c["name"] + c.get("joinphrase", "") for c in credits)
                fields = {
                    "title": entity["title"],
                    "artist": artist,
                    "primary_artist": credits[0]["artist"]["name"],
                }
                isrcs = entity.get("isrcs", [])
                if len(isrcs) == 1:
                    fields["isrc"] = isrcs[0]
                batch.append(Recording(id=entity["id"], metadata=fields))
                if len(batch) == 500:
                    self.flush(batch)
        if batch:
            self.flush(batch)

    def flush(self, batch):
        Recording.objects.bulk_create(
            batch,
            update_conflicts=True,
            unique_fields=["id"],
            update_fields=["metadata"],
        )
        batch.clear()
