from datetime import timedelta
from unittest.mock import patch
import uuid

from django.test import TestCase
from django.utils import timezone

from .catalog import publish, update_catalog
from .directory import normalize, queue, run_one
from .models import DirectoryStation, Station, Stream


class DirectoryTests(TestCase):
    def make_station(self, name, candidate=False):
        station = Station.objects.create(
            kind="web", directory_only=candidate, name=name, country="IT",
            region="Lazio", city="Roma", genre="jazz,classic", language="Italiano",
            source="test", rights="test",
        )
        Stream.objects.create(
            station=station, url=f"https://example.net/{station.pk}", codec="MP3", bitrate=128,
            directory_approved_url=f"https://example.net/{station.pk}" if candidate else "",
        )
        return station

    def test_shared_catalog_and_facets(self):
        curated = self.make_station("Curata")
        approved = self.make_station("Jazz", candidate=True)
        update_catalog([curated])
        self.assertEqual(self.client.get("/api/v1/web/stations").json()["count"], 1)
        update_catalog([approved])
        response = self.client.get("/api/v1/web/stations", {
            "country": "IT", "region": "Lazio", "city": "Roma", "genre": "jazz",
            "language": "italiano", "codec": "mp3", "bitrate_min": "128", "q": "jaz",
            "include_facets": "1",
        }).json()
        self.assertEqual(response["status"], "pending")
        self.assertIsInstance(response["revision"][0], int)
        self.assertEqual([x["id"] for x in response["stations"]], [str(approved.pk)])
        self.assertEqual(response["facets"]["region"], [{"value": "Lazio", "count": 1}])
        offer = self.client.get("/api/v1/sync?model=Radio4G&app=connected-11&schema=1").json()
        snapshot = self.client.get(offer["catalogs"]["web"]["url"]).json()
        self.assertEqual({x["id"] for x in snapshot["stations"]}, {str(curated.pk), str(approved.pk)})
        self.assertNotIn("web-directory", offer["catalogs"])

    def test_import_preserves_review_on_update_and_failure(self):
        uid = uuid.uuid4()
        source = {
            "stationuuid": str(uid), "name": "\t Example Radio ",
            "url": "https://example.net/old", "countrycode": "IT", "iso_3166_2": "IT-62",
            "tags": "Jazz,JAZZ",
        }
        area = queue("IT")
        with patch("radio.directory.fetch_area", return_value=dict([normalize(source, "IT")])):
            self.assertTrue(run_one())
        DirectoryStation.objects.filter(pk=uid).update(
            review="fluid", reviewed_url=source["url"], reviewed_by="curator"
        )
        area.due_at = timezone.now() - timedelta(seconds=1)
        area.save(update_fields=["due_at"])
        source["url"] = "https://example.net/new"
        with patch("radio.directory.fetch_area", return_value=dict([normalize(source, "IT")])):
            self.assertTrue(run_one())
        candidate = DirectoryStation.objects.get(pk=uid)
        self.assertEqual(candidate.region, "Lazio")
        self.assertEqual(candidate.metadata["tags"], ["jazz"])
        self.assertEqual(candidate.reviewed_by, "curator")
        self.assertNotEqual(candidate.url, candidate.reviewed_url)
        area.due_at = timezone.now() - timedelta(seconds=1)
        area.save(update_fields=["due_at"])
        with patch("radio.directory.fetch_area", side_effect=ValueError):
            self.assertTrue(run_one())
        area.refresh_from_db()
        self.assertIsNotNone(area.refreshed_at)
        self.assertEqual(area.failures, 1)
        self.assertEqual(DirectoryStation.objects.count(), 1)

    def test_cursor_survives_page_and_rejects_changed_publication(self):
        for number in range(26):
            self.make_station(f"Station {number:02d}")
        publish("web")
        first = self.client.get("/api/v1/web/stations").json()
        self.assertEqual(len(first["stations"]), 25)
        next_page = self.client.get("/api/v1/web/stations", {"cursor": first["cursor"]})
        self.assertEqual(len(next_page.json()["stations"]), 1)
        update_catalog([self.make_station("New entry")])
        self.assertEqual(self.client.get("/api/v1/web/stations", {"cursor": first["cursor"]}).status_code, 409)
