import django.db.models.deletion
from django.db import migrations, models


class Migration(migrations.Migration):
    dependencies = [("radio", "0020_publication_pilot_cohort")]

    operations = [
        migrations.CreateModel(
            name="UpdateEvent",
            fields=[
                ("id", models.BigAutoField(auto_created=True, primary_key=True, serialize=False, verbose_name="ID")),
                ("attempt", models.UUIDField()),
                ("phase", models.CharField(max_length=16)),
                ("from_version", models.CharField(max_length=80)),
                ("target_version", models.CharField(max_length=80)),
                ("occurred_at", models.DateTimeField()),
                ("received_at", models.DateTimeField(auto_now_add=True)),
                ("device", models.ForeignKey(on_delete=django.db.models.deletion.CASCADE, to="radio.device")),
            ],
            options={"constraints": [
                models.UniqueConstraint(fields=("device", "attempt", "phase"), name="unique_update_event")
            ]},
        ),
    ]
