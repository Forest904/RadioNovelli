import base64
import hashlib
import json
import os
from pathlib import Path

from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PublicKey
from django.conf import settings
from django.core.management.base import BaseCommand, CommandError
from django.test import Client, override_settings

from radio.models import Publication


class Command(BaseCommand):
    help = "Read back the signed manifest and bundle after environment promotion"

    def add_arguments(self, parser):
        parser.add_argument("manifest", type=Path)
        parser.add_argument("signature", type=Path)

    def handle(self, manifest, signature, **options):
        raw = manifest.read_bytes()
        sig = signature.read_bytes()
        key = Ed25519PublicKey.from_public_bytes(
            bytes.fromhex(os.environ["RADIO_RELEASE_PUBLIC_KEY"])
        )
        key.verify(sig, raw)
        expected = json.loads(raw)
        pub = Publication.objects.get(
            kind="release", model=expected["model"], version=expected["version"]
        )
        host = "release-check.local"
        client = Client(HTTP_HOST=host)
        with override_settings(ALLOWED_HOSTS=[host]):
            envelope = client.get("/artifacts/" + pub.artifact_id).json()
            if (
                base64.b64decode(envelope["payload"]) != raw
                or base64.b64decode(envelope["signature"]) != sig
            ):
                raise CommandError("Il manifesto distribuito differisce dal candidato")
            info = expected["bundle"]
            response = client.get(info["url"])
            if response.status_code != 200:
                raise CommandError("Bundle indisponibile")
            digest = hashlib.sha256()
            size = 0
            try:
                if response.has_header("X-Accel-Redirect"):
                    if (
                        response["X-Accel-Redirect"]
                        != "/_radio_bundles/" + info["sha256"]
                    ):
                        raise CommandError("Percorso accelerato errato")
                    with (settings.STATE / "bundles" / info["sha256"]).open(
                        "rb"
                    ) as source:
                        size = os.fstat(source.fileno()).st_size
                        digest = hashlib.file_digest(source, "sha256")
                else:
                    chunks = (
                        response.streaming_content
                        if response.streaming
                        else [response.content]
                    )
                    for chunk in chunks:
                        digest.update(chunk)
                        size += len(chunk)
            finally:
                response.close()
            if digest.hexdigest() != info["sha256"] or size != info["size"]:
                raise CommandError("Bundle distribuito diverso dal candidato")
        self.stdout.write("Manifesto firmato e bundle verificati")
