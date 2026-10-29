#!/usr/bin/env python3
"""PC root namespace test: actual loop helper, squashfs, runtime stop script."""
import os
from pathlib import Path
import subprocess
import tempfile
import argparse
import json
import hashlib

parser=argparse.ArgumentParser()
parser.add_argument('--report',type=Path)
args=parser.parse_args()

APP=Path(__file__).resolve().parents[2]/'prototype-ui'
assert os.geteuid()==0
with tempfile.TemporaryDirectory(prefix='r07-loop-') as directory:
    temp=Path(directory)
    script=(APP/'browser/test-loop-mount.sh').read_text()
    script=script.replace('SOURCE=$(cd -- "$(dirname -- "$0")" && pwd)',f'SOURCE="{APP}/browser"')
    runtime=temp/'runtime.sh'
    runtime.write_text((APP/'browser/runtime.sh').read_text().replace('root=/opt/radio4g-browser','root=/tmp/radio4g-browser/target'))
    launcher=temp/'radio4g-browser-launch'
    launcher.write_text('#!/bin/sh\n[ "$1" = --idle ]\n')
    launcher.chmod(0o755)
    script=script.replace('    umount /tmp/radio4g-browser/target',f'    sh "{runtime}" stop')
    test=temp/'test.sh'
    test.write_text(script)
    result=subprocess.run(['bash',str(test)],capture_output=True,text=True,
        env=dict(os.environ,PATH=str(temp)+':'+os.environ['PATH']))
    print(result.stdout+result.stderr)
    if args.report:
        assert not args.report.exists()
        args.report.write_text(json.dumps({'exit':result.returncode,'stdout':result.stdout,'stderr':result.stderr,
            'runtime_sha256':hashlib.sha256((APP/'browser/runtime.sh').read_bytes()).hexdigest()},indent=2)+'\n')
    assert result.returncode==0
