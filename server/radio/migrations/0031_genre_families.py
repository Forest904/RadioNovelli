"""Extend the shared vocabulary without replacing staff names or synonyms."""
from django.db import migrations, models

from ._web_snapshot import rewrite


FAMILIES = {
    "Pop": "Pop|Indie Pop|Synth Pop|Dance Pop|K-Pop|J-Pop|Pop Rock",
    "Rock": "Rock|Classic Rock|Alternative Rock|Indie Rock|Hard Rock|Progressive Rock|Punk Rock|Grunge|New Wave|Rock & Roll|Rockabilly",
    "Metal": "Metal|Heavy Metal|Power Metal|Death Metal|Metalcore",
    "Elettronica": "Elettronica|Techno|Trance|Drum & Bass|Dubstep|EDM|Electro",
    "Dance e House": "Dance|House|Deep House|Tech House|Eurodance|Progressive House",
    "Hip Hop": "Hip Hop|Rap|Trap|Drill",
    "Soul e R&B": "Soul|R&B|Neo Soul|Funk|Motown",
    "Jazz e Blues": "Jazz|Smooth Jazz|Swing|Bebop|Blues|Jazz Fusion",
    "Classica": "Classica|Opera|Sinfonica|Barocca|Pianoforte|Classical Crossover",
    "Musica italiana": "Musica italiana|Cantautorato|Liscio|Neomelodica|Pop italiano",
    "Latina": "Latina|Salsa|Bachata|Reggaeton|Merengue|Bossa Nova",
    "Reggae": "Reggae|Ska|Dub|Dancehall",
    "Country e Folk": "Country|Bluegrass|Folk|Americana",
    "Ambient": "Ambient|Chillout|Lounge|Downtempo|Lo-Fi|Easy Listening",
    "Disco": "Disco|Italo Disco|Nu Disco",
    "World Music": "World Music|Afrobeat|Musica etnica",
    "Altri generi": "Colonne sonore|Gospel|Musical|New Age|Oldies",
}
ALIASES = {
    "Rock & Roll": ["Rock and Roll", "Rock 'n' Roll"],
    "Cantautorato": ["Cantautori"], "Pop italiano": ["Italian Pop"],
    "Synth Pop": ["Synthpop", "Synth-pop"], "K-Pop": ["Kpop"], "J-Pop": ["Jpop"],
    "Alternative Rock": ["Alt Rock"], "Progressive Rock": ["Prog Rock"],
    "Drum & Bass": ["Drum and Bass", "DnB"], "Chillout": ["Chill Out", "Chill-out"],
    "Lo-Fi": ["Lofi", "Lo Fi"], "Italo Disco": ["Italodisco"],
    "Latina": ["Latin", "Latin Music"], "Reggaeton": ["Reggaetón"],
    "Pianoforte": ["Piano"], "Barocca": ["Baroque"], "Sinfonica": ["Symphonic"],
    "EDM": ["Electronic Dance Music"], "Elettronica": ["Electronica"],
}


def extend(apps, editor):
    db = editor.connection.alias
    genres = apps.get_model("radio", "Genre").objects.using(db)
    stations = apps.get_model("radio", "Station").objects.using(db).filter(kind="web")
    sources = apps.get_model("radio", "DirectoryStation").objects.using(db)
    reserved = {term.casefold(): g for g in genres.all() for term in [g.name, *g.synonyms]}
    for family, names in FAMILIES.items():
        for name in names.split("|"):
            genre = reserved.get(name.casefold())
            if genre and genre.name.casefold() != name.casefold():
                continue
            if not genre:
                genre = genres.create(name=name, family=family)
                reserved[name.casefold()] = genre
            genre.family = family
            for alias in ALIASES.get(name, []):
                if alias.casefold() not in reserved:
                    genre.synonyms.append(alias)
                    reserved[alias.casefold()] = genre
            genre.save(using=db, update_fields=["family", "synonyms"])

    def normalize(old):
        labels = {}
        for term in old.split(","):
            term = term.strip()
            if term:
                match = reserved.get(term.casefold())
                label = match.name if match and match.active else term
                labels.setdefault(label.casefold(), label)
        value = ",".join(labels.values())
        return value if len(value) <= 100 else old

    def convert(rows):
        result = []
        for row in rows:
            old = row.get("genre", "")
            new = normalize(old)
            if old and len(new) <= 100 and sources.filter(station_id=row["id"]).exists():
                # Earlier snapshots could inherit tags from the directory.
                stations.filter(pk=row["id"], genre="").update(genre=new)
            result.append(dict(row, genre=new) if new != old else row)
        return result

    rewrite(apps, editor, convert)
    for old in list(stations.values_list("genre", flat=True).distinct()):
        new = normalize(old)
        if new != old:
            stations.filter(genre=old).update(genre=new)


class Migration(migrations.Migration):
    dependencies = [("radio", "0030_web_issues")]
    operations = [
        migrations.AddField(model_name="genre", name="family",
                            field=models.CharField(default="Altri generi", max_length=60)),
        migrations.RunPython(extend, migrations.RunPython.noop),
    ]
