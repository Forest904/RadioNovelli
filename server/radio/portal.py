from django.contrib.auth import get_user_model, views as auth
from django.contrib.auth.decorators import login_required
from django.contrib.auth.forms import PasswordChangeForm
from django.core.exceptions import ValidationError
from django.db import transaction
from django.urls import reverse_lazy
from django.shortcuts import redirect, render
from django.views.decorators.http import require_GET

from .access import OPERATORS, confirm_operator_password, password_pending
from .roles import role
from .models import WebIssue
from .editorial_v1 import VOCAB


@require_GET
def home(request, favorites_view=False):
    groups = [
        ("Provenienza", [("country", "Paese"), ("region", "Regione"), ("city", "Città"),
                         ("language", "Lingua"), ("coverage", "Copertura")]),
        ("Programmazione", [("program_type", "Tipologia"), ("genre", "Genere"), ("decade", "Decennio")]),
        ("Esperienza di ascolto", [("mood", "Atmosfera"), ("activity", "Attività")]),
        ("Caratteristiche tecniche", [("codec", "Formato"), ("bitrate_band", "Bitrate dichiarato")]),
    ]
    labels = dict(VOCAB, bitrate_band={
        "low": "Fino a 64 kbps", "medium": "65–127 kbps", "standard": "128–191 kbps",
        "high": "192–255 kbps", "very_high": "Da 256 kbps",
    })
    return render(request, "portal/home.html", {
        "favorites_view": favorites_view, "categories": WebIssue.CATEGORIES.items(), "groups": groups, "labels": labels,
    })


@login_required
@require_GET
def account(request):
    return render(request, "portal/account.html", {"password_pending": password_pending(request.user)})


class PortalPasswordForm(PasswordChangeForm):
    def clean_new_password2(self):
        new_password = self.cleaned_data.get("new_password2")
        if new_password and role(self.user) in OPERATORS and self.user.check_password(new_password):
            raise ValidationError("Scegli una password diversa da quella attuale.")
        return new_password


class PortalPasswordChange(auth.PasswordChangeView):
    form_class = PortalPasswordForm
    template_name = "portal/password.html"
    success_url = reverse_lazy("portal_password_done")

    def get_context_data(self, **kwargs):
        return super().get_context_data(password_pending=password_pending(self.request.user), **kwargs)

    @transaction.atomic
    def post(self, request, *args, **kwargs):
        user = get_user_model().objects.select_for_update().get(pk=request.user.pk)
        if not user.is_active:
            return redirect("portal_login")
        request.user = user
        return super().post(request, *args, **kwargs)

    def form_valid(self, form):
        response = super().form_valid(form)
        if role(self.request.user) in OPERATORS:
            confirm_operator_password(self.request.user)
        return response
