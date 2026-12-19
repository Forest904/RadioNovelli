import os
from pathlib import Path

STATE = Path(os.environ["RADIONOVELLI_BUILD_ROOT"]) / "server"
STATE.mkdir(exist_ok=True, parents=True)
SECRET_KEY = os.environ["RADIO_SECRET_KEY"]
ALLOWED_HOSTS = os.getenv("RADIO_HOSTS", "localhost,127.0.0.1").split(",")
ROOT_URLCONF = "radio.urls"
INSTALLED_APPS = [
    "django.contrib.admin",
    "django.contrib.auth",
    "django.contrib.contenttypes",
    "django.contrib.sessions",
    "django.contrib.messages",
    "django.contrib.staticfiles",
    "django_otp",
    "django_otp.plugins.otp_totp",
    "radio",
]
MIDDLEWARE = [
    "radio.observability.request_metrics",
    "django.middleware.security.SecurityMiddleware",
    "django.contrib.sessions.middleware.SessionMiddleware",
    "django.middleware.common.CommonMiddleware",
    "django.middleware.csrf.CsrfViewMiddleware",
    "django.contrib.auth.middleware.AuthenticationMiddleware",
    "django_otp.middleware.OTPMiddleware",
    "django.contrib.messages.middleware.MessageMiddleware",
    "django.middleware.clickjacking.XFrameOptionsMiddleware",
]
TEMPLATES = [
    {
        "BACKEND": "django.template.backends.django.DjangoTemplates",
        "APP_DIRS": True,
        "OPTIONS": {
            "context_processors": [
                "django.template.context_processors.request",
                "django.contrib.auth.context_processors.auth",
                "django.contrib.messages.context_processors.messages",
            ]
        },
    }
]
DATABASES = {
    "default": {
        "ENGINE": "django.db.backends.postgresql",
        "NAME": os.getenv("PGDATABASE", "radio"),
    }
}
if os.getenv("RADIO_LOCAL_SQLITE") == "1":
    DATABASES["default"] = {
        "ENGINE": "django.db.backends.sqlite3",
        "NAME": STATE / "local.sqlite3",
    }
USE_TZ = True
STATIC_URL = "/static/"
STATIC_ROOT = Path(os.getenv("RADIO_STATIC_ROOT", STATE / "static"))
SESSION_COOKIE_SECURE = CSRF_COOKIE_SECURE = os.getenv("RADIO_LOCAL_SQLITE") != "1"
if os.getenv("RADIO_BEHIND_HTTPS_PROXY") == "1":
    SECURE_PROXY_SSL_HEADER = ("HTTP_X_FORWARDED_PROTO", "https")
DEFAULT_AUTO_FIELD = "django.db.models.BigAutoField"
DATA_UPLOAD_MAX_MEMORY_SIZE = 716800

LOGGING = {
    "version": 1,
    "disable_existing_loggers": False,
    "handlers": {"operations": {"class": "logging.StreamHandler"}},
    "loggers": {
        "radio.operations": {
            "handlers": ["operations"],
            "level": "INFO",
            "propagate": False,
        }
    },
}

# An operator installs a profile only after verifying the public portal in staging.
AGCOM_PROFILE = os.getenv("RADIO_AGCOM_PROFILE", "")


AUDD_API_TOKEN = os.getenv("AUDD_API_TOKEN", "").strip()
AUDD_MAX_ATTEMPTS = int(os.getenv("AUDD_MAX_ATTEMPTS", "300"))
LOGIN_URL = "portal_login"


AUTH_PASSWORD_VALIDATORS = [
    {"NAME": f"django.contrib.auth.password_validation.{validator}"}
    for validator in (
        "UserAttributeSimilarityValidator",
        "MinimumLengthValidator",
        "CommonPasswordValidator",
        "NumericPasswordValidator",
    )
]
