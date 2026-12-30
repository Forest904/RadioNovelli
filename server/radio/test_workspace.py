from datetime import timedelta
from io import BytesIO
import json
from unittest.mock import patch
from uuid import uuid4

from django.core.files.uploadedfile import SimpleUploadedFile
from django.test import TestCase, override_settings
from django.urls import reverse
from django.utils import timezone
from PIL import Image

from . import analysis_jobs, guidance, maintenance, test_live_catalog, workspace
from .catalog import live_rows, update_catalog
from .models import DirectoryStation, StaffWorkSession, Station, Stream, StreamAnalysis
from .stability import PROFILE


@override_settings(STREAM_STABILITY=True)
class WorkspaceTests(TestCase):
    @classmethod
    def setUpTestData(cls):
        test_live_catalog.LiveCatalogTests.setUpTestData.__func__(cls)
        cls.source.name = "Radio Milano"
        cls.source.metadata = dict(
            tags=["rock", "relax"],
            languagecodes=["it"],
            bitrate=128,
            codec="MP3",
            favicon="https://example.test/logo",
        )
        cls.source.save()

    def setUp(self):
        self.client.force_login(self.editor)

    def test_geo_and_proposals(self):
        geo = reverse("ops_geo")
        self.assertGreater(len(self.client.get(geo).json()["countries"]), 240)
        self.assertIn(["Agliè", "TO", "Piemonte"], self.client.get(geo, {"city": "Aglie"}).json()["exact"])
        self.assertGreater(len(guidance.places()), 7500)
        url = reverse("ops_panel", args=["sources", self.source.pk])
        response = self.client.get(url)
        self.assertEqual(response.headers["X-Frame-Options"], "SAMEORIGIN")
        self.assertNotContains(response, 'id="source-add"')
        self.assertEqual(response.context["form"].instance.language, "Italiano")
        proposals = {p["field"]: p for p in response.context["suggestions"]}
        self.assertEqual(proposals["city"]["value"], "Milano")
        self.assertFalse(proposals["activity"]["certain"])
        self.client.post(reverse("ops_dismiss"), {"key": proposals["city"]["key"]})
        self.assertNotIn("city", [p["field"] for p in self.client.get(url).context["suggestions"]])
        data = dict(
            name="Bozza",
            country="IT",
            region="Lombardia",
            language="Inglese",
            version=response.context["version"],
        )
        self.assertEqual(self.client.post(url, data).status_code, 302)
        self.source.refresh_from_db()
        self.assertEqual(self.source.station.language, "Inglese")
        self.assertEqual(self.client.post(url, data).status_code, 409)
        self.assertEqual(live_rows("web")[1], [])
        self.client.force_login(self.listener)
        self.assertEqual(self.client.get(url).status_code, 403)
        self.assertEqual(self.client.get(geo).status_code, 403)

    def test_remote_candidate_is_preview_only(self):
        url = reverse("ops_logo_preview", args=[self.source.pk])
        out = BytesIO()
        Image.new("RGB", (300, 300)).save(out, "JPEG")
        with patch("radio.workspace.open_stream", return_value=BytesIO(out.getvalue())) as call:
            response = self.client.post(url, {"url": "https://ignored.test"})
            call.assert_called_once_with(self.source.metadata["favicon"])
            self.assertEqual(response["Content-Type"], "image/png")
        with patch("radio.workspace.open_stream", return_value=BytesIO(b"invalid")):
            self.assertEqual(self.client.post(url).status_code, 422)
        self.source.refresh_from_db()
        self.assertIsNone(self.source.station_id)

    def test_batch_permissions_and_separation(self):
        url = reverse("ops_batch", args=["sources"])
        payload = {"selection": json.dumps([str(self.source.pk)])}
        self.assertEqual(self.client.post(url, dict(payload, action="edit")).status_code, 404)
        self.assertEqual(self.client.post(url, dict(payload, action="publish")).status_code, 404)
        for _ in range(2):
            self.client.post(url, dict(payload, action="test"))
        self.assertEqual(StreamAnalysis.objects.get().origin, "staff")
        page = self.client.post(url, dict(payload, action="review"), follow=True)
        self.assertEqual(page.context["step"]["key"], str(self.source.pk))
        self.assertEqual(StaffWorkSession.objects.get().kind, "sources")
        self.assertEqual(live_rows("web")[1], [])
        self.client.force_login(self.listener)
        self.assertEqual(self.client.post(url, dict(payload, action="review")).status_code, 403)

    def test_order_and_preferences(self):
        for i in range(26):
            DirectoryStation.objects.create(
                stationuuid=uuid4(),
                country="IT",
                name=f"Stazione {i:02}",
                url=f"https://example.test/{i}",
                imported_at=timezone.now(),
                metadata={"bitrate": i + 1, "codec": "AAC"},
            )
        self.client.post(
            reverse("ops_preferences", args=["sources"]), dict(mode="table", size=50, hidden=["codec"])
        )
        for kind in workspace.COLUMNS:
            if kind == "stations":
                Station.objects.create(name="Prima", kind="web")
            for column in workspace.COLUMNS[kind]:
                listing = self.client.get(reverse("ops_" + kind), {"order": "-" + column})
                self.assertEqual(listing.status_code, 200)
                if kind == "sources" and column == "bitrate":
                    self.assertEqual(len(listing.context["entries"]), 27)
                    self.assertEqual(listing.context["entries"][0]["pk"], self.source.pk)
                    self.assertEqual(listing.context["table"]["prefs"]["hidden"], ["codec"])

    def test_alerts_and_rollback(self):
        item = Station.objects.create(kind="web", name="Prova", country="IT", region="Lazio", city="Milano")
        stream = Stream.objects.create(station=item, url=self.source.url, bitrate=128)
        update_catalog([item])
        now = timezone.now()

        def add(rate):
            StreamAnalysis.objects.create(
                fingerprint=analysis_jobs.fingerprint(stream.url),
                profile=PROFILE,
                grade="good",
                started=now - timedelta(seconds=60),
                finished=now,
                deadline=now + timedelta(days=1),
                metrics={"bitrate": rate},
            )

        def flags():
            return {f["kind"] for f in guidance.checks(maintenance.published())[str(item.pk)]}

        add(192)
        self.assertEqual(flags(), {"place"})
        add(192)
        self.assertIn("rate", flags())
        add(160)
        self.assertNotIn("rate", flags())
        url = reverse("ops_panel", args=["stations", item.pk])
        version = self.client.get(url).context["version"]
        out = BytesIO()
        Image.new("RGB", (240, 240)).save(out, "PNG")
        data = dict(
            name="Modifica",
            country="IT",
            version=version,
            thumbnail=SimpleUploadedFile("test.png", out.getvalue()),
        )
        with patch("radio.workspace.update_catalog", side_effect=workspace.ValidationError("Limite")):
            self.assertContains(self.client.post(url, data), "Limite")
        item.refresh_from_db()
        self.assertEqual(item.name, "Prova")
        self.assertFalse(item.logo)

    def test_duplicates_and_unpublished_alternative(self):
        items = [Station.objects.create(name=name, kind="web") for name in ("Prima", "Seconda")]
        for item in items:
            Stream.objects.create(station=item, url=f"https://example.test/{item.pk}")
        update_catalog(items)
        alternate = Stream.objects.create(station=items[0], url="https://example.test/other", priority=2)
        now = timezone.now()
        StreamAnalysis.objects.create(
            fingerprint=analysis_jobs.fingerprint(alternate.url),
            profile=PROFILE,
            grade="excellent",
            started=now - timedelta(seconds=60),
            finished=now,
            deadline=now + timedelta(days=1),
        )
        rows = maintenance.published()
        for row in rows.values():
            row["logo"] = {"sha256": "identical"}
        first = str(items[0].pk)
        flags = guidance.checks(rows, self.editor)[first]
        self.assertEqual({f["kind"] for f in flags}, {"logo", "alternative"})
        key = next(f["key"] for f in flags if f["kind"] == "logo")
        self.client.post(reverse("ops_dismiss"), dict(key=key))
        self.assertEqual([f["kind"] for f in guidance.checks(rows, self.editor)[first]], ["alternative"])
        for row in rows.values():
            row["logo"] = {"sha256": "replacement"}
        self.assertIn("logo", [f["kind"] for f in guidance.checks(rows, self.editor)[first]])

    def test_table_selection_limits_quick_editor_and_jobs(self):
        stations = [Station.objects.create(name=name, kind="web") for name in ("Prima", "Seconda")]
        for item in stations:
            Stream.objects.create(station=item, url=f"https://example.test/{item.pk}")
        update_catalog(stations)
        path = reverse("ops_batch", args=["stations"])
        selection = json.dumps([str(stations[0].pk)])
        page = self.client.post(path, dict(action="edit", selection=selection), follow=True)
        self.assertEqual(page.context["page_obj"].paginator.count, 1)
        self.assertContains(page, "Prima")
        self.assertNotContains(page, "Seconda")
        response = self.client.post(path, dict(action="test", all="on"))
        self.assertEqual(response.status_code, 302)
        self.assertEqual(StreamAnalysis.objects.filter(origin="staff").count(), 2)
        for column in workspace.COLUMNS["stations"]:
            self.assertEqual(self.client.get(reverse("ops_stations"), dict(order=column)).status_code, 200)
