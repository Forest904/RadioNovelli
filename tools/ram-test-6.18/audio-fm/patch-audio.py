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
legacy_control='''\n       /* RadioNovelli RAM: expose the codec's non-invasive JACKSNS poll gate.\n        * Status remains available from volatile register 0x02 via regmap. */\n       SOC_SINGLE("Jack Detection Switch", M98088_REG_4B_CFG_JACKDET,\n               7, 1, 0),\n'''
audio_controls=legacy_control+'''       /* RadioNovelli RAM: make microphone bias explicitly controllable. */\n       SOC_SINGLE("MIC Bias Switch", M98088_REG_4C_PWR_EN_IN, 3, 1, 0),\n'''
if 'RadioNovelli RAM: make microphone bias' not in s:
    if legacy_control in s:
        s=s.replace(legacy_control, audio_controls)
    else:
        anchor='static const struct snd_kcontrol_new max98088_snd_controls[] = {\n'
        assert s.count(anchor)==1
        s=s.replace(anchor, anchor + audio_controls)
if audio_controls not in s:
    anchor='static const struct snd_kcontrol_new max98088_snd_controls[] = {\n'
    assert s.count(anchor)==1
    s=s.replace(anchor, anchor + audio_controls)
while s.count(audio_controls) > 1:
    s=s.replace(audio_controls + audio_controls, audio_controls)
assert s.count('RadioNovelli RAM: make microphone bias')==1
p.write_text(s)
p=root/'Documentation/devicetree/bindings/sound/maxim,max98088.yaml'
s=p.read_text()
if '"#sound-dai-cells"' not in s:
    s=s.replace('  reg:\n', '  "#sound-dai-cells":\n    const: 1\n\n  reg:\n')
    p.write_text(s)
