"""Editorial retirement by UUID from snapshot 02cbf0697ef425e4f80700199b83e76aee1d687369bef009011db15628da2000."""
from django.db import migrations

from ._web_snapshot import rewrite

RETIRED = {
    "04d75e0c-3406-41a9-ab12-199269a6e4c0",  # Radio Popolare Milano
    "0e74e1d9-b4b6-4143-ae3a-69dc1ac45736",  # Radio Venezia
    "24c13b56-d669-4127-98b3-b0b1c22b4676",  # Radio Rock 106.6
    "299b0c50-020b-4d9b-aefb-1e061ec3b237",  # Radio Napoli Doc
    "4f139d5b-b73f-4984-8649-b851e73a5078",  # Radio Company Reggaetown
    "52db2b4e-5f34-46e9-8703-9bd62df4be90",  # Radio Liscio
    "597b2a7d-c360-4f86-a207-9448047740f6",  # Lo spirito del Natale
    "63d08ff6-8534-496b-bfe6-5a9bb8db6134",  # Radio Indie International Network
    "8d6a83c2-f984-475d-8348-8e82af3cdf53",  # Radio Blackout Torino
    "a3aede65-2aba-412e-8d6c-92994c1a769a",  # Trance-Energy
    "c56a5909-0770-4188-9c69-073dab5e9a35",  # RDS relax
    "cfccfb63-9002-4171-a521-4fb5bc673df1",  # Radio Piterpan (HQ)
    "d0e46c3f-b043-41ef-add3-b9dd9526c55b",  # Meravigliosa Christmas
    "e71e8076-44b3-47a8-a44c-29f1444fe1e1",  # NETTUNO BOLOGNA UNO
}


def retire(apps, editor):
    rewrite(apps, editor, lambda rows: [row for row in rows if row["id"] not in RETIRED])


class Migration(migrations.Migration):
    dependencies = [("radio", "0022_stream_analysis")]
    operations = [migrations.RunPython(retire, migrations.RunPython.noop)]
