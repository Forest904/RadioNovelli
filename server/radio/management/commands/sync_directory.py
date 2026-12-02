import time

from django.core.management.base import BaseCommand

from radio.directory import queue, run_one


class Command(BaseCommand):
    help = "Refresh queued Radio Browser areas"

    def add_arguments(self, parser):
        parser.add_argument("--watch", action="store_true")
        parser.add_argument("--seed-italy", action="store_true")

    def handle(self, *args, **options):
        if options["seed_italy"]:
            queue("IT")
        while True:
            if not run_one():
                if not options["watch"]:
                    return
                time.sleep(20)
