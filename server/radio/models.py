import uuid

from django.core.exceptions import ValidationError
from django.core.validators import MaxValueValidator
from django.db import models

from .editorial_v1 import VOCAB, valid_selection


class Station(models.Model):
    withdrawn = models.BooleanField(default=False, editable=False)
    id = models.UUIDField(primary_key=True, default=uuid.uuid4, editable=False)
    kind = models.CharField(max_length=3, choices=[("web", "Web"), ("fm", "FM")])
    name = models.CharField(max_length=180)
    country = models.CharField(max_length=2, default="IT")
    region = models.CharField(max_length=100, blank=True)
    city = models.CharField(max_length=100, blank=True)
    language = models.CharField(max_length=40, blank=True)
    genre = models.CharField(max_length=100, blank=True)
    program_type = models.JSONField(default=list, blank=True)
    decade = models.JSONField(default=list, blank=True)
    coverage = models.CharField(max_length=16, choices=list(VOCAB["coverage"].items()), blank=True)
    mood = models.JSONField(default=list, blank=True)
    activity = models.JSONField(default=list, blank=True)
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

    def clean(self):
        super().clean()
        if self.kind == "web":
            invalid = {key: "Selezione non valida o duplicata." for key in VOCAB
                       if not valid_selection(key, getattr(self, key))}
            if invalid:
                raise ValidationError(invalid)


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
    published_url = models.URLField(max_length=2048, blank=True)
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


class StreamAnalysis(models.Model):
    ORIGINS = {"system": "Sistema", "open": "Apertura scheda", "staff": "Staff", "legacy": "Non disponibile"}
    origin = models.CharField(max_length=8, choices=ORIGINS.items(), default="legacy", editable=False)
    source = models.ForeignKey(DirectoryStation, null=True, on_delete=models.SET_NULL)
    station_id = models.UUIDField(null=True)
    automatic = models.BooleanField(default=False)
    retry = models.BooleanField(default=False)
    available = models.DateTimeField(null=True)
    fingerprint = models.CharField(max_length=64, db_index=True)
    profile = models.CharField(max_length=32)
    duration = models.PositiveIntegerField(default=60)
    created = models.DateTimeField(auto_now_add=True)
    started = models.DateTimeField(null=True)
    finished = models.DateTimeField(null=True)
    deadline = models.DateTimeField()
    grade = models.CharField(max_length=16, default="queued", db_index=True)
    progress = models.PositiveIntegerField(default=0)
    metrics = models.JSONField(default=dict)

    class Meta:
        indexes = [
            models.Index(fields=["source", "fingerprint", "profile", "-id"]),
            models.Index(fields=["fingerprint", "profile", "-finished"], name="stream_history_idx"),
        ]


class StreamAcknowledgment(models.Model):
    source = models.ForeignKey(DirectoryStation, null=True, on_delete=models.SET_NULL)
    station_id = models.UUIDField(null=True)
    analysis = models.ForeignKey(StreamAnalysis, null=True, on_delete=models.SET_NULL)
    fingerprint = models.CharField(max_length=64)
    grade = models.CharField(max_length=16)
    operator = models.CharField(max_length=150)
    created = models.DateTimeField(auto_now_add=True)


class CatalogScan(models.Model):
    day = models.DateField(unique=True)
    revision = models.CharField(max_length=64)
    jobs = models.JSONField(default=dict)
    finished = models.DateTimeField(null=True)


class MaintenanceClock(models.Model):
    name = models.CharField(max_length=32, primary_key=True)
    heartbeat = models.DateTimeField(auto_now=True)


class Genre(models.Model):
    family = models.CharField(max_length=60, default="Altri generi")
    name = models.CharField(max_length=80, unique=True)
    synonyms = models.JSONField(default=list)
    active = models.BooleanField(default=True)


class EditorialEvent(models.Model):
    created = models.DateTimeField(auto_now_add=True, db_index=True)
    operator = models.CharField(max_length=150)
    action = models.CharField(max_length=80)
    changes = models.JSONField()


class LiveMetadata(models.Model):
    station = models.OneToOneField(Station, primary_key=True, on_delete=models.CASCADE)
    url = models.URLField(max_length=2048)
    format = models.CharField(max_length=10, choices=[("json", "JSON"), ("text", "Testo semplice")])
    artist_path = models.CharField(max_length=120, blank=True)
    title_path = models.CharField(max_length=120, blank=True)
    title = models.CharField(max_length=300, blank=True)
    requested = models.DateTimeField(null=True)
    checked = models.DateTimeField(null=True)
    received = models.DateTimeField(null=True)


class DistinctPair(models.Model):
    signature = models.CharField(max_length=64, primary_key=True)


class WebIssue(models.Model):
    CATEGORIES = {"start": "Non si avvia", "buffer": "Buffering frequente", "silent": "Audio assente",
                  "noise": "Audio disturbato", "wrong": "Stazione diversa", "info": "Nome o logo errato",
                  "song": "Informazioni del brano errate", "other": "Altro"}
    STATES = {"new": "Nuova", "working": "In verifica", "resolved": "Risolta", "archived": "Archiviata"}
    station_id = models.UUIDField(db_index=True)
    name = models.CharField(max_length=180)
    category = models.CharField(max_length=16, choices=CATEGORIES.items())
    fingerprint = models.CharField(max_length=64)
    state = models.CharField(max_length=12, choices=STATES.items(), default="new")
    created = models.DateTimeField(auto_now_add=True)
    closed = models.DateTimeField(null=True)
    operator = models.CharField(max_length=150, blank=True)
    archived_users = models.PositiveIntegerField(default=0)


class IssueNote(models.Model):
    issue = models.ForeignKey(WebIssue, related_name="notes", on_delete=models.CASCADE)
    user = models.ForeignKey("auth.User", null=True, on_delete=models.SET_NULL)
    description = models.CharField(max_length=500, blank=True)
    created = models.DateTimeField(auto_now_add=True, db_index=True)


class StaffWorkSession(models.Model):
    id = models.UUIDField(primary_key=True, default=uuid.uuid4, editable=False)
    owner = models.ForeignKey("auth.User", on_delete=models.CASCADE)
    kind = models.CharField(max_length=16)
    title = models.CharField(max_length=120)
    filters = models.JSONField(default=dict)
    items = models.JSONField()
    position = models.PositiveIntegerField(default=0)
    outcomes = models.JSONField(default=dict)
    updated = models.DateTimeField(auto_now=True, db_index=True)


class StaffWorkspace(models.Model):
    owner = models.ForeignKey("auth.User", on_delete=models.CASCADE)
    section = models.CharField(max_length=16)
    preferences = models.JSONField(default=dict)
    dismissed = models.JSONField(default=list)

    class Meta:
        constraints = [models.UniqueConstraint(fields=["owner", "section"], name="staff_workspace_unique")]
