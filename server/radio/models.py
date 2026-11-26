import uuid

from django.core.validators import MaxValueValidator
from django.db import models


class Station(models.Model):
    id = models.UUIDField(primary_key=True, default=uuid.uuid4, editable=False)
    kind = models.CharField(max_length=3, choices=[("web", "Web"), ("fm", "FM")])
    name = models.CharField(max_length=180)
    country = models.CharField(max_length=2, default="IT")
    region = models.CharField(max_length=100, blank=True)
    language = models.CharField(max_length=40, blank=True)
    genre = models.CharField(max_length=100, blank=True)
    website = models.URLField(blank=True)
    aliases = models.JSONField(default=list, blank=True)
    frequencies_khz = models.JSONField(default=list, blank=True)
    pi = models.CharField(max_length=4, blank=True)
    source = models.CharField(max_length=250)
    rights = models.CharField(max_length=250)
    logo = models.BinaryField(blank=True, default=bytes)

    def __str__(self):
        return self.name


class Stream(models.Model):
    station = models.ForeignKey(
        Station, related_name="streams", on_delete=models.CASCADE
    )
    url = models.URLField()
    priority = models.PositiveIntegerField(default=0)
    codec = models.CharField(max_length=40, blank=True)
    bitrate = models.PositiveIntegerField(null=True, blank=True)

    checked_at = models.DateTimeField(null=True, blank=True, editable=False)
    reachable = models.BooleanField(null=True, editable=False)
    resolved_url = models.URLField(blank=True, editable=False)


class Artifact(models.Model):
    digest = models.CharField(max_length=64, primary_key=True)
    content = models.BinaryField()
    mime = models.CharField(max_length=80)
    file_size = models.PositiveBigIntegerField(null=True)


class Publication(models.Model):
    kind = models.CharField(max_length=12)
    artifact = models.ForeignKey(Artifact, on_delete=models.PROTECT)
    model = models.CharField(max_length=80, blank=True)
    version = models.CharField(max_length=80, blank=True)
    active = models.BooleanField(default=True)

    rollout_percent = models.PositiveSmallIntegerField(
        default=100, validators=[MaxValueValidator(100)]
    )
    compatible_apps = models.JSONField(default=list)

    author = models.CharField(max_length=150, blank=True)
    created_at = models.DateTimeField(null=True, editable=False)

    class Meta:
        constraints = [
            models.UniqueConstraint(
                fields=["model", "version"],
                condition=models.Q(kind="release"),
                name="unique_release_version",
            )
        ]


class Device(models.Model):
    digest = models.CharField(max_length=64, primary_key=True)
    enabled = models.BooleanField(default=True)
    budgets = models.JSONField(default=dict)
    window = models.BigIntegerField(default=0)
    count = models.PositiveIntegerField(
        default=0
    )  # Legacy aggregate, retained for schema compatibility.


class Metric(models.Model):
    day = models.DateField()
    name = models.CharField(max_length=32)
    count = models.PositiveBigIntegerField(default=0)

    class Meta:
        constraints = (
            models.UniqueConstraint(fields=["day", "name"], name="daily_metric"),
        )


class Recording(models.Model):
    id = models.UUIDField(primary_key=True)
    metadata = models.JSONField()
