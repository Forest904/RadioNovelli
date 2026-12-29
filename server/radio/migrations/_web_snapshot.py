"""Publish only the transformed rows from the active artifact, never draft edits."""
import hashlib
import json

from radio.catalog_payload import snapshot_bytes, validate_assets


def rewrite(apps, editor, transform):
    db = editor.connection
    if db.vendor == "postgresql":
        with db.cursor() as cursor:
            for key in (870001, 870002):
                cursor.execute("SELECT pg_advisory_xact_lock(%s)", [key])
    heads = apps.get_model("radio", "CatalogHead").objects.using(db.alias)
    artifacts = apps.get_model("radio", "Artifact").objects.using(db.alias)
    web = heads.select_related("artifact").filter(pk="web").first()
    if not web:
        return
    original = json.loads(bytes(web.artifact.content))["stations"]
    rows = transform(original)
    if rows == original:
        return
    body = snapshot_bytes("web", rows)
    snapshots = [(body, rows)]
    fm = heads.select_related("artifact").filter(pk="fm").first()
    if fm:
        content = bytes(fm.artifact.content)
        snapshots.append((content, json.loads(content)["stations"]))
    validate_assets(snapshots)
    digest = hashlib.sha256(body).hexdigest()
    artifacts.get_or_create(pk=digest, defaults={"content": body, "mime": "application/json"})
    heads.update_or_create(pk="web", defaults={"artifact_id": digest})
