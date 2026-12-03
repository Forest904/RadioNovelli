import hashlib
import json
import tempfile
from pathlib import Path
from unittest.mock import patch

from django.core.exceptions import ValidationError
from django.test import TestCase, override_settings

from .catalog import activate, artifact, prepare, review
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

    def test_editorial_review_and_simulated_matching(self):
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
        first = prepare("fm")
        previous, changes = review("fm", first)
        self.assertTrue(any("Alias condiviso" in s for s in changes))
        activate("fm", first, "curator", previous)
        stations = json.loads(bytes(first.content))["stations"]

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
        two.delete()
        edited = prepare("fm")
        previous, changes = review("fm", edited)
        self.assertIn("Rimossa: Beta", changes)
        one.name = "New draft"
        one.save()
        activate("fm", edited, "curator", previous)
        with self.assertRaises(ValidationError):
            activate("fm", first, "curator", previous)
        restored = activate("fm", first, "curator")
        self.assertEqual(restored.artifact_id, first.pk)
        self.assertEqual(restored.author, "curator")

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

    def test_review_empty_catalog_via_admin(self):
        from django.contrib.auth import get_user_model
        from django_otp import DEVICE_ID_SESSION_KEY
        from django_otp.plugins.otp_totp.models import TOTPDevice

        user = get_user_model().objects.create_superuser(
            "curator", "user@example.test", "test"
        )
        self.client.force_login(user)
        otp = TOTPDevice.objects.create(user=user, name="test", confirmed=True)
        session = self.client.session
        session[DEVICE_ID_SESSION_KEY] = otp.persistent_id
        session.save()
        url = "/admin/radio/station/review/fm/"
        preview = self.client.get(url)
        self.assertEqual(preview.status_code, 200)
        token = preview.context_data["token"]
        self.assertEqual(
            self.client.post(url, {"review_token": token}).status_code, 302
        )
        self.assertEqual(Publication.objects.get().author, "curator")
        self.assertEqual(self.client.get("/admin/radio/station/").status_code, 200)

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

    def test_stale_preview_cannot_overwrite_a_concurrent_revision(self):
        a = Station.objects.create(kind="fm", name="R1")
        original = prepare("fm")
        first = activate("fm", original, "first")
        a.name = "R2"
        a.save()
        second = prepare("fm")
        activate("fm", second, "second", first.pk)
        with self.assertRaises(ValidationError):
            activate("fm", original, "first", first.pk)
        self.assertEqual(Publication.objects.latest("pk").artifact_id, second.pk)
