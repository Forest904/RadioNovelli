from django.db import migrations

from radio.editorial_v1 import VOCAB, normalize
from ._web_snapshot import rewrite


def normalize_web(apps, editor):
    stations = apps.get_model("radio", "Station").objects.using(editor.connection.alias)

    def convert(rows):
        published = []
        for original in rows:
            row = normalize(original)
            published.append(row)
            station = stations.filter(pk=row["id"], kind="web").first()
            if not station:
                continue
            # Keep independent draft edits, including different language and alias choices.
            updates = {}
            for key in ("genre", "language", "aliases", *VOCAB):
                value = row.get(key)
                old = getattr(station, key)
                if value is None or old == value or (old and old != original.get(key)):
                    continue
                limit = station._meta.get_field(key).max_length
                if not limit or len(value) <= limit:
                    updates[key] = value
            if updates:
                stations.filter(pk=station.pk).update(**updates)
        return published

    rewrite(apps, editor, convert)


class Migration(migrations.Migration):
    dependencies = [("radio", "0024_web_metadata")]
    operations = [migrations.RunPython(normalize_web, migrations.RunPython.noop)]
