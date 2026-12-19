import hashlib
import json
import tempfile
from pathlib import Path
from unittest.mock import patch

from django.core.exceptions import ValidationError
from django.test import TestCase, override_settings

from .catalog import artifact, live_rows, update_catalog
from .models import Device, Publication, Station


class Staging(TestCase):
    def test_youtube_player_shell_requires_no_session(self):
        response = self.client.get("/youtube/player/")
        self.assertEqual(response.status_code, 200)
        self.assertEqual(response["Referrer-Policy"], "strict-origin-when-cross-origin")
        self.assertFalse(response.cookies)
        self.assertContains(response, "window.radioYoutubePage")
        self.assertNotContains(response, "<iframe")
        self.assertEqual(self.client.post("/youtube/player/").status_code, 405)

    def test_release_fallback(self):
        args = {"schema": 1, "model": "R", "app": "1", "cohort": "4"}
        a = artifact(b"test", "application/json")
        for v in ("2", "3"):
            newer = Publication.objects.create(
                kind="release", artifact=a, model="R", version=v, compatible_apps=["1"]
            )

        def offer():
            return (
                self.client.get("/api/v1/sync", args)
                .json()
                .get("release", {})
                .get("version")
            )

        for pct, expected in [(0, "2"), (5, "3"), (100, "3")]:
            newer.rollout_percent = pct
            newer.save()
            self.assertEqual(offer(), expected)
        args["cohort"] = "9"
        newer.rollout_percent = 5
        newer.save()
        self.assertEqual(offer(), "2")
        newer.active = False
        newer.save()
        self.assertEqual(offer(), "2")
        args["app"] = "2"
        self.assertIsNone(offer())

    def test_catalog_update_preserves_simulated_matching(self):
        one = Station.objects.create(
            kind="fm",
            name="Alpha",
            aliases=[" A RADIO "],
            pi="1001",
            frequencies_khz=[87900],
            logo=b"logo",
        )
        two = Station.objects.create(
            kind="fm",
            name="Beta",
            aliases=["a radio"],
            pi="1002",
            frequencies_khz=[107600],
        )
        update_catalog([one, two])
        original, stations = live_rows("fm")

        def card(rds, pi=None, freq=None):
            found = [
                s
                for s in stations
                if rds.strip().casefold() in s["match_names"]
                and (not pi or pi == s["pi"])
                and (not freq or freq in s["frequencies_khz"])
            ]
            return found[0].get("logo") if len(found) == 1 else None

        self.assertIsNone(card("a radio"))
        self.assertIsNotNone(card("a radio", "1001", 87900))
        self.assertIsNone(card("a radio", "1002"))
        one.name = "Unsaved draft"
        one.save(update_fields=["name"])
        update_catalog(remove=[("fm", two.pk)])
        revision, rows = live_rows("fm")
        self.assertNotEqual(revision, original)
        self.assertEqual([row["name"] for row in rows], ["Alpha"])

    def test_budgets_and_independent_health(self):
        token = "dev"
        Device.objects.create(digest=hashlib.sha256(token.encode()).hexdigest())
        self.client.defaults["HTTP_AUTHORIZATION"] = "Bearer " + token
        with (
            patch.dict("os.environ", RADIO_YOUTUBE_SEARCHES_PER_UTC_DAY="1"),
            patch("radio.views.resolve", return_value=None) as upstream,
        ):
            for status in [204, 429]:
                self.assertEqual(
                    self.client.post(
                        "/api/v1/youtube/search", {"query": "demo"}, "application/json"
                    ).status_code,
                    status,
                )
            self.assertEqual(upstream.call_count, 1)
        for _ in range(24):
            self.client.post("/api/v1/diagnostics", {"error": 1}, "application/json")
        self.assertEqual(
            self.client.post(
                "/api/v1/diagnostics", {"error": 1}, "application/json"
            ).status_code,
            429,
        )
        self.assertEqual(
            self.client.post(
                "/api/v1/music/recognize", b"invalid", "audio/wav"
            ).status_code,
            400,
        )
        with tempfile.TemporaryDirectory() as tmp, override_settings(STATE=Path(tmp)):
            self.assertEqual(self.client.get("/health/music").status_code, 503)
            self.assertEqual(self.client.get("/health/sync").status_code, 200)

    def test_youtube_timeout(self):
        Device.objects.create(digest=hashlib.sha256(b"dev").hexdigest())
        with patch("radio.views.resolve", side_effect=TimeoutError):
            response = self.client.post(
                "/api/v1/youtube/search",
                {"query": "demo"},
                "application/json",
                HTTP_AUTHORIZATION="Bearer dev",
            )
        self.assertEqual(response.status_code, 503)

    @patch("radio.views.resolve", return_value="https://www.youtube.com/embed/abcdefghijk?autoplay=1")
    def test_browser_player_sends_only_origin_to_youtube(self, resolve):
        Device.objects.create(digest=hashlib.sha256(b"dev").hexdigest())
        response = self.client.post(
            "/api/v1/youtube/search",
            "query=demo",
            content_type="application/x-www-form-urlencoded",
            HTTP_AUTHORIZATION="Bearer dev",
        )
        self.assertEqual(response.status_code, 200)
        self.assertContains(response, "<iframe")
        self.assertEqual(response["Referrer-Policy"], "strict-origin-when-cross-origin")

    def test_invalid_fm_update_leaves_live_catalog_intact(self):
        station = Station.objects.create(kind="fm", name="R1")
        update_catalog([station])
        original = live_rows("fm")
        station.frequencies_khz = [85000]
        with self.assertRaises(ValidationError):
            update_catalog([station])
        self.assertEqual(live_rows("fm"), original)
