from importlib import import_module
from types import SimpleNamespace
from unittest.mock import patch

from django.apps import apps
from django.core.exceptions import ValidationError
from django.db import connection, transaction
from django.test import TestCase
from django.urls import reverse

from .catalog import live_rows, update_catalog
from .editorial_v1 import normalize
from .models import Artifact, Station, Stream
from . import test_live_catalog

retirement = import_module("radio.migrations.0023_retire_web_stations")
metadata = import_module("radio.migrations.0025_normalize_web")


class ExploreTests(TestCase):
    @classmethod
    def setUpTestData(cls):
        test_live_catalog.LiveCatalogTests.setUpTestData.__func__(cls)

    def station(self, name, rate=128, **kwargs):
        station = Station.objects.create(name=name, kind="web", **kwargs)
        Stream.objects.create(station=station, url=f"https://example.test/{station.pk}", bitrate=rate)
        return station

    def search(self, **params):
        return self.client.get("/api/v1/web/stations", params).json()

    def test_retirement_keeps_drafts_streams_and_fm(self):
        editor = SimpleNamespace(connection=connection)
        retired = [self.station("Updated", pk=key) for key in retirement.RETIRED]
        kept = [self.station(str(i), genre="per decennio,80s,anni 80,pop music", language="it")
                for i in range(62)]
        fm = Station.objects.create(kind="fm", name="FM", frequencies_khz=[90500])
        update_catalog([*retired, *kept, fm])
        old_fm = live_rows("fm")
        original, rows = live_rows("web")
        self.assertEqual(len(rows), 76)
        Station.objects.filter(pk=kept[0].pk).update(name="Draft", language="en")
        self.source.station = retired[0]
        self.source.save()
        with patch("radio.migrations._web_snapshot.validate_assets", side_effect=ValidationError("limit")):
            with self.assertRaises(ValidationError), transaction.atomic():
                retirement.retire(apps, editor)
        self.assertEqual(live_rows("web")[0], original)
        retirement.retire(apps, editor)
        revision = live_rows("web")[0]
        retirement.retire(apps, editor)
        self.assertEqual(live_rows("web")[0], revision)
        metadata.normalize_web(apps, editor)
        result = {r["id"]: r for r in live_rows("web")[1]}
        self.assertEqual(set(result), {str(s.pk) for s in kept})
        for row in rows:
            if row["id"] in result:
                self.assertEqual(row["streams"], result[row["id"]]["streams"])
        first = result[str(kept[0].pk)]
        self.assertEqual((first["name"], first["language"], first["genre"], first["decade"]),
                         ("0", "Italiano", "Pop", ["1980"]))
        kept[0].refresh_from_db()
        self.assertEqual(kept[0].language, "en")
        self.assertTrue(Artifact.objects.filter(pk=original).exists())
        self.assertEqual(live_rows("fm"), old_fm)
        self.assertEqual(Station.objects.filter(kind="web").count(), 76)
        self.source.refresh_from_db()
        self.assertEqual(str(self.source.station_id), str(retired[0].pk))

    def test_normalization_and_alias_search(self):
        row = dict(name="Music Star Vasco", genre="per artista,vasco rossi,rock,electronic,elettronica",
                   language="it,italian,english")
        clean = normalize(row)
        self.assertEqual(clean, normalize(clean))
        self.assertEqual(clean["language"], "Italiano,Inglese")
        self.assertEqual(clean["genre"], "rock,Elettronica")
        station = self.station(**row)
        update_catalog([station])
        self.assertEqual(self.search(q="ROSSI")["count"], 1)
        self.assertEqual(self.search(genre="vasco rossi")["count"], 0)

    def test_disjunctive_facets_and_sort(self):
        a = self.station("Alpha", 64, region="Lazio", mood=["calm"], decade=["1990", "1980"])
        b = self.station("Bravo", 256, region="Abruzzo", mood=["calm"], decade=["1970"])
        c = self.station("Charlie", None, mood=["happy"], decade=["1980"])
        self.source.station = b
        self.source.metadata = {"votes": 3}
        self.source.save()
        update_catalog([a, b, c])
        data = self.search(mood="calm", decade=["1980", "1970"], include_facets=1)
        self.assertEqual(data["count"], 2)
        self.assertEqual(data["facets"]["mood"], [{"value": "calm", "count": 2}, {"value": "happy", "count": 1}])
        self.assertEqual(self.search(bitrate_band=["very_high", "low"])["count"], 2)
        self.assertEqual(self.search(bitrate_band="standard")["count"], 0)
        for key, expected in {"popular": "BAC", "name": "ABC", "name_desc": "CBA", "country": "BAC",
                              "region": "BAC", "city": "ABC", "language": "ABC", "genre": "ABC",
                              "decade": "BAC", "bitrate_desc": "BAC", "bitrate_asc": "ABC"}.items():
            self.assertEqual("".join(row["name"][0] for row in self.search(sort=key)["stations"]), expected, key)

    def test_staff_fields_and_missing_filter(self):
        self.client.force_login(self.editor)
        path = reverse("ops_station_add")
        form = dict(kind="web", name="Prova", country="IT", region="Lazio", language="Italiano",
                    source="Test", rights="Test", genre="Pop", coverage="regional", mood=["happy", "calm"],
                    program_type=["music"], activity=["study"], decade=["1980", "1990"])
        form.update({"streams-TOTAL_FORMS": 1, "streams-INITIAL_FORMS": 0,
                     "streams-0-url": "https://example.test/live", "streams-0-priority": 0})
        invalid = self.client.post(path, dict(form, activity=["invalid"]))
        self.assertIn("activity", invalid.context["form"].errors)
        response = self.client.post(path, form)
        self.assertEqual(response.status_code, 302)
        edit = self.client.get(response.url)
        self.assertContains(edit, "Contenuti")
        for field in ("aliases", "source", "rights", "pi", "frequencies_khz", "coverage"):
            self.assertNotContains(edit, f'name="{field}"')
        self.assertNotContains(self.client.get("/"), 'data-filter="coverage"')
        self.assertFalse(Station.objects.get(name="Prova").coverage)
        self.assertEqual(self.search(region="Lazio", activity="study", program_type="music")["count"], 1)
        self.station("Incomplete")
        listing = self.client.get(reverse("ops_stations"), {"completion": "missing"})
        self.assertContains(listing, "Incomplete")
        self.assertContains(listing, "Prova")  # Logo mancante
        Station.objects.filter(name="Prova").update(logo=b"logo")
        self.assertNotContains(self.client.get(reverse("ops_stations"), {"completion": "missing"}), "Prova")

    def test_source_seed_preserves_metadata_and_manual_edits(self):
        from .operations import source_station

        self.source.metadata = {"tags": ["per artista", "vasco rossi", "anni 90", "sport", "rock"],
                                "languages": ["italian"]}
        self.source.save()
        station = source_station(self.source)
        self.assertEqual(station.program_type, ["sport"])
        self.assertEqual(station.decade, ["1990"])
        self.assertEqual(station.language, "Italiano")
        self.assertEqual(station.genre, "Rock")
        station.mood = ["happy", "happy"]
        with self.assertRaises(ValidationError):
            station.clean()
        station.mood = []
        station.program_type = ["theme"]
        station.save()
        self.source.refresh_from_db()
        self.assertEqual(source_station(self.source).program_type, ["theme"])
        self.assertIn("per artista", self.source.metadata["tags"])

    def test_genre_vocabulary_migration(self):
        from .models import Genre

        migration = import_module("radio.migrations.0031_genre_families")
        self.assertGreaterEqual(Genre.objects.count(), 80)
        self.assertEqual(Genre.objects.get(name="Deep House").family, "Dance e House")
        rock = Genre.objects.get(name="Rock")
        rock.synonyms = ["Rock personale"]
        rock.save()
        station = self.station("Test", genre="synthpop,Synth Pop,Esterno")
        update_catalog([station])
        Station.objects.filter(pk=station.pk).update(name="Bozza")
        migration.extend(apps, SimpleNamespace(connection=connection))
        station.refresh_from_db()
        self.assertEqual(station.genre, "Synth Pop,Esterno")
        self.assertEqual(live_rows("web")[1][0]["name"], "Test")
        self.assertEqual(self.search(genre="synthpop")["count"], 1)
        rock.refresh_from_db()
        self.assertIn("Rock personale", rock.synonyms)

    def test_genre_validation_and_legacy(self):
        from .operation_forms import StationForm

        item = self.station("Test", genre="Esterno")
        for value, expected in [("Esterno,rock", "Esterno,Rock"), ("synthpop,Synth Pop", "Synth Pop"), ("", "")]:
            form = StationForm(dict(kind="web", genre=value), instance=Station.objects.get(pk=item.pk))
            self.assertNotIn("genre", form.errors)
            self.assertEqual(form.cleaned_data["genre"], expected)
        for value in ("Nuovo", "Rock,Esterno 2"):
            form = StationForm(dict(kind="web", genre=value), instance=item)
            self.assertIn("genre", form.errors)
        fm = StationForm(dict(kind="fm", genre="Libero"))
        self.assertNotIn("genre", fm.errors)

    def test_unknown_source_tags_and_explicit_clear(self):
        from .operations import source_station

        self.source.metadata = {"tags": ["synthpop", "sconosciuto", "news"]}
        self.source.save()
        item = source_station(self.source)
        self.assertEqual(item.genre, "Synth Pop")
        self.assertEqual(item.program_type, ["news"])
        item.genre = ""
        item.save()
        Stream.objects.create(station=item, url="https://example.test/stream")
        update_catalog([item])
        self.assertEqual(live_rows("web")[1][0]["genre"], "")
        self.assertIn("sconosciuto", self.source.metadata["tags"])

    def test_withdrawal_migration_excludes_republished_stations_and_drafts(self):
        migration = import_module("radio.migrations.0032_station_withdrawn")
        first, second = sorted(retirement.RETIRED)[:2]
        online = self.station("Online", pk=first)
        retired = self.station("Ritirata", pk=second)
        draft = self.station("Bozza")
        update_catalog([online])
        revision = live_rows("web")[0]
        migration.existing_withdrawals(apps, SimpleNamespace(connection=connection))
        self.assertEqual(list(Station.objects.filter(withdrawn=True).values_list("name", flat=True)), [retired.name])
        self.assertEqual(live_rows("web")[0], revision)
        self.client.force_login(self.editor)
        self.assertContains(self.client.get(reverse("ops_stations"), {"state": "draft"}), draft.name)
