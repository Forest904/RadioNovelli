#!/usr/bin/env python3
"""Compatibility entrypoint. The implementation lives in app/."""
from pathlib import Path
import runpy
import sys
_target = (Path(__file__).resolve().parent / "../../../../app/packaging/persistent/releases/package_storage_bridge.py").resolve()
sys.path.insert(0, str(_target.parent))
try:
    globals().update(runpy.run_path(str(_target), run_name=__name__))
finally:
    sys.path.remove(str(_target.parent))
