"""Decode an original Catasto export. Browser code does not read result rows."""
import re
import struct
import unicodedata
from decimal import Decimal, InvalidOperation
from io import StringIO

import xlrd
from xlrd.compdoc import CompDocError

from .geography import PROVINCES

MAX_BYTES = 16 * 1024 * 1024
MAX_COUNT = 65535

# Keep the synthetic/older headings and the headings from the public FM XLS.
# Unknown layouts must fail closed.
HEADINGS = {
    "id": {"id impianto"},
    "type": {"tipo", "tipo impianto"},
    "province": {"prov", "provincia"},
    "frequency": {"frequenza", "frequenza mhz", "frequenza (mhz)", "freq. centrale/portante"},
    "operator": {"operatore", "titolare"},
    "station": {"emittente", "denominazione emittente"},
    "site": {"sito", "ubicazione"},
    "municipality": {"comune"},
    "lat": {"lat", "latitudine"},
    "lon": {"long", "lon", "longitudine"},
    "bouquet": {"bouquet"},
    "altitude": {"altitudine"},
    "erp_max_h": {"erp max h"},
    "erp_max_v": {"erp max v"},
}
REQUIRED = {"id", "type", "province", "frequency"}
FM_VALUES = {"fm", "radio analogico", "radio analogico (fm)", "radiofonico analogico"}


class InvalidExport(ValueError):
    pass


class CountMismatch(InvalidExport):
    pass


def cell_text(value):
    if isinstance(value, float) and value.is_integer():
        value = int(value)
    return " ".join(unicodedata.normalize("NFC", str(value)).split())


def frequency_khz(value):
    if not re.fullmatch(r"[0-9]{2,3}(?:[.,][0-9]{1,9})?", value):
        raise InvalidExport("frequenza in MHz non valida")
    khz = Decimal(value.replace(",", ".")).scaleb(3)
    if khz != khz.to_integral_value() or not 87500 <= khz <= 108000:
        raise InvalidExport("frequenza FM fuori banda o con frazioni di kHz")
    return int(khz)


def coordinate(value, directions, bound):
    dms = re.fullmatch(rf"(\d{{1,3}})([{directions}])(\d{{2}})(\d{{2}})", value.upper())
    try:
        if dms:
            degrees, direction, minutes, seconds = dms.groups()
            if int(minutes) >= 60 or int(seconds) >= 60:
                raise InvalidExport("coordinate WGS84 non valide")
            number = Decimal(degrees) + Decimal(minutes) / 60 + Decimal(seconds) / 3600
            if direction in "SW":
                number = -number
        else:
            if not re.fullmatch(r"[+-]?\d+(?:[.,]\d+)?", value):
                raise InvalidExport("coordinate WGS84 non valide")
            number = Decimal(value.replace(",", "."))
        if not -bound <= number <= bound:
            raise InvalidExport("coordinate WGS84 fuori intervallo")
        return float(number.quantize(Decimal("0.0000001"))) or 0.0
    except InvalidOperation as exc:
        raise InvalidExport("coordinate WGS84 non valide") from exc


def parse(content, region, province, expected_count):
    if not 0 <= expected_count <= MAX_COUNT:
        raise InvalidExport("Conteggio atteso fuori intervallo")
    if region not in PROVINCES or (province and province not in PROVINCES[region]):
        raise InvalidExport("Area geografica sconosciuta")
    if not content and expected_count == 0:
        return {}
    if not content or len(content) > MAX_BYTES:
        raise InvalidExport("Dimensione XLS non valida")
    try:
        with xlrd.open_workbook(file_contents=content, on_demand=True, logfile=StringIO()) as book:
            if book.nsheets != 1:
                raise InvalidExport("L’export deve contenere un solo foglio")
            rows = parse_sheet(book.sheet_by_index(0), region, province)
    except InvalidExport:
        raise
    except (xlrd.XLRDError, CompDocError, OSError, ValueError, IndexError, EOFError, struct.error) as exc:
        raise InvalidExport("File XLS BIFF non leggibile") from exc
    if len(rows) != expected_count:
        raise CountMismatch(f"Attesi {expected_count} impianti, letti {len(rows)}")
    return rows


def parse_sheet(sheet, region, province):
    if not 1 <= sheet.nrows <= MAX_COUNT + 1:
        raise InvalidExport("Numero di righe XLS non valido")
    headers = [cell_text(value).casefold().rstrip(".") for value in sheet.row_values(0)]
    columns = {}
    for key, aliases in HEADINGS.items():
        matches = [index for index, value in enumerate(headers) if value in aliases]
        if len(matches) > 1:
            raise InvalidExport(f"Colonna ambigua: {key}")
        if matches:
            columns[key] = matches[0]
    if REQUIRED - columns.keys():
        raise InvalidExport("Colonne mancanti: " + ", ".join(sorted(REQUIRED - columns.keys())))
    plants = {}
    for index in range(1, sheet.nrows):
        cells = sheet.row_values(index)
        if not any(cell_text(value) for value in cells):
            continue
        values = {key: cell_text(cells[column]) for key, column in columns.items()}
        try:
            plant_id = values.pop("id").upper()
            if not re.fullmatch(r"[A-Z0-9][A-Z0-9._/-]{0,99}", plant_id):
                raise InvalidExport("ID impianto non valido")
            if values.pop("type").casefold() not in FM_VALUES:
                raise InvalidExport("impianto non FM")
            row_province = values.pop("province").upper()
            if row_province not in PROVINCES[region] or (province and row_province != province):
                raise InvalidExport("provincia fuori dall’area dichiarata")
            khz = frequency_khz(values.pop("frequency"))
            lat = values.pop("lat", "")
            lon = values.pop("lon", "")
            if bool(lat) != bool(lon):
                raise InvalidExport("coppia di coordinate incompleta")
            details = {key: value for key, value in values.items() if value}
            if lat:
                details.update(latitude=coordinate(lat, "NS", 90), longitude=coordinate(lon, "EW", 180))
            row = dict(plant_id=plant_id, region=region, province=row_province, frequency_khz=khz, details=details)
            if plant_id in plants and plants[plant_id] != row:
                raise InvalidExport(f"dati discordanti per l’impianto {plant_id}")
            plants[plant_id] = row
        except InvalidExport as exc:
            raise InvalidExport(f"Riga {index + 1}: {exc}") from exc
    return plants
