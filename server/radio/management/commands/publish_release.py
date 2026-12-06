import base64
import hashlib
import json
import os
import tempfile
from pathlib import Path

from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PublicKey
from django.conf import settings
from django.core.management.base import BaseCommand, CommandError
from django.db import transaction

from radio.catalog import artifact, encode
from radio.models import Artifact, Publication
from radio.observability import measured_job


def store_artifact(source_path, reference, directory, limit, label):
    with tempfile.NamedTemporaryFile(dir=directory) as staging, source_path.open("rb") as source:
        digest = hashlib.sha256()
        while chunk := source.read(1024 * 1024):
            if staging.tell() + len(chunk) > limit:
                raise CommandError("Artefatto troppo grande")
            staging.write(chunk)
            digest.update(chunk)
        size = staging.tell()
        sha = digest.hexdigest()
        if not size or reference != {
            "size": size,
            "sha256": sha,
            "url": "/artifacts/" + sha,
        }:
            raise CommandError(f"{label} diverso dal manifesto firmato")
        os.fchmod(staging.fileno(), 0o640)
        staging.flush()
        os.fsync(staging.fileno())
        try:
            os.link(staging.name, directory / sha)
        except FileExistsError:
            with (directory / sha).open("rb") as existing:
                if hashlib.file_digest(existing, "sha256").hexdigest() != sha:
                    raise CommandError("Artefatto su disco danneggiato")
        fd = os.open(directory, os.O_RDONLY | os.O_DIRECTORY)
        try:
            os.fsync(fd)
        finally:
            os.close(fd)
    Artifact.objects.update_or_create(
        digest=sha,
        defaults={"content": b"", "file_size": size, "mime": "application/octet-stream"},
    )


class Command(BaseCommand):
    help = "Verify an externally signed app manifest before publishing the exact bundle"

    def add_arguments(self, parser):
        parser.add_argument("bundle", type=Path)
        parser.add_argument("manifest", type=Path)
        parser.add_argument("signature", type=Path)
        parser.add_argument("--youtube-runtime", type=Path)

    @transaction.atomic
    @measured_job
    def handle(self, bundle, manifest, signature, youtube_runtime, **options):
        raw = manifest.read_bytes()
        sig = signature.read_bytes()
        key = Ed25519PublicKey.from_public_bytes(
            bytes.fromhex(os.environ["RADIO_RELEASE_PUBLIC_KEY"])
        )
        key.verify(sig, raw)
        meta = json.loads(raw)

        if (
            meta.get("kind") != "app"
            or meta.get("schema") != 1
            or not all(
                isinstance(meta.get(k), str) and meta[k]
                for k in ["model", "version", "notes"]
            )
        ):
            raise CommandError("Invalid signed manifest or bundle")
        envelope = {
            "payload": base64.b64encode(raw).decode(),
            "signature": base64.b64encode(sig).decode(),
        }
        compatible = meta.get("from_versions")
        if (
            not isinstance(compatible, list)
            or not compatible
            or not all(isinstance(v, str) and v for v in compatible)
        ):
            raise CommandError("Elenco versioni sorgente obbligatorio")
        directory = settings.STATE / "bundles"
        directory.mkdir(exist_ok=True)
        if ("youtube_runtime" in meta) != (youtube_runtime is not None):
            raise CommandError("Il runtime YouTube deve corrispondere al manifesto firmato")
        if meta["version"] == "connected-15" and youtube_runtime is None:
            raise CommandError("Il runtime YouTube è obbligatorio per connected-15")
        store_artifact(bundle, meta.get("bundle"), directory, 64 * 1024 * 1024, "Bundle")
        if youtube_runtime is not None:
            store_artifact(
                youtube_runtime, meta["youtube_runtime"], directory, 512 * 1024 * 1024, "Runtime YouTube"
            )
        ref = artifact(encode(envelope), "application/json")
        publication, _ = Publication.objects.get_or_create(
            kind="release",
            model=meta["model"],
            version=meta["version"],
            defaults={
                "artifact": ref,
                "compatible_apps": compatible,
                "rollout_percent": 0,
            },
        )
        if publication.artifact_id != ref.pk:
            raise CommandError("Versione gia pubblicata con un altro manifesto")
