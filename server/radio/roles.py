STAFF_GROUP = "Radio4G Staff"


def assigned_role(user):
    if user.is_superuser:
        return "admin"
    if user.is_staff and user.groups.filter(name=STAFF_GROUP).exists():
        return "staff"
    return "user"


def role(user):
    if user.is_authenticated and user.is_active:
        return assigned_role(user)
    return None
