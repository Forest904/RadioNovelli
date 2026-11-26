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


class Command(BaseCommand):
    help = "Verify an externally signed app manifest before publishing the exact bundle"

    def add_arguments(self, parser):
        parser.add_argument("bundle", type=Path)
        parser.add_argument("manifest", type=Path)
        parser.add_argument("signature", type=Path)

    @transaction.atomic
    @measured_job
    def handle(self, bundle, manifest, signature, **options):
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
        with (
            tempfile.NamedTemporaryFile(dir=directory) as staging,
            bundle.open("rb") as source,
        ):
            digest = hashlib.sha256()
            while chunk := source.read(1024 * 1024):
                staging.write(chunk)
                digest.update(chunk)
            size = staging.tell()
            sha = digest.hexdigest()
            if meta.get("bundle") != {
                "size": size,
                "sha256": sha,
                "url": "/artifacts/" + sha,
            }:
                raise CommandError("Bundle diverso dal manifesto firmato")
            os.fchmod(staging.fileno(), 0o640)
            staging.flush()
            os.fsync(staging.fileno())
            try:
                os.link(staging.name, directory / sha)
            except FileExistsError:
                with (directory / sha).open("rb") as existing:
                    if hashlib.file_digest(existing, "sha256").hexdigest() != sha:
                        raise CommandError("Bundle su disco danneggiato")
            fd = os.open(directory, os.O_RDONLY | os.O_DIRECTORY)
            try:
                os.fsync(fd)
            finally:
                os.close(fd)
            Artifact.objects.update_or_create(
                digest=sha,
                defaults={
                    "content": b"",
                    "file_size": size,
                    "mime": "application/octet-stream",
                },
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
