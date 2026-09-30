#!/usr/bin/env python3
"""Remove the ram23-only CSI generator before rebuilding older candidates."""
import argparse
from pathlib import Path

p = argparse.ArgumentParser()
p.add_argument('kernel', type=Path)
a = p.parse_args()
path = a.kernel / 'drivers/gpu/ipu-v3/ipu-csi.c'
source = path.read_text()
marker = '/* RadioNovelli CSI internal A/B generator, CSI0 only. */\n'
if marker in source:
    assert source.count(marker) == 1
    source = source.replace(marker +
        'static unsigned int radionovelli_testgen_streams;\n\n', '')
    source = source.replace(
        '\tu32 testgen_div = 0, testgen_rgb, testgen_reg;\n\tbool testgen;\n', '')
    start = source.index('\t/* Use the sensor graph, replacing only the pixel source inside CSI0. */')
    end = source.index('\t/* Set the CSI_SENS_CONF register remaining fields */', start)
    source = source[:start] + source[end:]
    start = source.index('\tif (testgen) {\n\t\t/* Alternate red and green;')
    end = source.index('\tdev_dbg(csi->ipu->dev, "CSI_SENS_CONF =', start)
    source = source[:start] + source[end:]
    start = source.index('int ipu_csi_disable(struct ipu_csi *csi)')
    end = source.index('EXPORT_SYMBOL_GPL(ipu_csi_disable);', start)
    source = source[:start] + '''int ipu_csi_disable(struct ipu_csi *csi)
{
\tipu_module_disable(csi->ipu, csi->module);

\treturn 0;
}
''' + source[end:]
    path.write_text(source)
else:
    assert 'CSI_TESTGEN pass=' not in source
print('PASS: CSI test generator absent from non-ram23 build')
