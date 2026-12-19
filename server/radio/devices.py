import hashlib
import secrets

from .models import Device


def issue_device():
    token = secrets.token_urlsafe(32)
    device = Device.objects.create(digest=hashlib.sha256(token.encode()).hexdigest())
    return device, token
