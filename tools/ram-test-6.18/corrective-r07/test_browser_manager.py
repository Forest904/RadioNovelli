#!/usr/bin/env python3
"""Restored Browser guards block update/halt before storage mutations."""
import hashlib
import importlib.util
from pathlib import Path

app=Path(__file__).resolve().parents[2]/'prototype-ui'
spec=importlib.util.spec_from_file_location('persistent_tests',app/'tests/persistent_test.py')
module=importlib.util.module_from_spec(spec); spec.loader.exec_module(module)
for fault in ('busy','api'):
    fixture=module.PersistenceTest()
    fixture.setUp()
    try:
        launch=fixture.root/'bin/radio4g-browser-launch'
        launch.write_text('#!/bin/sh\nexit '+('1' if fault=='busy' else '0')+'\n')
        launch.chmod(0o755)
        fixture.script.write_text(fixture.script.read_text().replace('/usr/bin/radio4g-browser-launch',str(launch)))
        if fault=='busy':
            result=fixture.run_service('shutdown')
        else:
            fixture.identity_helpers()
            fixture.new.write_text('#!/bin/sh\ncase "$1" in --browser-api) echo radio4g-browser-v1;; --camera-api) echo radio4g-camera-v1;; *) echo "radio4g-device-v1 current current-p4";; esac\n')
            fixture.new.chmod(0o755)
            result=fixture.run_service('update',fixture.new,hashlib.sha256(fixture.new.read_bytes()).hexdigest())
        assert result.returncode!=0
        assert not (fixture.root/'mounts').exists()
        assert (fixture.root/'mounted').exists()
        print('PASS Browser guard before storage: '+fault)
    finally:
        fixture.tearDown()
