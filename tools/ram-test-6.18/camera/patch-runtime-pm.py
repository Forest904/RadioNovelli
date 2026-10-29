#!/usr/bin/env python3
"""Offline OV5640 stream ownership correction; apply only to a new source copy."""
import argparse
from pathlib import Path


def patch(text):
    begin = text.index('static int ov5640_s_stream(')
    end = text.index('\nstatic int ov5640_init_state(', begin)
    old = text[begin:end]
    if 'RadioNovelli: one PM reference per active stream' in old:
        return text
    expected = '''\tint ret = 0;

\tif (enable) {'''
    assert old.count(expected) == 1
    new = old.replace(expected, '''\tint ret = 0;

\t/* RadioNovelli: one PM reference per active stream. The pipeline may
\t * call stream-off before start or again while unwinding a failed start.
\t * Neither case owns a reference to release. Serialize the transition
\t * with controls; use the already-locked control setup below.
\t */
\tmutex_lock(&sensor->lock);
\tif (sensor->streaming == !!enable)
\t\tgoto unlock;

\tif (enable) {''')
    new = new.replace('''\t\tif (ret < 0)
\t\t\treturn ret;''', '''\t\tif (ret < 0)
\t\t\tgoto unlock;''')
    new = new.replace('v4l2_ctrl_handler_setup(', '__v4l2_ctrl_handler_setup(')
    new = new.replace('''\t\tif (ret) {
\t\t\tpm_runtime_put(&sensor->i2c_client->dev);
\t\t\treturn ret;
\t\t}''', '''\t\tif (ret)
\t\t\tgoto out;''')
    new = new.replace('''
\tmutex_lock(&sensor->lock);

\tif (sensor->streaming == !enable)''', '''
\tif (sensor->streaming == !enable)''')
    new = new.replace('''out:
\tmutex_unlock(&sensor->lock);

\tif (!enable || ret) {
\t\tpm_runtime_put_autosuspend(&sensor->i2c_client->dev);
\t}

\treturn ret;''', '''out:
\t/* Failed stream-off retains ownership: hardware state is uncertain. */
\tif ((enable && ret) || (!enable && !ret))
\t\tpm_runtime_put_autosuspend(&sensor->i2c_client->dev);
unlock:
\tmutex_unlock(&sensor->lock);
\treturn ret;''')
    assert new.count('mutex_lock(') == 1
    assert new.count('pm_runtime_put_autosuspend(') == 1
    return text[:begin] + new + text[end:]


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('kernel', type=Path)
    args = parser.parse_args()
    source = args.kernel / 'drivers/media/i2c/ov5640.c'
    source.write_text(patch(source.read_text()))
