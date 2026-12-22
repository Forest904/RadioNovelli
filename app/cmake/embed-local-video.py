"""Embed the offline scripts and the Browser's validated mpv output settings."""
import json
from pathlib import Path
import runpy
import sys

app = Path(__file__).resolve().parents[1]
args = runpy.run_path(str(app / "components/browser/video_player.py"))["VIDEO_OUTPUT_ARGS"]
lines = ["#define VIDEO_OUTPUT_ARGS " + ", ".join(map(json.dumps, args)),
         f"#define VIDEO_OUTPUT_COUNT {len(args)}"]
for symbol, asset in (("video_controls", "video_controls.lua"), ("dvd_title_script", "dvd_title.py")):
    lines.append(f"static const char {symbol}[] =")
    lines.extend(json.dumps(line) for line in (app / "src/platform" / asset).read_text().splitlines(True))
    lines.append(";")
Path(sys.argv[1]).write_text("\n".join(lines) + "\n")
