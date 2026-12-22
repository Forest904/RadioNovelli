"""Generate or check the compatibility launchers. No symlinks or copied logic."""
import argparse
import json
import os
from pathlib import Path

APP = Path(__file__).resolve().parents[1]
LEGACY = APP.parent / "tools/prototype-ui"


def launcher(entry, target):
    relative = Path(os.path.relpath(target, entry.parent)).as_posix()
    if entry.suffix == ".py":
        return f'''#!/usr/bin/env python3
"""Compatibility entrypoint. The implementation lives in app/."""
from pathlib import Path
import runpy
import sys
_target = (Path(__file__).resolve().parent / "{relative}").resolve()
sys.path.insert(0, str(_target.parent))
try:
    globals().update(runpy.run_path(str(_target), run_name=__name__))
finally:
    sys.path.remove(str(_target.parent))
'''
    if entry.suffix == ".ps1":
        signature = target.read_text().split("$ErrorActionPreference", 1)[0]
        if not signature.startswith("param(") or not signature.rstrip().endswith(")"):
            raise ValueError(f"Unknown PowerShell parameters in {target}")
        return signature + f"& (Join-Path $PSScriptRoot '{relative}') @PSBoundParameters\nexit $LASTEXITCODE\n"
    interpreter = 'sh' if target.read_bytes().startswith(b'#!/bin/sh') else 'bash'
    return f'#!/bin/sh\nexec {interpreter} "$(dirname -- "$0")/{relative}" "$@"\n'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--write", action="store_true")
    args = parser.parse_args()
    commands = json.loads(Path(__file__).with_name("legacy-commands.json").read_text())
    for name, path in commands.items():
        target = APP / path
        entry = LEGACY / name
        if not target.is_file() or not target.resolve().is_relative_to(APP):
            parser.error(f"Missing target {target}")
        if entry.is_symlink() or not entry.resolve().is_relative_to(LEGACY):
            parser.error(f"Invalid legacy path {entry}")
        expected = launcher(entry, target)
        if args.write:
            entry.parent.mkdir(parents=True, exist_ok=True)
            entry.write_text(expected, newline="\n")
            entry.chmod(target.stat().st_mode & 0o777)
        if not entry.is_file() or entry.read_text() != expected:
            parser.error(f"Stale launcher {entry}")
    print(f"PASS {len(commands)} legacy commands")


if __name__ == "__main__":
    main()
