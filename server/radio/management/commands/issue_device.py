from django.core.management.base import BaseCommand

from radio.devices import issue_device


class Command(BaseCommand):
    def handle(self, **options):
        _, token = issue_device()
        self.stdout.write(token)
