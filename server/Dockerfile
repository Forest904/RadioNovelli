FROM python:3.12-slim-bookworm AS server-base

ENV PYTHONDONTWRITEBYTECODE=1 PYTHONUNBUFFERED=1 RADIONOVELLI_BUILD_ROOT=/var/lib/radio4g
RUN apt-get update && apt-get install -y --no-install-recommends ca-certificates curl ffmpeg \
    && rm -rf /var/lib/apt/lists/* \
    && groupadd --system radio && useradd --system --gid radio radio \
    && install -d -o radio -g radio /var/lib/radio4g/server /var/lib/radio4g-static

WORKDIR /app
COPY requirements.txt .
RUN pip install --no-cache-dir -r requirements.txt
COPY manage.py .
COPY radio/ radio/
COPY staging/ staging/
USER radio

FROM server-base AS agcom
USER root
ENV PLAYWRIGHT_BROWSERS_PATH=/ms-playwright
COPY requirements-agcom.txt .
RUN apt-get update && apt-get install -y --no-install-recommends libatomic1 \
    && pip install --no-cache-dir -r requirements-agcom.txt \
    && python -m playwright install --with-deps chromium --only-shell \
    && rm -rf /var/lib/apt/lists/*
USER radio

FROM server-base AS web
