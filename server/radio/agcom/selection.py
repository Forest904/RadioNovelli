"""Editorial candidates from validated, archived AGCOM exports."""
from .geography import REGIONS, area_name


def broadcast_name(details):
    return details.get("station") or details.get("bouquet", "")


def station_fields(item, plant):
    return {
        "kind": "fm",
        "name": broadcast_name(plant["details"])[:180],
        "country": "IT",
        "region": REGIONS[plant["region"]][0],
        "frequencies_khz": [plant["frequency_khz"]],
        "source": (
            f"Catasto pubblico AGCOM · {plant['plant_id']} · "
            f"{area_name(plant['region'], plant['province'])} · {item.run.snapshot_date.isoformat()}"
        ),
        "rights": "Dati tecnici dichiarati nel Catasto pubblico AGCOM.",
    }


def transmitter_reference(item, plant):
    return {**plant, "snapshot_date": item.run.snapshot_date.isoformat()}
