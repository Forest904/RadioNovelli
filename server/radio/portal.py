from django.contrib.auth.decorators import login_required
from django.shortcuts import render
from django.views.decorators.http import require_GET

from .roles import role


@require_GET
def home(request):
    return render(request, "portal/home.html")


@login_required
@require_GET
def account(request):
    return render(request, "portal/account.html", {"portal_role": role(request.user)})
