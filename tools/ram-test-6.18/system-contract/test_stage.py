#!/usr/bin/env python3
"""Reuse real-filesystem staging fault harness with the explicit new current hash."""
import importlib.util
import json
from pathlib import Path
import sys
import unittest

bundle = Path(sys.argv[1]).resolve()
source = Path(__file__).resolve().parents[1] / 'corrective-r07/test_stage.py'
spec = importlib.util.spec_from_file_location('system_stage_fixture', source)
module = importlib.util.module_from_spec(spec)
# The historical fixture consumes argv[1] on import. Its original constants and
# golden files remain unchanged; this session supplies current from the bundle.
spec.loader.exec_module(module)
module.CURRENT = json.loads((bundle / 'target.json').read_text())['previous_app_sha256']
suite = unittest.defaultTestLoader.loadTestsFromTestCase(module.Stage)
result = unittest.TextTestRunner(verbosity=2).run(suite)
sys.exit(0 if result.wasSuccessful() else 1)
