#include "src/platform/tuner/fm_mixer.h"
#include <tinyalsa/mixer.h>
#include <math.h>
#include "src/core/audio/output_volume.h"
static bool set(fm_mixer_t *m,const char *name,unsigned count,int value)
{
    if(!m->handle) return false;
    struct mixer_ctl *ctl=mixer_get_ctl_by_name(m->handle,name);
    if(!ctl || mixer_ctl_get_num_values(ctl)!=count) return false;
    bool ok=true;
    for(unsigned i=0;i<count;++i)
        if(mixer_ctl_set_value(ctl,i,value)) ok=false;
    for(unsigned i=0;i<count;++i)
        if(mixer_ctl_get_value(ctl,i)!=value) ok=false;
    return ok;
}
bool fm_mixer_open(fm_mixer_t *m)
{
    m->handle=mixer_open(0);
    return m->handle!=0;
}
void fm_mixer_close(fm_mixer_t *m)
{
    if(m->handle) mixer_close(m->handle);
    m->handle=0;
}
bool fm_mixer_headphones(fm_mixer_t *m,bool enable,bool analog)
{
    bool ok=set(m,"Headphone Volume",2,0);
    if(!set(m,"Headphone Switch",2,0)) ok=false;
    if(!set(m,"Left HP Mixer Right DAC Switch",1,enable && !analog)) ok=false;
    if(!set(m,"Right HP Mixer Left DAC Switch",1,enable && !analog)) ok=false;
    if(!set(m,"Left HP Mixer INB2 Switch",1,enable && analog)) ok=false;
    if(!set(m,"Right HP Mixer INB1 Switch",1,enable && analog)) ok=false;
    if(!set(m,"Left HP Output Mixer Switch",1,enable)) ok=false;
    if(!set(m,"Right HP Output Mixer Switch",1,enable)) ok=false;
    return ok;
}
/* MAX98089 speaker TLV in dB for the qualified raw range. The HP TLV
 * has a constant -5 dB offset in this range, which cancels in ratios. */
static int codec_db(unsigned raw)
{
    if(raw<=6) return -62+4*(int)raw;
    if(raw<=14) return -35+3*((int)raw-7);
    return -12+2*((int)raw-15);
}
static unsigned nearest_gain(unsigned limit,unsigned percent)
{
    double target=codec_db(limit)+20.0*log10(percent/100.0);
    unsigned raw=0;
    while(raw<limit && 2*target>codec_db(raw)+codec_db(raw+1)) ++raw;
    return raw;
}
bool fm_mixer_local_volume(fm_mixer_t *m,output_endpoint_t output,unsigned percent,bool muted)
{
    if(percent>100 || (output!=OUTPUT_INTERNAL && output!=OUTPUT_EXTERNAL && output!=OUTPUT_JACK))
        return false;
    bool jack=output==OUTPUT_JACK;
    const char *gate=jack?"Headphone Switch":"Speaker Switch";
    const char *gain=jack?"Headphone Volume":"Speaker Volume";
    unsigned limit=jack?15:output==OUTPUT_EXTERNAL?12:16;
    const char *inactive=jack?"Speaker Switch":"Headphone Switch";
    bool isolated=set(m,inactive,2,0);
    if(output_silent(percent,muted)) {
        bool closed=set(m,gate,2,0);
        if(set(m,gain,2,0) && closed && isolated) return true;
    } else if(isolated && set(m,gain,2,(int)nearest_gain(limit,percent)) && set(m,gate,2,1)) {
        return true;
    }
    (void)set(m,gate,2,0);
    if(!isolated) (void)set(m,inactive,2,0);
    return false;
}
bool fm_mixer_volume(fm_mixer_t *m,unsigned percent,bool muted)
{
    return fm_mixer_local_volume(m,OUTPUT_INTERNAL,percent,muted);
}
bool fm_mixer_capture(fm_mixer_t *m,bool enable)
{
    bool ok=true;
    if(!set(m,"Left ADC Mixer INB1 Switch",1,enable)) ok=false;
    if(!set(m,"Right ADC Mixer INB2 Switch",1,enable)) ok=false;
    if(!enable || !ok) return ok;
    return set(m,"ADCL Volume",1,0) && set(m,"ADCR Volume",1,0);
}
bool fm_mixer_pcm(fm_mixer_t *m,bool enable)
{
    if(!fm_mixer_capture(m,enable)) return false;
    return !enable || (set(m,"Left SPK Mixer Left DAC Switch",1,1) &&
        set(m,"Right SPK Mixer Right DAC Switch",1,1));
}
bool fm_mixer_route(fm_mixer_t *m,bool enabled)
{
    /* Do not short-circuit cleanup: attempt every safe write after failures. */
    bool ok=set(m,"Speaker Switch",2,0);
    if(!set(m,"Headphone Switch",2,0)) ok=false;
    if(!set(m,"Speaker Volume",2,0)) ok=false;
    if(!set(m,"Left SPK Mixer Left DAC Switch",1,0)) ok=false;
    if(!set(m,"Right SPK Mixer Right DAC Switch",1,0)) ok=false;
    if(!set(m,"Left SPK Mixer INB1 Switch",1,0)) ok=false;
    if(!set(m,"Right SPK Mixer INB2 Switch",1,0)) ok=false;
    /* hw_params may leave bias enabled; FM/DAB do not own a microphone. */
    if(!set(m,"MIC Bias Switch",1,0)) ok=false;
    if(!enabled || !ok) return ok;
    if(!set(m,"Left SPK Mixer INB1 Switch",1,1)) return false;
    if(!set(m,"Right SPK Mixer INB2 Switch",1,1)) return false;
    return true;
}
