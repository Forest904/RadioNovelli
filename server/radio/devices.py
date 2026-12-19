import hashlib
import secrets

from .models import Device, Publication


def issue_device(name=""):
    token = secrets.token_urlsafe(32)
    device = Device.objects.create(digest=hashlib.sha256(token.encode()).hexdigest(), name=name)
    return device, token


def release_offer(model, running, cohort):
    releases = Publication.objects.filter(
        kind="release", active=True, model=model
    ).exclude(version=running).order_by("-pk")
    return next((
        release for release in releases.iterator()
        if running in release.compatible_apps
        and (release.rollout_percent == 100 or cohort < release.rollout_percent)
    ), None)
