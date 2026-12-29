"""Stable Web taxonomy and conservative mapping used by migration 0025."""
VOCAB = {
    "program_type": {
        "music": "Musicale", "general": "Generalista", "news": "Informazione",
        "sport": "Sport", "talk": "Talk radio", "culture": "Cultura",
        "entertainment": "Intrattenimento", "religion": "Religiosa",
        "family": "Bambini e famiglie", "theme": "Tematica",
    },
    "decade": {
        "1950": "Anni ’50 e precedenti", "1960": "Anni ’60", "1970": "Anni ’70",
        "1980": "Anni ’80", "1990": "Anni ’90", "2000": "Anni 2000",
        "2010": "Anni 2010", "2020": "Anni 2020", "current": "Successi del momento",
    },
    "coverage": {
        "local": "Locale", "regional": "Regionale", "multi": "Interregionale",
        "national": "Nazionale", "international": "Internazionale",
    },
    "mood": {
        "calm": "Rilassante", "energetic": "Energica", "romantic": "Romantica",
        "happy": "Allegra", "nostalgic": "Nostalgica", "elegant": "Elegante",
        "festive": "Festosa", "meditative": "Meditativa", "christmas": "Natalizia",
    },
    "activity": {
        "relax": "Relax", "travel": "Viaggio", "work": "Lavoro", "study": "Studio e concentrazione",
        "exercise": "Allenamento", "party": "Festa", "morning": "Risveglio",
        "meal": "Pranzo e cena", "sleep": "Sonno", "news": "Aggiornamento e notizie",
    },
}
LANGUAGES = {"italian": "Italiano", "it": "Italiano", "english": "Inglese",
             "en": "Inglese", "spanish": "Spagnolo", "es": "Spagnolo"}
GENRES = {"electronic": "Elettronica", "elettronica": "Elettronica",
          "pop music": "Pop", "pop": "Pop", "musica italiana": "Musica italiana"}
TAGS = {
    "news": ("program_type", "news"), "informazione": ("program_type", "news"),
    "sport": ("program_type", "sport"), "talk": ("program_type", "talk"),
    "intrattenimento": ("program_type", "entertainment"), "music non stop": ("program_type", "music"),
    "christmas": ("mood", "christmas"), "christmas music": ("mood", "christmas"),
    "relax": ("activity", "relax"),
}
for year in range(1950, 2030, 10):
    short = str(year)[2:] if year < 2000 else str(year)
    for tag in (f"anni {short}", f"{year}s", f"{short}s"):
        TAGS[tag] = ("decade", str(year))

ARTISTS = {"rolling stones", "ligabue", "franco battiato", "queen", "michael jackson", "elisa",
           "roger waters", "pink floyd", "zucchero", "coldplay", "pino daniele", "george michael",
           "vasco rossi", "tiziano ferro", "jovanotti"}
PLACES = {"milano", "cagliari", "firenze", "palermo", "roma", "padova", "carpi"}


def valid_selection(key, value):
    if key == "coverage":
        return isinstance(value, str) and (not value or value in VOCAB[key])
    return (isinstance(value, list) and all(isinstance(item, str) and item in VOCAB[key] for item in value)
            and len(set(value)) == len(value))


def split(value):
    return [s.strip() for s in (value if isinstance(value, list) else value.split(",")) if s.strip()]


def normalize(row):
    result = dict(row)
    languages = [LANGUAGES.get(s.casefold(), s) for s in split(row.get("language", ""))]
    result["language"] = ",".join(dict.fromkeys(languages))
    tags = split(row.get("genre", ""))
    keys = {s.casefold() for s in tags}
    genres = {}
    aliases = list(row.get("aliases", []))
    for raw in tags:
        key = raw.casefold()
        if key in TAGS:
            field, code = TAGS[key]
            result[field] = list(dict.fromkeys([*result.get(field, []), code]))
        elif key == "nazionali":
            result["coverage"] = result.get("coverage") or "national"
        elif key in ("per artista", "per località", "per decennio"):
            continue
        elif "per artista" in keys and key in ARTISTS:
            if key not in row["name"].casefold() and key not in {a.casefold() for a in aliases}:
                aliases.append(raw.title())
        elif "per località" in keys and key in PLACES:
            continue
        else:
            label = GENRES.get(key, raw)
            genres.setdefault(label.casefold(), label)
    result["genre"] = ",".join(genres.values())
    if aliases:
        result["aliases"] = aliases
    return result
