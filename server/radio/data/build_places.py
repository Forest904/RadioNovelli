"""Generate the local Italian municipality index from the ISTAT XLSX."""

import csv
from pathlib import Path
import sys
import xml.etree.ElementTree as ET
import zipfile

from radio.agcom.geography import REGIONS


def municipalities(path):
    with zipfile.ZipFile(path) as book:
        strings = ["".join(el.itertext()) for el in ET.fromstring(book.read("xl/sharedStrings.xml"))]
        rows = ET.fromstring(book.read("xl/worksheets/sheet1.xml")).find("{*}sheetData")
        for row in rows[1:]:
            cells = {
                c.get("r").rstrip("0123456789"): strings[int(c[0].text)] if c.get("t") == "s" else c[0].text
                for c in row
                if len(c)
            }
            if cells.get("G"):
                yield cells["G"], cells["O"], REGIONS[cells["A"]][0]


if __name__ == "__main__":
    places = sorted(municipalities(sys.argv[1]))
    if len(places) < 7500:
        raise ValueError("Anagrafica incompleta")
    with Path(__file__).with_name("municipalities.csv").open("w", encoding="utf-8") as file:
        csv.writer(file, lineterminator="\n").writerows(places)
