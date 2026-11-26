import sqlite3
import subprocess
import tempfile
from datetime import date, timedelta
from pathlib import Path

from django.conf import settings
from django.core.management.base import BaseCommand, CommandError

from radio.music import TABLES, import_day
from radio.observability import measured_job


class Command(BaseCommand):
    help = "Fetch and atomically import the next available public AcoustID increment"

    def add_arguments(self, parser):
        parser.add_argument("--first-day", type=date.fromisoformat)

    @measured_job
    def handle(self, first_day, **options):
        state = settings.STATE
        day = first_day
        active = state / "music.sqlite3"
        if active.exists():
            db = sqlite3.connect(active.as_uri() + "?mode=ro&immutable=1", uri=True)
            try:
                last = db.execute("SELECT max(day) FROM checkpoint").fetchone()[0]
                day = date.fromisoformat(last) + timedelta(days=1)
            finally:
                db.close()
        if day is None:
            raise CommandError("Specificare --first-day per il primo lotto")
        with tempfile.TemporaryDirectory(dir=state) as temp:
            folder = Path(temp)
            base = f"https://data.acoustid.org/{day:%Y}/{day:%Y-%m}/"
            for table in TABLES:
                name = f"{day}-{table}-update.jsonl.gz"
                result = subprocess.run(
                    [
                        "curl",
                        "--disable",
                        "--silent",
                        "--show-error",
                        "--fail",
                        "--proto",
                        "=https",
                        "--connect-timeout",
                        "15",
                        "--max-time",
                        "1800",
                        "--retry",
                        "2",
                        "--output",
                        str(folder / name),
                        "--write-out",
                        "%{http_code}",
                        base + name,
                    ],
                    check=False,
                    capture_output=True,
                    text=True,
                )
                if result.stdout == "404" and table == TABLES[0]:
                    self.stdout.write(f"Incremento {day} non disponibile")
                    return
                if result.returncode:
                    raise CommandError(
                        f"Download incompleto per {day}: HTTP {result.stdout}"
                    )
            import_day(state, folder, day.isoformat())
        self.stdout.write(f"Pubblicato {day}")
