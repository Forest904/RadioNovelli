from functools import wraps

from django.contrib.auth.decorators import login_required
from django.contrib.auth.password_validation import (
    CommonPasswordValidator,
    MinimumLengthValidator,
    NumericPasswordValidator,
    UserAttributeSimilarityValidator,
    validate_password,
)
from django.core.exceptions import PermissionDenied
from django.http import Http404
from django.shortcuts import redirect
from django.utils.crypto import salted_hmac
from django.views.decorators.cache import never_cache

from .models import OperatorPassword
from .roles import assigned_role, role

OPERATORS = {"staff", "admin"}


class PortalPasswordValidator:
    def validate(self, password, user=None):
        target_role = "user"
        if user is not None:
            # Django's createsuperuser validates against a temporary unsaved user.
            target_role = assigned_role(user) if user.pk else "admin"
        validate_for_role(password, user, target_role)

    def get_help_text(self):
        return "Almeno 8 caratteri. Staff e Admin devono rispettare la policy per operatori."


def validate_for_role(password, user, target_role):
    validators = [MinimumLengthValidator(16 if target_role in OPERATORS else 8)]
    if target_role in OPERATORS:
        validators.extend([
            CommonPasswordValidator(), NumericPasswordValidator(), UserAttributeSimilarityValidator(),
        ])
    validate_password(password, user, password_validators=validators)


def password_proof(user):
    return salted_hmac("radio.operator-password.v1", user.password, algorithm="sha256").hexdigest()


def password_pending(user):
    return role(user) in OPERATORS and not OperatorPassword.objects.filter(
        user=user, proof=password_proof(user)
    ).exists()


def confirm_operator_password(user):
    OperatorPassword.objects.update_or_create(user=user, defaults={"proof": password_proof(user)})


def operation(*allowed_roles):
    def decorate(view):
        @never_cache
        @login_required
        @wraps(view)
        def allowed(request, *args, **kwargs):
            if role(request.user) not in allowed_roles:
                raise PermissionDenied
            if password_pending(request.user):
                return redirect("portal_password")
            return view(request, *args, **kwargs)

        return allowed
    return decorate


def form_id(value):
    """Validate positive database keys before passing form data to the ORM."""
    if not value or len(value) > 19 or not value.isascii() or not value.isdecimal():
        raise Http404
    number = int(value)
    if not 0 < number < 2**63:
        raise Http404
    return number
