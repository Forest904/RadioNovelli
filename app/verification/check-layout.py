"""Offline repository wiring audit. Check paths without executing device scripts."""
from pathlib import Path
import re
import subprocess
import sys
from urllib.parse import unquote

APP = Path(__file__).resolve().parents[1]
ROOT = APP.parent
errors = []
subprocess.run([sys.executable, APP / "verification/legacy_commands.py"], check=True)

# CMake and each standalone builder must refer to the same source tree.
reference = re.compile(r'(?<![\w/])((?:src/(?:core|services|platform|ui|application)|'
                       r'components|packaging|scripts|tests|verification)/[\w./-]+'
                       r'\.(?:[ch]|sh|py|json|lua|cmake|sh\.in))(?![\w.])')
for path in APP.rglob("*"):
    if not path.is_file() or path.suffix not in ('.h','.c','.py','.sh','.cmake','.txt'):
        continue
    for target in reference.findall(path.read_text(errors="surrogateescape")):
        if not (APP / target).is_file():
            errors.append(f"{path.relative_to(ROOT)} -> {target}")

for path in [ROOT/"AGENTS.md", ROOT/"README.md", *APP.rglob("*.md"),
             *(ROOT/"tools/prototype-ui").rglob("*.md"), *(ROOT/"docs").rglob("*.md")]:
    for link in re.findall(r'\]\((<[^>]+>|[^ )]+)',path.read_text(errors="surrogateescape")):
        name = unquote(link.strip("<>").split("#")[0])
        if not name or ":" in name:
            continue
        target = (path.parent / name).resolve()
        if target.is_relative_to(ROOT / "firmware"):
            continue
        if not target.exists():
            errors.append(f"{path.relative_to(ROOT)} -> {link}")
if errors:
    raise SystemExit("\n".join(sorted(set(errors))))
print("PASS application source references and local documentation links")
