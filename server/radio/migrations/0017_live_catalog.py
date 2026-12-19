import hashlib
import json

from django.db import migrations, models
import django.db.models.deletion

from radio.catalog_payload import snapshot_bytes, validate_assets


def import_active_catalogs(apps, schema_editor):
    connection = schema_editor.connection
    if connection.vendor == "postgresql":
        with connection.cursor() as cursor:
            cursor.execute("SELECT pg_advisory_xact_lock(870001)")
            cursor.execute("SELECT pg_advisory_xact_lock(870002)")
    alias = connection.alias
    publications = apps.get_model("radio", "Publication").objects.using(alias)
    heads = apps.get_model("radio", "CatalogHead").objects.using(alias)
    artifacts = apps.get_model("radio", "Artifact").objects.using(alias)
    stations = apps.get_model("radio", "Station").objects.using(alias)
    streams = apps.get_model("radio", "Stream").objects.using(alias)
    old = {}
    for kind in ("fm", "web", "web-directory"):
        active = publications.filter(kind=kind, active=True).order_by("-pk").first()
        if active:
            old[kind] = active, json.loads(bytes(active.artifact.content))["stations"]

    payloads = {}
    if "fm" in old:
        publication, rows = old["fm"]
        snapshot_bytes("fm", rows)
        payloads["fm"] = bytes(publication.artifact.content), rows, publication.created_at
    if "web" in old or "web-directory" in old:
        index = {}
        for kind in ("web-directory", "web"):
            if kind in old:
                index.update((row["id"], row) for row in old[kind][1])
        rows = sorted(index.values(), key=lambda row: row["id"])
        dates = [old[kind][0].created_at for kind in ("web", "web-directory")
                 if kind in old and old[kind][0].created_at]
        payloads["web"] = snapshot_bytes("web", rows), rows, max(dates, default=None)
    validate_assets([(body, rows) for body, rows, _ in payloads.values()])
    for kind, (body, rows, when) in payloads.items():
        digest = hashlib.sha256(body).hexdigest()
        item, _ = artifacts.get_or_create(pk=digest, defaults={"content": body, "mime": "application/json"})
        heads.create(pk=kind, artifact_id=item.pk)
        if when:
            heads.filter(pk=kind).update(updated_at=when)
        existing = {str(pk) for pk in stations.filter(
            pk__in=[row["id"] for row in rows]
        ).values_list("pk", flat=True)}
        for row in rows:
            if row["id"] in existing:
                continue
            fields = (
                "name", "country", "region", "city", "language", "genre", "website",
                "source", "rights", "aliases", "frequencies_khz", "pi",
            )
            values = {field: row[field] for field in fields if field in row}
            if row.get("logo"):
                values["logo"] = artifacts.get(pk=row["logo"]["sha256"]).content
            station = stations.create(pk=row["id"], kind=kind, **values)
            streams.bulk_create([
                streams.model(station_id=station.pk, **{
                    key: stream[key] for key in ("url", "codec", "bitrate", "priority") if key in stream
                })
                for stream in row.get("streams", [])
            ])


class Migration(migrations.Migration):
    dependencies = [("radio", "0016_operatorpassword")]
    operations = [
        migrations.CreateModel(
            name="CatalogHead",
            fields=[
                ("kind", models.CharField(max_length=3, primary_key=True, serialize=False)),
                ("updated_at", models.DateTimeField(auto_now=True)),
                ("artifact", models.ForeignKey(on_delete=django.db.models.deletion.PROTECT, to="radio.artifact")),
            ],
        ),
        migrations.CreateModel(
            name="FavoriteStation",
            fields=[
                ("id", models.BigAutoField(auto_created=True, primary_key=True, serialize=False, verbose_name="ID")),
                ("station_id", models.UUIDField()),
                ("name", models.CharField(max_length=180)),
                ("user", models.ForeignKey(on_delete=django.db.models.deletion.CASCADE, to="auth.user")),
            ],
            options={"constraints": [
                models.UniqueConstraint(fields=("user", "station_id"), name="unique_user_favorite_station"),
            ]},
        ),
        migrations.RunPython(import_active_catalogs, migrations.RunPython.noop),
    ]
