"""Small reversible editorial patches against the active Web snapshot."""
from datetime import timedelta

from django.core import signing
from django.core.exceptions import ValidationError
from django.db import transaction
from django.utils import timezone

from .catalog import active_heads, catalog_lock, save_catalog_changes, snapshot_rows
from .editorial_v1 import LANGUAGES, VOCAB, split, valid_selection
from .models import EditorialEvent, Genre, Station

FIELDS = {"country": "Paese", "region": "Regione", "city": "Città", "language": "Lingua",
          "genre": "Genere", "coverage": "Copertura", "program_type": "Programmazione",
          "decade": "Decennio", "mood": "Atmosfera", "activity": "Attività"}
TRACKED = {**FIELDS, "name": "Nome", "aliases": "Alias"}
MULTI = {"genre", "language", "program_type", "decade", "mood", "activity"}


def genres():
    return {term.casefold(): g.name for g in Genre.objects.filter(active=True)
            for term in [g.name, *g.synonyms]}


def genre_options():
    return list(Genre.objects.filter(active=True).order_by("family", "name").values(
        "family", "name", "synonyms"))


def checked_genres(value, previous="", mapping=None):
    if mapping is None:
        mapping = genres()
    if not isinstance(value, (str, list)) or (isinstance(value, list) and not all(isinstance(v, str) for v in value)):
        raise ValidationError("Formato dei generi non valido.")
    allowed = set(split(previous))
    if any(v.casefold() not in mapping and v not in allowed for v in split(value)):
        raise ValidationError("Seleziona solo generi attivi. Per aggiungerne uno apri Generi musicali.")
    result = canonical(value, mapping)
    if len(result) > Station._meta.get_field("genre").max_length:
        raise ValidationError("I generi selezionati superano i 100 caratteri.")
    return result


def canonical(value, mapping):
    unique = {}
    for term in split(value):
        label = mapping.get(term.casefold(), term)
        unique.setdefault(label.casefold(), label)
    return ",".join(unique.values())


def record(user, action, changes):
    if changes:
        EditorialEvent.objects.create(operator=user.get_username(), action=action, changes=changes)


def difference(before, after):
    return {key: [before.get(key, [] if key in MULTI - {"genre", "language"} or key == "aliases" else ""),
                  after.get(key, [] if key in MULTI - {"genre", "language"} or key == "aliases" else "")]
            for key in TRACKED if before.get(key) != after.get(key) and (before.get(key) or after.get(key))}


def events():
    return EditorialEvent.objects.filter(created__gte=timezone.now() - timedelta(days=30)).order_by("-pk")


def replacement(row, key, mode, text, mapping):
    if key not in FIELDS:
        raise ValidationError("Campo non disponibile.")
    old = row.get(key)
    if key in MULTI:
        if mode not in ("add", "remove", "set"):
            raise ValidationError("Per questo campo scegli aggiungi, rimuovi o sostituisci.")
        current = split(old or "")
        incoming = split(text)
        if not incoming:
            raise ValidationError("Indica almeno un valore.")
        if key == "genre":
            current = split(canonical(current, mapping))
            incoming = split(checked_genres(incoming, mapping=mapping))
        if key == "language":
            incoming = [LANGUAGES.get(v.casefold(), v) for v in incoming]
        if mode == "remove":
            values = [v for v in current if v.casefold() not in {x.casefold() for x in incoming}]
        else:
            values = list(dict.fromkeys((current if mode == "add" else []) + incoming))
        return values if key in VOCAB else ",".join(values)
    if mode == "fill" and old:
        return old
    if mode == "clear":
        return ""
    if mode not in ("set", "fill") or not text:
        raise ValidationError("Indica un valore e scegli imposta, svuota o compila se mancante.")
    if key == "country":
        if len(text) != 2 or not text.isascii() or not text.isalpha():
            raise ValidationError("Indica il codice paese di due lettere.")
        return text.upper()
    return text


def plan(rows, selected, key, mode, text):
    if not selected or not selected <= rows.keys():
        raise ValidationError("Selezione vuota o non più disponibile.")
    changes = {}
    mapping = genres() if key == "genre" else {}
    for pk in sorted(selected):
        row = rows[pk]
        value = replacement(row, key, mode, text.strip(), mapping)
        limit = Station._meta.get_field(key).max_length
        if limit and len(value) > limit:
            raise ValidationError(f"{row['name']} · massimo {limit} caratteri.")
        if key in VOCAB and not valid_selection(key, value):
            raise ValidationError("Valore non previsto dal vocabolario.")
        delta = difference(row, {**row, key: value})
        if delta:
            changes[pk] = delta
    return changes


def restore_plan(event, rows):
    changes, conflicts = {}, 0
    for pk, fields in event.changes.items():
        for key, (old, new) in fields.items():
            if pk not in rows or (rows[pk].get(key) or None) != (new or None):
                conflicts += 1
            else:
                changes.setdefault(pk, {})[key] = [new, old]
    records = {str(s.pk): s for s in Station.objects.filter(pk__in=changes, kind="web")}
    for pk in list(changes):
        for key, (current, _) in list(changes[pk].items()):
            if pk not in records or (getattr(records[pk], key) or None) != (current or None):
                del changes[pk][key]
                conflicts += 1
        if not changes[pk]:
            del changes[pk]
    return changes, conflicts


def preview(user, changes, action):
    return signing.dumps([user.pk, action, changes], salt="editorial", compress=True)


@transaction.atomic
def apply(user, token):
    try:
        owner, action, changes = signing.loads(token, salt="editorial", max_age=900)
    except signing.BadSignature:
        raise ValidationError("Anteprima scaduta. Ripeti la selezione.")
    if user.pk != owner or not changes:
        raise ValidationError("Anteprima non valida.")
    catalog_lock()
    heads = active_heads()
    rows = {r["id"]: r for r in snapshot_rows(heads.get("web"))}
    stations = {str(s.pk): s for s in Station.objects.select_for_update().filter(kind="web", pk__in=changes)}
    changed = {}
    mapping = genres() if any("genre" in fields for fields in changes.values()) else {}
    for pk, delta in changes.items():
        station = stations.get(pk)
        if not station or pk not in rows:
            raise ValidationError("Stazione ritirata. Ripeti l’anteprima.")
        row = rows[pk].copy()
        for key, (old, new) in delta.items():
            if (row.get(key) or None) != (old or None) or (getattr(station, key) or None) != (old or None):
                raise ValidationError(f"{station.name} · dati cambiati o bozza diversa. Ripeti l’anteprima.")
            if key == "genre" and action != "Ripristino" and checked_genres(new, old, mapping) != new:
                raise ValidationError("I generi sono cambiati. Ripeti l’anteprima.")
            setattr(station, key, new)
            row[key] = new
        station.full_clean(exclude=[f.name for f in Station._meta.fields if f.name not in delta])
        station.save(update_fields=list(delta))
        changed[pk] = row
    save_catalog_changes(heads, {"web": changed})
    record(user, action, changes)
