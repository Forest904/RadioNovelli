from .roles import role


def portal(request):
    return {"portal_role": role(request.user)}
