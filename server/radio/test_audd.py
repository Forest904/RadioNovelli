import hashlib
from pathlib import Path
import subprocess
import tempfile
from unittest.mock import patch

from django.conf import settings
from django.test import TestCase, override_settings

from .models import AudDAttempts, Device
from .tests import clip


@override_settings(AUDD_API_TOKEN="offline-token", AUDD_MAX_ATTEMPTS=2)
class AudDTests(TestCase):
    path = "/api/v1/music/recognize"

    def setUp(self):
        state = tempfile.TemporaryDirectory()
        self.addCleanup(state.cleanup)
        self.enterContext(override_settings(STATE=Path(state.name)))
        token = "offline-device"
        Device.objects.create(digest=hashlib.sha256(token.encode()).hexdigest())
        self.client.defaults["HTTP_AUTHORIZATION"] = f"Bearer {token}"
        self.body = clip()

    @patch("radio.audd.upload")
    @patch("radio.views.match", return_value={"title": "Locale", "artist": "Test"})
    def test_primary_fallback_and_budget(self, match, upload):
        (settings.STATE / "music.sqlite3").touch()
        upload.side_effect = [
            {"status": "success", "result": {
                "title": "Brano", "artist": "Artista", "album": "Disco",
                "release_date": "2022-10-12",
            }},
            {"status": "success", "result": None},
        ]
        self.assertEqual(self.client.post(self.path, b"x", "audio/wav").status_code, 400)
        upload.assert_not_called()
        result = self.client.post(self.path, self.body, "audio/wav")
        self.assertEqual(result.json(), {
            "title": "Brano", "artist": "Artista", "album": "Disco", "year": 2022,
            "action": {"type": "youtube_search", "query": "Artista"},
        })
        match.assert_not_called()
        result = self.client.post(self.path, self.body, "audio/wav")
        self.assertEqual(result.status_code, 200)
        self.assertEqual(result.json()["title"], "Locale")
        match.return_value = None
        self.assertEqual(self.client.post(self.path, self.body, "audio/wav").status_code, 204)
        self.assertEqual(upload.call_count, 2)
        self.assertEqual(AudDAttempts.objects.get(pk=1).attempted, 2)

    @patch("radio.audd.upload", return_value={"status": "success", "result": None})
    def test_no_match_without_local_index(self, upload):
        response = self.client.post(self.path, self.body, "audio/wav")
        self.assertEqual(response.status_code, 204)
        upload.assert_called_once_with(self.body, "offline-token")

    @patch("radio.audd.upload", side_effect=subprocess.TimeoutExpired("curl", 4))
    def test_timeout_without_local_index(self, upload):
        response = self.client.post(self.path, self.body, "audio/wav")
        self.assertEqual(response.status_code, 503)
        self.assertEqual(AudDAttempts.objects.get(pk=1).attempted, 1)
        upload.assert_called_once_with(self.body, "offline-token")

    @patch("radio.audd.subprocess.run")
    def test_upload_sends_clip_and_token_in_multipart_body(self, run):
        from .audd import upload

        run.return_value.stdout = b'{"status":"success","result":null}'
        self.assertIsNone(upload(self.body, "offline-token")["result"])
        args, kwargs = run.call_args
        self.assertNotIn("offline-token", " ".join(args[0]))
        self.assertIn("https://api.audd.io/", args[0])
        self.assertIn(b'name="api_token"\r\n\r\noffline-token', kwargs["input"])
        self.assertIn(b'name="file"; filename="clip.wav"', kwargs["input"])
        self.assertIn(self.body, kwargs["input"])
        self.assertEqual(kwargs["timeout"], 4)
