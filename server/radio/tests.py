import hashlib
import io
import json
import random
import sqlite3
import struct
import tempfile
import wave
from pathlib import Path
from unittest.mock import patch

from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey
from django.core.management import call_command
from django.core.management.base import CommandError
from django.test import TestCase, override_settings

from .catalog import artifact, publish
from .models import Device, Metric, Publication, Station, UpdateEvent
from .music import SCHEMA, extract, ingest, match


def clip(seed=8):
    randomizer = random.Random(seed)
    samples = bytearray()
    import math

    for _ in range(48):
        pitch = randomizer.randint(120, 1800)
        samples.extend(
            struct.pack(
                "<4000h",
                *(
                    int(12000 * math.sin(i * pitch * math.tau / 16000))
                    for i in range(4000)
                ),
            )
        )
    buffer = io.BytesIO()
    with wave.open(buffer, "wb") as out:
        out.setparams((1, 2, 16000, 0, "NONE", ""))
        out.writeframes(samples)
    return buffer.getvalue()


class Services(TestCase):
    def setUp(self):
        Device.objects.create(digest=hashlib.sha256(b"device").hexdigest())
        self.client.defaults["HTTP_AUTHORIZATION"] = "Bearer device"

    def test_update_event_retry_and_legacy_status(self):
        path = "/api/v1/device/status"
        status = {"model": "Radio4G", "app": "v1", "cohort": 91, "downloaded": "v2"}
        self.assertEqual(self.client.post(path, status, content_type="application/json").status_code, 204)
        event = {"attempt": "ab" * 16, "from": "v1", "to": "v2", "at": 1797720000}
        for phase in ("downloaded", "install_started", "running", "running"):
            status["update_event"] = dict(event, phase=phase)
            if phase == "running":
                status["app"] = "v2"
            self.assertEqual(self.client.post(path, status, content_type="application/json").status_code, 204)
        self.assertEqual(UpdateEvent.objects.count(), 3)
        self.assertEqual(Device.objects.get().running_version, "v2")

    def test_snapshot(self):
        station = Station.objects.create(
            kind="fm", name=" RADIO  UNO ", aliases=["Radio Uno"]
        )
        publish("fm")
        params = {"model": "pilot", "app": "v1", "schema": "1"}
        response = self.client.get("/api/v1/sync", params)
        location = response.json()["catalogs"]["fm"]["url"]
        self.assertEqual(
            self.client.get(location).json()["stations"][0]["match_names"],
            ["radio uno"],
        )
        station.name = "changed draft"
        station.save()
        self.assertEqual(
            self.client.get(
                "/api/v1/sync", params, HTTP_IF_NONE_MATCH=response["ETag"]
            ).status_code,
            304,
        )

    def test_audio_provider_no_match_without_local_index(self):
        with (
            tempfile.TemporaryDirectory() as folder,
            override_settings(STATE=Path(folder)),
            patch("radio.views.recognize_clip", return_value=(None, True)),
            patch("radio.views.fingerprint") as fingerprint,
        ):
            response = self.client.post("/api/v1/music/recognize", clip(), "audio/wav")
        self.assertEqual((response.status_code, response.content), (204, b""))
        fingerprint.assert_not_called()

    def test_audio(self):
        path = "/api/v1/music/recognize"
        with (
            tempfile.TemporaryDirectory() as folder,
            override_settings(STATE=Path(folder)),
        ):
            self.assertEqual(self.client.post(path, b"x", "audio/wav").status_code, 400)
            self.assertEqual(
                self.client.post(path, b"x", "audio/mpeg").status_code, 415
            )
            self.assertEqual(
                self.client.post(path, bytes(716801), "audio/wav").status_code, 413
            )
            body = clip()
            words = extract(body)
            self.assertGreater(len(set(words)), 8)
            self.assertEqual(self.client.post(path, body, "audio/wav").status_code, 503)
            db = sqlite3.connect(Path(folder) / "music.sqlite3")
            db.executescript(SCHEMA)
            ingest(
                db, "fingerprint", {"id": 3, "fingerprint": [0] * 23 + words + [0] * 10}
            )
            ingest(db, "meta", {"id": 6, "track": "Test", "artist": "Artista"})
            ingest(db, "track_fingerprint", {"track_id": 4, "fingerprint_id": 3})
            ingest(db, "track_meta", {"track_id": 4, "meta_id": 6})
            db.commit()
            song = self.client.post(path, body, "audio/wav").json()
            self.assertEqual(
                song["action"], {"type": "youtube_search", "query": "Artista"}
            )
            negative = self.client.post(path, clip(91), "audio/wav")
            self.assertEqual((negative.status_code, negative.content), (204, b""))
            ingest(db, "track_fingerprint", {"track_id": 5, "fingerprint_id": 3})
            self.assertIsNone(match(db, words))
            db.close()

    @patch(
        "radio.views.resolve",
        return_value="https://www.youtube.com/embed/abcdefghijk?autoplay=1",
    )
    def test_youtube(self, resolve):
        response = self.client.post(
            "/api/v1/youtube/search", {"query": "Artista"}, "application/json"
        )
        self.assertIn("/embed/", response.json()["url"])
        resolve.assert_called_once_with("Artista")

    def test_metrics(self):
        self.assertEqual(
            self.client.post(
                "/api/v1/diagnostics", {"title": "private"}, "application/json"
            ).status_code,
            400,
        )
        self.assertEqual(
            self.client.post(
                "/api/v1/diagnostics", {"crash": 2}, "application/json"
            ).status_code,
            204,
        )
        self.assertEqual(Metric.objects.get().count, 2)
        self.assertEqual(
            self.client.post(
                "/api/v1/diagnostics", {}, "application/json", HTTP_AUTHORIZATION=""
            ).status_code,
            401,
        )

    def test_signed_companion_runtime(self):
        key = Ed25519PrivateKey.generate()
        bundle = b"app"
        runtime = b"wayland-runtime"

        def reference(content):
            digest = hashlib.sha256(content).hexdigest()
            return {"size": len(content), "sha256": digest, "url": "/artifacts/" + digest}

        meta = {
            "schema": 1, "kind": "app", "model": "Radio4G", "version": "connected-15",
            "notes": "Wayland", "from_versions": ["openssl-pthread-2"],
            "bundle": reference(bundle), "youtube_runtime": reference(runtime),
        }
        with tempfile.TemporaryDirectory() as tmp, patch.dict(
            "os.environ", RADIO_RELEASE_PUBLIC_KEY=key.public_key().public_bytes_raw().hex(),
        ):
            app, manifest, signature, companion = (
                Path(tmp) / name for name in ("app", "manifest", "signature", "runtime")
            )
            app.write_bytes(bundle)
            manifest.write_bytes(json.dumps(meta).encode())
            signature.write_bytes(key.sign(manifest.read_bytes()))
            with self.assertRaises(CommandError):
                call_command("publish_release", app, manifest, signature)
            companion.write_bytes(b"damaged")
            with self.assertRaises(CommandError):
                call_command("publish_release", app, manifest, signature, youtube_runtime=companion)
            self.assertFalse(Publication.objects.filter(version="connected-15").exists())
            companion.write_bytes(runtime)
            for _ in range(2):
                call_command("publish_release", app, manifest, signature, youtube_runtime=companion)
            publication = Publication.objects.get(version="connected-15")
            self.assertEqual(publication.rollout_percent, 0)
            response = self.client.get(meta["youtube_runtime"]["url"])
            self.assertEqual(b"".join(response.streaming_content), runtime)
            call_command("verify_release", manifest, signature)

    def test_signed_release_compatibility_rollout_and_tamper(self):
        key = Ed25519PrivateKey.generate()
        bundle = b"app-only-test"
        digest = hashlib.sha256(bundle).hexdigest()
        meta = {
            "schema": 1,
            "kind": "app",
            "model": "pilot",
            "version": "2",
            "from_versions": ["1"],
            "notes": "test",
            "bundle": {
                "url": "/artifacts/" + digest,
                "size": len(bundle),
                "sha256": digest,
            },
        }
        with (
            tempfile.TemporaryDirectory() as tmp,
            patch.dict(
                "os.environ",
                RADIO_RELEASE_PUBLIC_KEY=key.public_key().public_bytes_raw().hex(),
            ),
        ):
            files = [Path(tmp) / name for name in ("bundle", "manifest", "sig")]
            for path, content in zip(
                files,
                [
                    bundle,
                    json.dumps(meta).encode(),
                    key.sign(json.dumps(meta).encode()),
                ],
            ):
                path.write_bytes(content)
            call_command("publish_release", *files)
            call_command("publish_release", *files)
            conflict = dict(meta, notes="replaced")
            files[1].write_bytes(json.dumps(conflict).encode())
            files[2].write_bytes(key.sign(files[1].read_bytes()))
            with self.assertRaises(CommandError):
                call_command("publish_release", *files)
            files[1].write_bytes(json.dumps(meta).encode())
            files[2].write_bytes(key.sign(files[1].read_bytes()))
            files[0].write_bytes(b"wrong")
            with self.assertRaises(CommandError):
                call_command("publish_release", *files)
        publication = Publication.objects.get()
        publication.rollout_percent = 10
        publication.save()
        args = {"schema": "1", "app": "1", "model": "pilot", "cohort": "9"}
        self.assertEqual(
            self.client.get("/api/v1/sync", args).json()["release"]["version"], "2"
        )
        for change in [{"app": "3"}, {"model": "different"}, {"cohort": "10"}]:
            self.assertNotIn(
                "release", self.client.get("/api/v1/sync", args | change).json()
            )

    def test_release_exclusive_pilot_cohort(self):
        release = Publication.objects.create(
            kind="release", model="Radio4G", version="pilot",
            compatible_apps=["installed"], artifact=artifact(b"pilot", "application/json"),
            rollout_percent=100, pilot_cohort=91,
        )
        args = {"schema": "1", "app": "installed", "model": "Radio4G"}
        for cohort in (0, 90, 92, 99):
            self.assertNotIn("release", self.client.get("/api/v1/sync", args | {"cohort": cohort}).json())
        self.assertNotIn("release", self.client.get("/api/v1/sync", args).json())
        self.assertEqual(self.client.get("/api/v1/sync", args | {"cohort": 91}).json()["release"]["version"], "pilot")
        release.rollout_percent = 0
        release.save(update_fields=["rollout_percent"])
        self.assertNotIn("release", self.client.get("/api/v1/sync", args | {"cohort": 91}).json())

    def test_increment_retry_and_failure_preserve_snapshot(self):
        import gzip
        import json

        from .music import TABLES, import_day

        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            for table in TABLES:
                with gzip.open(
                    folder / f"2026-01-01-{table}-update.jsonl.gz", "wt"
                ) as f:
                    if table == "meta":
                        f.write(
                            json.dumps({"id": 1, "artist": "A", "track": "T"}) + "\n"
                        )
            import_day(folder, folder, "2026-01-01")
            import_day(folder, folder, "2026-01-01")
            with self.assertRaises(FileNotFoundError):
                import_day(folder, folder, "2026-01-02")
            db = sqlite3.connect(folder / "music.sqlite3")
            self.assertEqual(db.execute("SELECT count(*) FROM meta").fetchone(), (1,))
            db.close()

    def test_artist_credit_from_local_musicbrainz(self):
        import json

        from django.core.management import call_command

        from .models import Recording

        uid = "25c4e24b-ac19-4557-b813-3d1dea9e2469"
        entry = {
            "id": uid,
            "title": "Duetto",
            "artist-credit": [
                {"name": "A", "artist": {"name": "Artista A"}, "joinphrase": " e "},
                {"name": "B", "artist": {"name": "Artista B"}},
            ],
        }
        with (
            tempfile.TemporaryDirectory() as folder,
            override_settings(STATE=Path(folder)),
        ):
            source = Path(folder) / "recordings"
            source.write_text(json.dumps(entry))
            call_command("import_musicbrainz", source)
            call_command("import_musicbrainz", source)
            self.assertEqual(Recording.objects.count(), 1)
            body = clip()
            words = extract(body)
            db = sqlite3.connect(Path(folder) / "music.sqlite3")
            db.executescript(SCHEMA)
            ingest(db, "fingerprint", {"id": 2, "fingerprint": words})
            for track in [7, 8]:
                ingest(
                    db, "track_fingerprint", {"track_id": track, "fingerprint_id": 2}
                )
                ingest(db, "track_mbid", {"track_id": track, "mbid": uid})
            db.commit()
            db.close()
            song = self.client.post("/api/v1/music/recognize", body, "audio/wav").json()
            self.assertEqual(song["artist"], "A e B")
            self.assertEqual(song["action"]["query"], "Artista A")
