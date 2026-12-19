STAFF_GROUP = "Radio4G Staff"


def role(user):
    if not user.is_authenticated or not user.is_active:
        return None
    if user.is_superuser:
        return "admin"
    if user.is_staff and user.groups.filter(name=STAFF_GROUP).exists():
        return "staff"
    return "user"
