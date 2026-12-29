from .roles import role


def portal(request):
    context = {"portal_role": role(request.user)}
    if context["portal_role"] in ("staff", "admin") and request.path.startswith("/operazioni/"):
        from .models import WebIssue
        context["open_issues"] = WebIssue.objects.filter(closed=None).count()
    return context
