#!/usr/bin/env python3
"""Execute the actual extracted stream callback with PM/I2C fault injection."""
import argparse
import importlib.util
from pathlib import Path
import subprocess
import tempfile
import resource

resource.setrlimit(resource.RLIMIT_CORE, (0, 0))

parser = argparse.ArgumentParser()
parser.add_argument('kernel', type=Path)
args = parser.parse_args()
spec = importlib.util.spec_from_file_location('patch', Path(__file__).with_name('patch-runtime-pm.py'))
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)
original = (args.kernel / 'drivers/media/i2c/ov5640.c').read_text()
fixed = module.patch(original)
assert module.patch(fixed) == fixed
prefix = r'''
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
struct device { int refs; };
struct i2c_client { struct device dev; };
struct v4l2_subdev { int unused; };
struct ov5640_dev {
 struct i2c_client *i2c_client;
 struct { int handler; } ctrls;
 int lock, fmt; bool streaming, pending_mode_change, pending_fmt_change;
};
static struct i2c_client client;
static struct ov5640_dev sensor = {.i2c_client=&client};
static int fault, pm_gets, pm_puts, writes, underflow;
static struct ov5640_dev *to_ov5640_dev(struct v4l2_subdev *s) { (void)s; return &sensor; }
static void mutex_lock(int *p) { assert(!*p); *p=1; }
static void mutex_unlock(int *p) { assert(*p); *p=0; }
static int pm_runtime_resume_and_get(struct device *d) {
 if(fault==1) return -6; ++pm_gets; ++d->refs; return 0;
}
static void pm_runtime_put_autosuspend(struct device *d) { ++pm_puts; if(--d->refs<0) ++underflow; }
static void pm_runtime_put(struct device *d) { pm_runtime_put_autosuspend(d); }
static int __v4l2_ctrl_handler_setup(int *h) { (void)h; assert(sensor.lock); return fault==2?-6:0; }
static int v4l2_ctrl_handler_setup(int *h) { (void)h; return fault==2?-6:0; }
static int ov5640_set_mode(struct ov5640_dev *s) { (void)s; return fault==3?-6:0; }
static int ov5640_set_framefmt(struct ov5640_dev *s,int *f) { (void)s;(void)f;return fault==4?-6:0; }
static bool ov5640_is_csi2(struct ov5640_dev *s) { (void)s;return false; }
static int ov5640_audit_dvp(struct ov5640_dev *s) { (void)s;return fault==5?-6:0; }
static int ov5640_set_stream_dvp(struct ov5640_dev *s,int e) { (void)s;(void)e; ++writes;return fault==6?-6:0; }
static int ov5640_set_stream_mipi(struct ov5640_dev *s,int e) { return ov5640_set_stream_dvp(s,e); }
'''
tests = r'''
int main(void) {
 struct v4l2_subdev sd;
 assert(ov5640_s_stream(&sd,0)==0);
 assert(client.dev.refs==0 && !underflow);
 for(int f=1; f<=6; ++f) {
  fault=f; sensor.pending_mode_change=true; sensor.pending_fmt_change=true;
  assert(ov5640_s_stream(&sd,1)==-6);
  assert(!sensor.streaming && client.dev.refs==0);
  assert(ov5640_s_stream(&sd,0)==0);
  assert(ov5640_s_stream(&sd,0)==0);
  assert(!underflow && client.dev.refs==0);
 }
 fault=0;
 for(int i=0; i<100; ++i) {
  assert(ov5640_s_stream(&sd,1)==0);
  int before=pm_gets;
  assert(ov5640_s_stream(&sd,1)==0 && pm_gets==before);
  assert(client.dev.refs==1 && sensor.streaming);
  fault=6; assert(ov5640_s_stream(&sd,0)==-6);
  assert(client.dev.refs==1 && sensor.streaming);
  fault=0; assert(ov5640_s_stream(&sd,0)==0);
  assert(ov5640_s_stream(&sd,0)==0);
  assert(!underflow && client.dev.refs==0 && !sensor.streaming);
 }
 assert(pm_gets==pm_puts);
 printf("OV5640_PM_PASS 100 cycles, duplicate on/off, six start faults, stop fault");
}
'''
with tempfile.TemporaryDirectory() as temp:
    root = Path(temp)
    for name, text in [('old', original), ('fixed', fixed)]:
        start = text.index('static int ov5640_s_stream(')
        end = text.index('\nstatic int ov5640_init_state(', start)
        source = root / (name + '.c')
        source.write_text(prefix + text[start:end] + tests)
        for compiler, runner, suffix in [('gcc', [], 'host'),
                                         ('arm-linux-gnueabihf-gcc', ['qemu-arm'], 'arm')]:
            binary = root / (name + '-' + suffix)
            subprocess.run([compiler, '-static', '-O2', str(source), '-o', str(binary)], check=True)
            result = subprocess.run(runner + [str(binary)], capture_output=True, text=True)
            assert (result.returncode == 0) == (name == 'fixed'), result.stderr
            print(name, suffix, result.returncode, result.stdout.strip() or result.stderr.splitlines()[0])
