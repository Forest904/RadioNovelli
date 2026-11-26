import hashlib
import secrets

from django.core.management.base import BaseCommand

from radio.models import Device


class Command(BaseCommand):
    def handle(self, **options):
        token = secrets.token_urlsafe(32)
        Device.objects.create(digest=hashlib.sha256(token.encode()).hexdigest())
        self.stdout.write(token)
