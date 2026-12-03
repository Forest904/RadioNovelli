from datetime import timedelta

from django.core.management.base import BaseCommand
from django.utils import timezone

from radio.models import Metric, SupportReport


class Command(BaseCommand):
    def handle(self, **options):
        Metric.objects.filter(
            day__lte=timezone.localdate() - timedelta(days=30)
        ).delete()
        SupportReport.objects.filter(expires_at__lte=timezone.now() - timedelta(days=7)).delete()
