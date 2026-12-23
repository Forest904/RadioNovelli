"""Embed the offline scripts and the shared mpv output settings."""
import json
from pathlib import Path
import sys
import re

app = Path(__file__).resolve().parents[1]
args = json.loads((app / "config/mpv-output.json").read_text())
lines = ["#define VIDEO_OUTPUT_ARGS " + ", ".join(map(json.dumps, args)),
         f"#define VIDEO_OUTPUT_COUNT {len(args)}"]
for symbol, asset in (("video_controls", "video_controls.lua"), ("dvd_title_script", "dvd_title.py")):
    lines.append(f"static const char {symbol}[] =")
    if symbol == "video_controls":
        layout = (app / "src/ui/video/layout.h").read_text()
        for key, value in re.findall(r"^#define (VIDEO_\w+) (\d+)$", layout, re.M):
            lines.append(json.dumps(f"local {key} = {value}\n"))
    lines.extend(json.dumps(line) for line in (app / "src/platform" / asset).read_text().splitlines(True))
    lines.append(";")
Path(sys.argv[1]).write_text("\n".join(lines) + "\n")
