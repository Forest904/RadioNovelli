"""Fix the hidden DRM helper dependency needed by i.MX LDB in Linux 6.18."""
import pathlib
import sys

root = pathlib.Path(sys.argv[1])
path = root / "drivers/gpu/drm/imx/ipuv3/Kconfig"
source = path.read_text()
anchor = """config DRM_IMX_LDB
	tristate \"Support for LVDS displays\"
	depends on DRM_IMX
	depends on COMMON_CLK
	select MFD_SYSCON
"""
patched = """config DRM_IMX_LDB
	tristate \"Support for LVDS displays\"
	depends on DRM_IMX
	depends on COMMON_CLK
	select MFD_SYSCON
	select DRM_DISPLAY_HELPER
"""

if patched not in source:
    if source.count(anchor) != 1:
        raise RuntimeError("unexpected DRM_IMX_LDB Kconfig structure")
    source = source.replace(anchor, patched)
    path.write_text(source)

if source.count("\tselect DRM_DISPLAY_HELPER\n") < 1 or patched not in source:
    raise RuntimeError("DRM_IMX_LDB display-helper dependency was not applied")
