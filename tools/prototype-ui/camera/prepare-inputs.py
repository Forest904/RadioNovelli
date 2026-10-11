"""Reuse the byte-validated r8 kernel/modules; build userspace separately."""
import argparse
import importlib.util
from pathlib import Path
import shutil

p=argparse.ArgumentParser()
p.add_argument('--app-build',type=Path,required=True)
p.add_argument('--output',type=Path,required=True)
a=p.parse_args()
repo=Path(__file__).resolve().parents[3]
spec=importlib.util.spec_from_file_location('persistent',repo/'tools/prototype-ui/package-persistent.py')
module=importlib.util.module_from_spec(spec); spec.loader.exec_module(module)
base=repo/'firmware/ui-prototype/camera-bundle-r8/c2'
entries=module.entries(base/'initramfs.cpio.gz')
a.output.mkdir(parents=True,exist_ok=False)
kernel=a.output/'kernel'; kernel.mkdir()
shutil.copyfile(base/'kernel.config',kernel/'.config')
for name,entry in entries.items():
    if name.startswith('modules/') and name.endswith('.ko'):
        dest=kernel/('drivers/media/i2c/ov5640.ko' if name=='modules/ov5640.ko' else name)
        dest.parent.mkdir(parents=True,exist_ok=True); dest.write_bytes(entry[1])
app=a.output/'app'; app.mkdir()
for name in ('radio4g-ui','radio4g-camera','radio4g-camera-preview'):
    shutil.copyfile(a.app_build/name,app/name)
print('Inputs prepared from validated r8 kernel and freshly built userspace')
