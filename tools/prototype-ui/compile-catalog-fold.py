"""Generate the publisher's Unicode casefold and split-whitespace mappings."""
from pathlib import Path
import sys

rows = []
for cp in range(0x110000):
    ch = chr(cp)
    folded = " " if ch.isspace() else ch.casefold()
    if folded != ch:
        encoded = ", ".join(str(b) for b in folded.encode("utf-8"))
        rows.append(f"    {{{cp}, {{{encoded}}}}},\n")
Path(sys.argv[1]).write_text("".join(rows))
