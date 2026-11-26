from datetime import timedelta

from django.core.management.base import BaseCommand
from django.utils import timezone

from radio.models import Metric


class Command(BaseCommand):
    def handle(self, **options):
        Metric.objects.filter(
            day__lte=timezone.localdate() - timedelta(days=30)
        ).delete()
