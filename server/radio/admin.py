import base64
from io import BytesIO

from django import forms
from django.contrib import admin, messages
from django.core import signing
from django.core.exceptions import PermissionDenied, ValidationError
from django.http import Http404
from django.shortcuts import redirect
from django.template.response import TemplateResponse
from django.urls import path, reverse
from django.utils.html import format_html
from django_otp.admin import OTPAdminSite
from PIL import Image

from .catalog import activate, prepare, review
from .models import Artifact, Device, Publication, Station, Stream

site = OTPAdminSite(name="radio_admin")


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
    if queryset.count() != 1 or queryset.first().kind not in ("fm", "web"):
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
        if kind not in ("fm", "web"):
            raise Http404
        try:
            if request.method == "POST":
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
                    token=token,
                ),
            )
        except (signing.BadSignature, ValidationError) as exc:
            self.message_user(request, str(exc), messages.ERROR)
            return redirect(reverse("radio_admin:radio_station_changelist"))

    search_fields = ("name",)


class PublicationAdmin(admin.ModelAdmin):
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
site.register(Device)
