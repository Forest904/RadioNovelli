"""Board-specific research patch; upstream source and original firmware are separate."""
import pathlib,sys
root=pathlib.Path(sys.argv[1])
p=root/'sound/soc/codecs/max98088.c'
s=p.read_text()
if 'RadioNovelli RAM: DAI1 on S2' not in s:
    s=s.replace('#include <linux/clk.h>', '#include <linux/clk.h>\n#include <linux/of.h>')
    anchor='       max98088_handle_pdata(component);'
    assert s.count(anchor)==1
    s=s.replace(anchor, '''       /* RadioNovelli RAM: DAI1 on S2; original codec probe 16=83,1e=00. */
       if (of_machine_is_compatible("fsl,imx6dl-lnk001")) {
               snd_soc_component_write(component, M98088_REG_1E_DAI2_IOCFG, 0);
               snd_soc_component_write(component, M98088_REG_16_DAI1_IOCFG,
                                       M98088_S2NORMAL | M98088_SDATA);
       }

'''+anchor)
    p.write_text(s)
p=root/'Documentation/devicetree/bindings/sound/maxim,max98088.yaml'
s=p.read_text()
if '"#sound-dai-cells"' not in s:
    s=s.replace('  reg:\n', '  "#sound-dai-cells":\n    const: 1\n\n  reg:\n')
    p.write_text(s)
