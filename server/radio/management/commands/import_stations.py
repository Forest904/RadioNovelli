import json
from pathlib import Path

from django.core.exceptions import ValidationError
from django.core.management.base import BaseCommand, CommandError
from django.db import transaction

from radio.catalog import catalog_lock, update_catalog
from radio.editorial import checked_genres
from radio.models import Station, Stream


class Command(BaseCommand):
    help = "Update the live catalogs from local JSON, keyed by stable UUID"

    def add_arguments(self, parser):
        parser.add_argument("file", type=Path)

    @transaction.atomic
    def handle(self, file, **options):
        catalog_lock()
        saved = []
        for entry in json.loads(file.read_text()):
            values = dict(entry)
            uid = values.pop("id")
            streams = values.pop("streams", [])
            if set(values) - {
                "kind",
                "name",
                "country",
                "region",
                "language",
                "genre",
                "website",
                "aliases",
                "frequencies_khz",
                "pi",
                "source",
                "rights",
            }:
                raise CommandError("Campo stazione sconosciuto")
            if "genre" in values:
                previous = Station.objects.filter(pk=uid).first()
                if values.get("kind", previous.kind if previous else None) == "web":
                    try:
                        values["genre"] = checked_genres(values["genre"],
                                                         previous.genre if previous and previous.kind == "web" else "")
                    except ValidationError as exc:
                        raise CommandError(exc.messages[0]) from exc
            station, _ = Station.objects.update_or_create(pk=uid, defaults=values)
            saved.append(station)
            station.full_clean()
            station.streams.all().delete()
            for stream in streams:
                if set(stream) - {"url", "priority", "codec", "bitrate"}:
                    raise CommandError("Campo stream sconosciuto")
                item = Stream(station=station, **stream)
                item.full_clean()
                item.save()
        update_catalog(saved)
