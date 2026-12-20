import uuid

from django.core.validators import MaxValueValidator
from django.db import models


class Station(models.Model):
    id = models.UUIDField(primary_key=True, default=uuid.uuid4, editable=False)
    kind = models.CharField(max_length=3, choices=[("web", "Web"), ("fm", "FM")])
    name = models.CharField(max_length=180)
    country = models.CharField(max_length=2, default="IT")
    region = models.CharField(max_length=100, blank=True)
    city = models.CharField(max_length=100, blank=True)
    language = models.CharField(max_length=40, blank=True)
    genre = models.CharField(max_length=100, blank=True)
    website = models.URLField(blank=True)
    aliases = models.JSONField(default=list, blank=True)
    frequencies_khz = models.JSONField(default=list, blank=True)
    agcom_transmitters = models.JSONField(default=list, blank=True, editable=False)
    pi = models.CharField(max_length=4, blank=True)
    source = models.CharField(max_length=250)
    rights = models.CharField(max_length=250)
    logo = models.BinaryField(blank=True, default=bytes)
    directory_only = models.BooleanField(default=False, editable=False)

    def __str__(self):
        return self.name


class Stream(models.Model):
    station = models.ForeignKey(
        Station, related_name="streams", on_delete=models.CASCADE
    )
    url = models.URLField(max_length=2048)
    priority = models.PositiveIntegerField(default=0)
    codec = models.CharField(max_length=40, blank=True)
    bitrate = models.PositiveIntegerField(null=True, blank=True)

    checked_at = models.DateTimeField(null=True, blank=True, editable=False)
    reachable = models.BooleanField(null=True, editable=False)
    resolved_url = models.URLField(max_length=2048, blank=True, editable=False)
    directory_approved_url = models.URLField(max_length=2048, blank=True, editable=False)


class Artifact(models.Model):
    digest = models.CharField(max_length=64, primary_key=True)
    content = models.BinaryField()
    mime = models.CharField(max_length=80)
    file_size = models.PositiveBigIntegerField(null=True)


class Publication(models.Model):
    kind = models.CharField(max_length=16)
    artifact = models.ForeignKey(Artifact, on_delete=models.PROTECT)
    model = models.CharField(max_length=80, blank=True)
    version = models.CharField(max_length=80, blank=True)
    active = models.BooleanField(default=True)

    rollout_percent = models.PositiveSmallIntegerField(
        default=100, validators=[MaxValueValidator(100)]
    )
    pilot_cohort = models.PositiveSmallIntegerField(
        null=True, blank=True, validators=[MaxValueValidator(99)]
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
    name = models.CharField(max_length=100, blank=True)
    running_model = models.CharField(max_length=80, blank=True)
    running_version = models.CharField(max_length=80, blank=True)
    update_cohort = models.PositiveSmallIntegerField(null=True, blank=True)
    last_seen_at = models.DateTimeField(null=True, blank=True)
    downloaded_version = models.CharField(max_length=80, blank=True)
    downloaded_at = models.DateTimeField(null=True, blank=True)
    enabled = models.BooleanField(default=True)
    budgets = models.JSONField(default=dict)
    window = models.BigIntegerField(default=0)
    count = models.PositiveIntegerField(
        default=0
    )  # Legacy aggregate, retained for schema compatibility.


    @property
    def label(self):
        return self.name or self.pk[:16]


class UpdateEvent(models.Model):
    device = models.ForeignKey(Device, on_delete=models.CASCADE)
    attempt = models.UUIDField()
    phase = models.CharField(max_length=16)
    from_version = models.CharField(max_length=80)
    target_version = models.CharField(max_length=80)
    occurred_at = models.DateTimeField()
    received_at = models.DateTimeField(auto_now_add=True)

    class Meta:
        constraints = [
            models.UniqueConstraint(fields=["device", "attempt", "phase"], name="unique_update_event")
        ]


class SupportReport(models.Model):
    id = models.UUIDField(primary_key=True, default=uuid.uuid4, editable=False)
    device = models.ForeignKey(Device, on_delete=models.CASCADE)
    operator = models.CharField(max_length=150)
    requested_at = models.DateTimeField(auto_now_add=True)
    expires_at = models.DateTimeField(db_index=True)
    received_at = models.DateTimeField(null=True)
    report = models.JSONField(null=True)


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


class DirectoryStation(models.Model):
    stationuuid = models.UUIDField(primary_key=True)
    station = models.ForeignKey(Station, null=True, blank=True, on_delete=models.SET_NULL)
    name = models.CharField(max_length=180)
    country = models.CharField(max_length=2, db_index=True)
    region = models.CharField(max_length=100, blank=True)
    url = models.URLField(max_length=2048)
    resolved_url = models.URLField(max_length=2048, blank=True)
    metadata = models.JSONField(default=dict)
    probe = models.JSONField(default=dict, blank=True)
    imported_at = models.DateTimeField()
    reviewed_url = models.URLField(max_length=2048, blank=True)
    review = models.CharField(max_length=12, blank=True, choices=[
        ("fluid", "Fluido"), ("buffering", "Buffering"),
        ("broken", "Non riproducibile"),
    ])
    reviewed_by = models.CharField(max_length=150, blank=True)
    reviewed_at = models.DateTimeField(null=True, blank=True)


class DirectoryArea(models.Model):
    key = models.CharField(max_length=104, primary_key=True)
    country = models.CharField(max_length=2)
    region = models.CharField(max_length=100, blank=True)
    refreshed_at = models.DateTimeField(null=True)
    due_at = models.DateTimeField(db_index=True)
    lease_until = models.DateTimeField(null=True)
    failures = models.PositiveIntegerField(default=0)


class AgcomPlant(models.Model):
    digest = models.CharField(max_length=64, primary_key=True)
    plant_id = models.CharField(max_length=100, db_index=True)
    region = models.CharField(max_length=2)
    province = models.CharField(max_length=2)
    frequency_khz = models.PositiveIntegerField()
    details = models.JSONField()

    class Meta:
        indexes = [models.Index(fields=["region", "province", "frequency_khz"], name="agcom_location_frequency")]


class AgcomRevision(models.Model):
    digest = models.CharField(max_length=64, unique=True)
    created_at = models.DateTimeField(auto_now_add=True)
    plants = models.ManyToManyField(AgcomPlant)
    active = models.BooleanField(default=False)
    activated_at = models.DateTimeField(null=True)
    activated_by = models.CharField(max_length=150, blank=True)

    class Meta:
        constraints = [
            models.UniqueConstraint(models.Value(1), condition=models.Q(active=True), name="one_active_agcom_revision"),
        ]


class AgcomRun(models.Model):
    class Status(models.TextChoices):
        DRAFT = "draft", "Bozza"
        QUEUED = "queued", "In coda"
        RUNNING = "running", "In esecuzione"
        INTERRUPTED = "interrupted", "Interrotta"
        INCOMPLETE = "incomplete", "Incompleta"
        READY = "ready", "Verificata"

    snapshot_date = models.DateField()
    created_at = models.DateTimeField(auto_now_add=True)
    author = models.CharField(max_length=150)
    status = models.CharField(max_length=12, choices=Status.choices, default=Status.DRAFT)
    revision = models.ForeignKey(AgcomRevision, on_delete=models.PROTECT, null=True)
    job = models.CharField(max_length=8, default="validate")
    provincial_regions = models.JSONField(default=list)
    region_totals = models.JSONField(default=dict)
    error = models.TextField(blank=True)

    class Meta:
        verbose_name = "Snapshot AGCOM"
        verbose_name_plural = "Catasto FM AGCOM"
        constraints = [
            models.UniqueConstraint(models.Value(1), condition=models.Q(status__in=["queued", "running"]), name="one_queued_or_running_agcom_run"),
        ]


class AgcomExport(models.Model):
    run = models.ForeignKey(AgcomRun, on_delete=models.PROTECT, related_name="exports")
    region = models.CharField(max_length=2)
    province = models.CharField(max_length=2, blank=True)
    observed_at = models.DateTimeField()
    origin = models.CharField(max_length=8)
    author = models.CharField(max_length=150, blank=True)
    expected_count = models.PositiveIntegerField()
    name = models.CharField(max_length=255, blank=True)
    digest = models.CharField(max_length=64, blank=True)
    size = models.PositiveIntegerField(default=0)

    class Meta:
        constraints = [
            models.UniqueConstraint(fields=["run", "region", "province"], name="unique_agcom_run_area"),
        ]


class AgcomEvent(models.Model):
    run = models.ForeignKey(AgcomRun, on_delete=models.PROTECT, related_name="events")
    at = models.DateTimeField(auto_now_add=True)
    detail = models.JSONField()


class AudDAttempts(models.Model):
    attempted = models.PositiveIntegerField(default=0)


class OperatorPassword(models.Model):
    user = models.OneToOneField("auth.User", on_delete=models.CASCADE, primary_key=True)
    proof = models.CharField(max_length=64)


class CatalogHead(models.Model):
    kind = models.CharField(max_length=3, primary_key=True)
    artifact = models.ForeignKey(Artifact, on_delete=models.PROTECT)
    updated_at = models.DateTimeField(auto_now=True)


class FavoriteStation(models.Model):
    user = models.ForeignKey("auth.User", on_delete=models.CASCADE)
    station_id = models.UUIDField()
    name = models.CharField(max_length=180)

    class Meta:
        constraints = [
            models.UniqueConstraint(fields=["user", "station_id"], name="unique_user_favorite_station")
        ]
