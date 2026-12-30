import io
import subprocess
import time
from datetime import timedelta
from unittest.mock import patch

from django.test import SimpleTestCase, TestCase, override_settings
from django.urls import reverse
from django.utils import timezone

from . import test_live_catalog
from .analysis_jobs import latest
from .management.commands.analyze_streams import claim, work
from .models import StreamAcknowledgment, StreamAnalysis
from .stability import Buffer, Simulation, classify
from .stream_measure import Telemetry, measure, open_stream


class SimulationTests(SimpleTestCase):
    def test_regular_and_bursty(self):
        for extra, grade in [(2, "excellent"), (0, "good")]:
            sim = Simulation()
            for i in range(3201):
                sim.advance(i / 50, 960 + (extra * 48000 if i == 0 else 0))
            self.assertEqual(sim.result()["grade"], grade, sim.result()["stress"])
            self.assertEqual(len(sim.chart), 257)
        for i in range(1, 4):
            sim.advance(64 + i * 7, 240000)
        self.assertEqual(sim.result()["grade"], "unstable")

    def test_adaptive_buffer(self):
        b = Buffer(44100)
        b.advance(8, 44100)
        self.assertFalse(b.playing)
        b.advance(9, 88200)
        self.assertTrue(b.playing)
        b.advance(13, 132300)
        self.assertFalse(b.playing)
        b.advance(14, 44100)
        self.assertTrue(b.playing)
        self.assertEqual(b.metrics()["buffering"], 2)
        b.advance(23)
        self.assertTrue(b.timeout)

    def test_live_reserve_and_recent_bitrate(self):
        sim, telemetry = Simulation(), Telemetry()
        sim.advance(0, 24000)
        self.assertEqual(telemetry.snapshot(sim, 0)["phase"], "loading")
        sim.advance(.1, 24000)
        self.assertIsNone(telemetry.snapshot(sim, 1600))
        sim.advance(1)
        row = telemetry.snapshot(sim, 16000)
        self.assertEqual((row["phase"], row["kbps"], row["reserve_ms"]), ("playing", 128, 100))
        sim.advance(2)
        row = telemetry.snapshot(sim, 16000)
        self.assertEqual((row["phase"], row["gaps"], row["reserve_ms"]), ("buffering", 1, 0))
        sim.advance(4)
        self.assertEqual(telemetry.snapshot(sim, 16000)["kbps"], 0)

    def test_strict(self):
        base = dict(start=1, timeout=False, minimum=1, gaps=0, buffering=0)
        for change in [dict(gaps=1), dict(minimum=.19), dict(timeout=True)]:
            self.assertEqual(classify(base, dict(base, **change)), "risk")
        self.assertEqual(classify(dict(base, gaps=1, buffering=3), base), "unstable")

    def test_local_destinations_blocked(self):
        for url in ["http://127.0.0.1", "http://[::1]", "file:///tmp/test", "http://10.1.1.1",
                    "http://[::ffff:127.0.0.1]", "http://[::1%25eth0]", "http://localhost:0",
                    "http://user@localhost", "http://localhost/\n"]:
            with self.assertRaises(ValueError):
                with open_stream(url):
                    self.fail("Unexpected connection")

    @patch("radio.stream_measure.http.client.HTTPConnection")
    def test_redirect_revalidates_destination(self, connection):
        response = connection.return_value.getresponse.return_value
        response.status = 302
        response.getheader.return_value = "http://127.0.0.1/private"
        with self.assertRaises(ValueError):
            with open_stream("http://8.8.8.8/radio"):
                self.fail("Redirect should be blocked")
        self.assertEqual(connection.call_count, 1)
        connection.return_value.close.assert_called_once()

    def test_decode_without_network(self):
        mp3 = subprocess.check_output(["ffmpeg", "-v", "error", "-f", "lavfi", "-i",
                                       "anullsrc=r=44100", "-t", "5", "-f", "mp3", "pipe:1"])

        class Stream(io.BytesIO):
            def read1(self, size):
                time.sleep(.12)
                return super().read1(4096)

        updates = []
        result = measure(Stream(mp3), 1, time.monotonic(), updates.append)
        self.assertEqual(updates[-1]["progress"], 1)
        self.assertEqual(updates[-1]["live"], result["live"])
        self.assertEqual(result["live"]["phase"], "playing")
        self.assertEqual(result["grade"], "excellent", result)


@override_settings(STREAM_STABILITY=True)
class AnalysisTests(TestCase):
    @classmethod
    def setUpTestData(cls):
        test_live_catalog.LiveCatalogTests.setUpTestData.__func__(cls)

    def setUp(self):
        self.client.force_login(self.editor)
        self.path = reverse("ops_source", args=[self.source.pk])
        self.endpoint = reverse("ops_stability", args=[self.source.pk])
        page = self.client.get(self.path)
        self.assertContains(page, 'name="accept_risk"')
        self.url = self.source.resolved_url
        self.selection = page.context["analyses"][self.url]["selection"]
        self.form = dict(action="add", heard=self.selection, observed=page.context["observed"], stream_url=self.url)

    def start(self, mode="auto"):
        return self.client.post(self.endpoint, dict(selection=self.selection, mode=mode)).json()

    def test_gate_and_stale_result(self):
        data = self.start()
        self.assertEqual(self.start("repeat"), data)
        self.assertEqual(StreamAnalysis.objects.count(), 1)
        self.form.update(analysis_revision=data["revision"])
        self.client.post(self.path, self.form)
        self.source.refresh_from_db()
        self.assertIsNone(self.source.station_id)
        self.form.update(accept_risk="yes")
        StreamAnalysis.objects.update(grade="risk")
        self.client.post(self.path, self.form)
        self.assertFalse(StreamAcknowledgment.objects.exists())
        self.form.update(analysis_revision=self.start()["revision"])
        self.client.post(self.path, self.form)
        self.assertEqual(StreamAcknowledgment.objects.get().grade, "risk")
        self.source.refresh_from_db()
        self.assertTrue(self.source.station_id)

    def test_no_listen_requires_green(self):
        for heard in ("", "wrong"):
            self.client.post(self.path, dict(self.form, heard=heard, accept_risk="yes", analysis_revision="0-missing"))
        self.source.refresh_from_db()
        self.assertIsNone(self.source.station_id)
        self.assertFalse(StreamAcknowledgment.objects.exists())

    def test_history_scope_age_and_details(self):
        path = reverse("ops_stream_history", args=["source", self.source.pk])
        params = dict(selection=self.selection)
        self.assertEqual(self.start()["origin"], "Apertura scheda")
        with patch("radio.management.commands.analyze_streams.run_measurement",
                   return_value={"grade": "good", "normal": {"gaps": 0}, "chart": [[1, 2]]}):
            work()
        job = latest(self.source, self.url)
        response = self.client.get(path, params)
        self.assertIn("no-store", response.headers["Cache-Control"])
        record, = response.json()["records"]
        self.assertEqual(record["id"], job.pk)
        self.assertNotIn("normal", record)
        params["detail"] = job.pk
        self.assertEqual(self.client.get(path, params).json(), {"normal": {"gaps": 0}})
        self.assertEqual(self.client.get(path, dict(params, selection="x")).status_code, 404)
        self.assertEqual(self.start()["origin"], "Apertura scheda")
        self.assertEqual(StreamAnalysis.objects.count(), 1)
        active = self.start("deep")
        self.assertEqual(active["origin"], "Staff")
        self.assertFalse(active["green"])
        self.assertEqual(active["report"]["last"]["label"], "Buona")
        StreamAnalysis.objects.filter(pk=job.pk).update(finished=timezone.now() - timedelta(days=31))
        self.assertEqual(self.client.get(path, params).status_code, 404)
        self.assertEqual(self.client.get(path, {"selection": self.selection}).json()["records"], [])
        self.client.force_login(self.listener)
        self.assertEqual(self.client.get(path, params).status_code, 403)

    def test_trend_excludes_inconclusive_and_different_profiles(self):
        from . import stream_history
        from .stability import PROFILE

        now = timezone.now()
        def add(grade, profile=PROFILE):
            return StreamAnalysis.objects.create(fingerprint=self.selection, profile=profile, grade=grade,
                started=now - timedelta(minutes=1), finished=now, deadline=now + timedelta(hours=24))

        def report():
            return stream_history.summaries([self.selection])[self.selection]

        for grade in ("excellent", "good", "risk", "unsupported", "unknown", "unstable"):
            add(grade)
        add("good", "previous")
        self.assertEqual(report()["trend"], "")
        add("risk")
        self.assertEqual(report()["trend"], "down")
        self.assertTrue(report()["recurring"])
        add("excellent")
        add("excellent")
        self.assertEqual(report()["trend"], "up")
        for _ in range(3):
            add("excellent")
        self.assertEqual(report()["trend"], "flat")
        self.assertFalse(report()["recurring"])
        StreamAnalysis.objects.update(deadline=now)
        self.assertEqual(report()["grade"], "expired")

    def test_only_fresh_better_alternative_is_suggested(self):
        from .analysis_jobs import enqueue

        other = enqueue(self.source, self.source.url, "repeat")
        StreamAnalysis.objects.filter(pk=other.pk).update(grade="good", started=timezone.now(), finished=timezone.now())
        self.assertEqual(self.start()["alternative"], other.fingerprint)
        StreamAnalysis.objects.filter(pk=other.pk).update(deadline=timezone.now())
        self.assertIsNone(self.start()["alternative"])

    def test_green_and_listing(self):
        self.form.pop("heard")
        self.start()
        with patch("radio.management.commands.analyze_streams.run_measurement",
                   return_value={"grade": "good"}):
            self.assertTrue(work())
        data = self.start()
        self.assertTrue(data["green"])
        listing = reverse("ops_sources")
        self.assertContains(self.client.get(listing, {"stability": "good"}), self.source.name)
        self.assertNotContains(self.client.get(listing, {"stability": "risk"}), self.source.name)
        self.client.post(self.path, dict(self.form, analysis_revision=data["revision"]))
        self.source.refresh_from_db()
        self.assertTrue(self.source.station_id)
        self.assertFalse(StreamAcknowledgment.objects.exists())
        self.assertFalse(self.source.reviewed_at)
        self.assertFalse(self.source.review)
        self.assertEqual(self.start("deep")["duration"], 300)

    def test_expired_and_unavailable(self):
        self.start()
        job = claim()
        self.assertIsNone(claim())
        StreamAnalysis.objects.filter(pk=job.pk).update(deadline=timezone.now() - timedelta(seconds=1))
        data = self.client.get(self.endpoint, {"selection": self.selection}).json()
        self.assertEqual(data["grade"], "unknown")
        self.client.post(self.path, dict(self.form, analysis_revision=data["revision"], accept_risk="yes"))
        self.assertTrue(StreamAcknowledgment.objects.exists())
        self.start()
        replacement = latest(self.source, self.url)
        self.assertNotEqual(replacement.pk, job.pk)
        self.assertEqual(claim().pk, replacement.pk)
        self.assertIsNone(claim())

    def test_denied_and_changed_url(self):
        self.assertEqual(self.client.post(self.endpoint, {"selection": "http://example.test"}).status_code, 409)
        self.client.force_login(self.listener)
        self.assertNotEqual(self.client.post(self.endpoint, {"selection": self.selection}).status_code, 200)
        self.assertFalse(StreamAnalysis.objects.exists())

    def test_missing_acknowledgment_and_url_switch(self):
        self.client.post(self.path, dict(self.form, analysis_revision="0-missing", accept_risk="yes"))
        self.assertEqual(StreamAcknowledgment.objects.get().grade, "missing")
        data = self.start()
        self.assertTrue(data["active"])
        self.assertIsNone(latest(self.source, self.source.url))
        self.client.post(self.path, dict(self.form, stream_url=self.source.url,
                                         analysis_revision=data["revision"], accept_risk="yes"))
        self.source.refresh_from_db()
        self.assertEqual(self.source.published_url, self.url)

    def test_expired_green_restarts(self):
        self.start()
        StreamAnalysis.objects.update(grade="excellent", deadline=timezone.now() - timedelta(seconds=1))
        self.assertContains(self.client.get(reverse("ops_sources"), {"stability": "expired"}), self.source.name)
        self.assertEqual(self.start()["grade"], "queued")
        self.assertEqual(StreamAnalysis.objects.count(), 2)

    def test_stale_live_values_are_hidden(self):
        self.start()
        job = claim()
        response = self.client.get(self.endpoint, {"selection": self.selection}).json()
        self.assertEqual(response["metrics"]["live"]["phase"], "connecting")
        job.metrics["sampled"] -= 10
        job.save(update_fields=["metrics"])
        response = self.client.get(self.endpoint, {"selection": self.selection}).json()
        self.assertEqual(response["metrics"], {})
        self.assertTrue(response["active"])

    def test_source_green_is_bound_to_session_stream_and_revision(self):
        self.start()
        StreamAnalysis.objects.update(grade="excellent", finished=timezone.now())
        data = self.start()
        form = dict(self.form, heard="", analysis_revision=data["revision"])
        self.client.post(self.path, dict(form, stream_url=self.source.url))
        self.source.refresh_from_db()
        self.assertIsNone(self.source.station_id)
        self.client.logout()
        self.client.force_login(self.editor)
        self.client.post(self.path, form)
        self.source.refresh_from_db()
        self.assertIsNone(self.source.station_id)
        form["observed"] = self.client.get(self.path).context["observed"]
        StreamAnalysis.objects.update(deadline=timezone.now() - timedelta(seconds=1))
        self.client.post(self.path, form)
        self.source.refresh_from_db()
        self.assertIsNone(self.source.station_id)
