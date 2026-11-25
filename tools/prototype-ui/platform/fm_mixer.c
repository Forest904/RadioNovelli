#include "platform/fm_mixer.h"
#include <tinyalsa/mixer.h>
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
    return !enable?ok:ok && set(m,"Headphone Switch",2,1);
}
bool fm_mixer_local_volume(fm_mixer_t *m,output_endpoint_t output,unsigned percent,bool muted)
{
    if(percent>100) return false;
    unsigned limit=output==OUTPUT_EXTERNAL?12:output==OUTPUT_JACK?15:16;
    return set(m,output==OUTPUT_JACK?"Headphone Volume":"Speaker Volume",2,
               muted?0:(int)((percent*limit+50)/100));
}
bool fm_mixer_volume(fm_mixer_t *m,unsigned percent,bool muted)
{
    if(percent>100) return false;
    return set(m,"Speaker Volume",2,muted?0:(int)((percent*16+50)/100));
}
bool fm_mixer_pcm(fm_mixer_t *m,bool enable)
{
    bool ok=true;
    if(!set(m,"Left ADC Mixer INB1 Switch",1,enable)) ok=false;
    if(!set(m,"Right ADC Mixer INB2 Switch",1,enable)) ok=false;
    if(!enable || !ok) return ok;
    return set(m,"ADCL Volume",1,0) && set(m,"ADCR Volume",1,0) &&
        set(m,"Left SPK Mixer Left DAC Switch",1,1) &&
        set(m,"Right SPK Mixer Right DAC Switch",1,1) && set(m,"Speaker Switch",2,1);
}
bool fm_mixer_route(fm_mixer_t *m,bool enabled)
{
    /* Do not short-circuit cleanup: attempt every safe write after failures. */
    bool ok=set(m,"Speaker Volume",2,0);
    if(!set(m,"Speaker Switch",2,0)) ok=false;
    if(!set(m,"Left SPK Mixer Left DAC Switch",1,0)) ok=false;
    if(!set(m,"Right SPK Mixer Right DAC Switch",1,0)) ok=false;
    if(!set(m,"Left SPK Mixer INB1 Switch",1,0)) ok=false;
    if(!set(m,"Right SPK Mixer INB2 Switch",1,0)) ok=false;
    /* hw_params may leave bias enabled; FM/DAB do not own a microphone. */
    if(!set(m,"MIC Bias Switch",1,0)) ok=false;
    if(!enabled || !ok) return ok;
    if(!set(m,"Left SPK Mixer INB1 Switch",1,1)) return false;
    if(!set(m,"Right SPK Mixer INB2 Switch",1,1)) return false;
    return set(m,"Speaker Switch",2,1);
}
