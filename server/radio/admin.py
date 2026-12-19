import base64
from io import BytesIO

from django import forms
from django.contrib import admin, messages
from django.contrib.auth.admin import UserAdmin
from django.contrib.auth.forms import UserChangeForm
from django.contrib.auth.models import Group, User
from django.core import signing
from django.core.exceptions import PermissionDenied, ValidationError
from django.db import transaction
from django.http import Http404
from django.shortcuts import redirect
from django.template.response import TemplateResponse
from django.urls import path, reverse
from django.utils import timezone
from django.utils.html import format_html
from django_otp.admin import OTPAdminSite
from PIL import Image

from .agcom.admin import AgcomAdmin
from .catalog import activate, prepare, review
from .models import AgcomRun, Artifact, Device, DirectoryStation, Publication, Station, Stream, SupportReport
from .roles import STAFF_GROUP, role
from .support import request_report

class RadioAdminSite(OTPAdminSite):
    site_header = "Radio4G · Operazioni"
    site_title = "Radio4G"
    index_title = "Operazioni"
    site_url = "/account/"

    def has_permission(self, request):
        return super().has_permission(request) and role(request.user) in {"staff", "admin"}


site = RadioAdminSite(name="radio_admin")


class AdminOnly:
    def has_module_permission(self, request):
        return request.user.is_superuser

    def has_view_permission(self, request, obj=None):
        return request.user.is_superuser

    def has_change_permission(self, request, obj=None):
        return request.user.is_superuser

    def has_add_permission(self, request):
        return request.user.is_superuser

    def has_delete_permission(self, request, obj=None):
        return request.user.is_superuser


class AccountForm(UserChangeForm):
    portal_role = forms.ChoiceField(
        label="Ruolo", choices=(("user", "User"), ("staff", "Staff"), ("admin", "Admin"))
    )

    def __init__(self, *args, **kwargs):
        super().__init__(*args, **kwargs)
        self.initial["portal_role"] = (
            "admin" if self.instance.is_superuser else
            "staff" if self.instance.is_staff and self.instance.groups.filter(name=STAFF_GROUP).exists()
            else "user"
        )

    def clean(self):
        cleaned = super().clean()
        active_admins = list(
            User.objects.select_for_update().filter(is_superuser=True, is_active=True)
            .order_by("pk").values_list("pk", flat=True)
        )
        if active_admins == [self.instance.pk] and (
            cleaned.get("portal_role") != "admin" or not cleaned.get("is_active")
        ):
            raise ValidationError("Deve rimanere almeno un amministratore attivo.")
        return cleaned


@admin.register(User, site=site)
class AccountAdmin(AdminOnly, UserAdmin):
    form = AccountForm
    fieldsets = ((None, {"fields": ("username", "password", "is_active", "portal_role")}),)
    add_fieldsets = ((None, {"fields": ("username", "password1", "password2")}),)
    list_display = ("username", "account_role", "is_active")
    list_filter = ("is_active",)
    ordering = ("username",)

    @admin.display(description="Ruolo")
    def account_role(self, obj):
        return role(obj) or "Disattivato"

    def has_delete_permission(self, request, obj=None):
        return False

    def save_model(self, request, obj, form, change):
        if change:
            selected = form.cleaned_data["portal_role"]
            obj.is_staff = selected in {"staff", "admin"}
            obj.is_superuser = selected == "admin"
        super().save_model(request, obj, form, change)
        if change:
            group = Group.objects.get(name=STAFF_GROUP)
            if selected == "staff":
                obj.groups.add(group)
            else:
                obj.groups.remove(group)



class StationForm(forms.ModelForm):
    thumbnail = forms.ImageField(required=False)

    def clean_thumbnail(self):
        upload = self.cleaned_data.get("thumbnail")
        if upload:
            with Image.open(upload) as image:
                image.thumbnail((192, 192))
                out = BytesIO()
                image.convert("RGBA").save(out, "PNG")
                self.instance.logo = out.getvalue()
        return upload


class StreamInline(admin.TabularInline):
    model = Stream
    extra = 0


@admin.action(
    description="Riattiva la revisione catalogo selezionata", permissions=["change"]
)
def restore_catalog(modeladmin, request, queryset):
    if queryset.count() != 1 or queryset.first().kind not in ("fm", "web", "web-directory"):
        modeladmin.message_user(
            request, "Selezionare una revisione FM o Web", messages.ERROR
        )
        return
    revision = queryset.get()
    activate(revision.kind, revision.artifact, request.user.get_username())
    modeladmin.message_user(request, "Revisione ripristinata")


class StationAdmin(admin.ModelAdmin):
    readonly_fields = ("preview",)

    @admin.display(description="Anteprima card")
    def preview(self, station):
        if not station or not station.logo:
            return ""
        return format_html(
            '<img src="data:image/png;base64,{}" alt="" width="96">',
            base64.b64encode(station.logo).decode(),
        )

    form = StationForm
    inlines = (StreamInline,)
    change_list_template = "station_list.html"

    def get_urls(self):
        return [
            path(
                "review/<str:kind>/",
                self.admin_site.admin_view(self.review_view),
                name="station_review",
            )
        ] + super().get_urls()

    def review_view(self, request, kind):
        if not self.has_change_permission(request):
            raise PermissionDenied
        if kind not in ("fm", "web", "web-directory"):
            raise Http404
        try:
            if request.method == "POST":
                if not request.user.is_superuser:
                    raise PermissionDenied
                data = signing.loads(
                    request.POST.get("review_token", ""),
                    salt="catalog-review",
                    max_age=3600,
                )
                if data["user"] != request.user.pk or data["kind"] != kind:
                    raise ValidationError("Revisione non valida")
                activate(
                    kind,
                    Artifact.objects.get(pk=data["digest"]),
                    request.user.get_username(),
                    data["base"],
                )
                self.message_user(request, "Pubblicazione completata")
                return redirect(reverse("radio_admin:radio_station_changelist"))
            payload = prepare(kind)
            base, changes = review(kind, payload)
            token = signing.dumps(
                dict(user=request.user.pk, kind=kind, digest=payload.pk, base=base),
                salt="catalog-review",
            )
            return TemplateResponse(
                request,
                "catalog_review.html",
                dict(
                    self.admin_site.each_context(request),
                    sections=[(kind, changes)],
                    token=token if request.user.is_superuser else None,
                ),
            )
        except (signing.BadSignature, ValidationError) as exc:
            self.message_user(request, str(exc), messages.ERROR)
            return redirect(reverse("radio_admin:radio_station_changelist"))

    def has_delete_permission(self, request, obj=None):
        return request.user.is_superuser

    search_fields = ("name",)


class PublicationAdmin(AdminOnly, admin.ModelAdmin):
    actions = (restore_catalog,)

    def get_readonly_fields(self, request, obj=None):
        extra = ("active", "rollout_percent") if obj and obj.kind != "release" else ()
        return self.readonly_fields + ("author", "created_at") + extra

    def has_delete_permission(self, request, obj=None):
        return False

    readonly_fields = (
        "kind",
        "artifact",
        "model",
        "version",
        "compatible_apps",
    )
    list_display = (
        "id",
        "author",
        "created_at",
        "artifact_id",
        "kind",
        "version",
        "active",
    )

    def has_add_permission(self, request):
        return False


site.register(Station, StationAdmin)
site.register(Publication, PublicationAdmin)
@admin.action(description="Richiedi report tecnico", permissions=["change"])
def enqueue_support(modeladmin, request, queryset):
    device = queryset.filter(enabled=True).first() if queryset.count() == 1 else None
    if not request.user.is_superuser or not device:
        raise PermissionDenied
    if request_report(device, request.user.get_username()):
        modeladmin.message_user(request, "Richiesta valida per 15 minuti.")
    else:
        modeladmin.message_user(request, "Esiste già una richiesta attiva.", messages.WARNING)


class DeviceAdmin(AdminOnly, admin.ModelAdmin):
    actions = [enqueue_support]
    search_fields = ("^digest",)


class SupportReportAdmin(AdminOnly, admin.ModelAdmin):
    list_display = ("id", "device", "operator", "requested_at", "expires_at", "received_at")
    readonly_fields = ("id", "device", "operator", "requested_at", "expires_at", "received_at", "report")

    def has_add_permission(self, request):
        return False

    def has_change_permission(self, request, obj=None):
        return False

    def has_view_permission(self, request, obj=None):
        return request.user.is_superuser

    def has_delete_permission(self, request, obj=None):
        return request.user.is_superuser


site.register(Device, DeviceAdmin)
site.register(SupportReport, SupportReportAdmin)


class DirectoryReviewForm(forms.ModelForm):
    observed_url = forms.URLField(widget=forms.HiddenInput, required=False, max_length=2048)
    confirm_review = forms.BooleanField(required=False, label="Registra esito per questo URL")

    def __init__(self, *args, **kwargs):
        super().__init__(*args, **kwargs)
        self.initial["observed_url"] = self.instance.resolved_url or self.instance.url

    def clean(self):
        cleaned = super().clean()
        if cleaned.get("confirm_review"):
            current_url = self.instance.resolved_url or self.instance.url
            if cleaned.get("observed_url") != current_url or not cleaned.get("review"):
                raise forms.ValidationError("Lo stream è cambiato o manca l'esito. Ripeti la verifica.")
        elif "review" in self.changed_data:
            raise forms.ValidationError("Conferma la registrazione dell'esito.")
        return cleaned


@admin.register(DirectoryStation, site=site)
class DirectoryStationAdmin(admin.ModelAdmin):
    form = DirectoryReviewForm
    list_display = ("name", "country", "region", "review", "reviewed_at", "station")
    list_filter = ("country", "region", "review")
    search_fields = ("name", "url", "resolved_url")
    readonly_fields = (
        "stationuuid", "name", "country", "region", "url", "resolved_url",
        "metadata", "probe", "imported_at", "reviewed_url", "reviewed_by", "reviewed_at",
        "possible_duplicates",
    )
    actions = ("prepare_approved",)

    def has_add_permission(self, request):
        return False

    def formfield_for_foreignkey(self, db_field, request, **kwargs):
        if db_field.name == "station":
            kwargs["queryset"] = Station.objects.filter(kind="web")
        return super().formfield_for_foreignkey(db_field, request, **kwargs)

    @admin.display(description="Possibili duplicati")
    def possible_duplicates(self, candidate):
        urls = [url for url in (candidate.url, candidate.resolved_url) if url]
        return ", ".join(Station.objects.filter(kind="web", streams__url__in=urls)
                         .distinct().values_list("name", flat=True)[:10])

    def save_model(self, request, obj, form, change):
        if form.cleaned_data["confirm_review"]:
            obj.reviewed_url = obj.resolved_url or obj.url
            obj.reviewed_by = request.user.get_username()
            obj.reviewed_at = timezone.now()
        obj.save(update_fields=["station", "review", "reviewed_url", "reviewed_by", "reviewed_at"])

    @admin.action(description="Prepara bozze Web dagli stream fluidi", permissions=["change"])
    def prepare_approved(self, request, queryset):
        if not request.user.has_perm("radio.change_station") or not request.user.has_perm("radio.add_stream"):
            raise PermissionDenied
        prepared = 0
        with transaction.atomic():
            for candidate in queryset.select_for_update().order_by("pk"):
                url = candidate.resolved_url or candidate.url
                if candidate.review != "fluid" or candidate.reviewed_url != url:
                    continue
                station = candidate.station
                if station is None:
                    if self.possible_duplicates(candidate):
                        self.message_user(
                            request, f"{candidate.name}: collega la stazione esistente prima di preparare la bozza.",
                            messages.WARNING,
                        )
                        continue
                    if not request.user.has_perm("radio.add_station"):
                        raise PermissionDenied
                    station = Station.objects.create(
                        kind="web", name=candidate.name, country=candidate.country,
                        region=candidate.region, website=candidate.metadata.get("homepage", ""),
                        directory_only=True, source="Radio Browser", rights="Logo soggetto a revisione",
                    )
                    candidate.station = station
                    candidate.save(update_fields=["station"])
                codec = candidate.metadata.get("codec")
                bitrate = candidate.metadata.get("bitrate")
                existing = station.streams.order_by("priority", "pk").first()
                if existing and existing.url != url:
                    self.message_user(
                        request, f"{station.name}: scegli lo stream nelle bozze Stazioni.",
                        messages.WARNING,
                    )
                stream, _ = Stream.objects.get_or_create(
                    station=station, url=url, defaults=dict(
                        codec=codec[:40] if isinstance(codec, str) else "",
                        bitrate=bitrate if type(bitrate) is int and 0 < bitrate <= 1000000 else None,
                        priority=existing.priority + 1 if existing else 0,
                    ),
                )
                if stream.directory_approved_url != url:
                    stream.directory_approved_url=url
                    stream.save(update_fields=["directory_approved_url"])
                prepared += 1
        self.message_user(request, f"Bozze Web preparate: {prepared}. Rivedi il catalogo Esplora.")


site.register(AgcomRun, AgcomAdmin)
