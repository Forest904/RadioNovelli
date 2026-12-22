#include "src/platform/audio/web_pcm.h"
#include "src/platform/tuner/fm_mixer.h"
#include <tinyalsa/asoundlib.h>
#include <errno.h>
#include <stdio.h>
static struct pcm *sink;
static fm_mixer_t mixer;
static output_endpoint_t endpoint;
static bool set(const char *name,unsigned count,int value)
{
    if(!mixer.handle) return false;
    struct mixer_ctl *ctl=mixer_get_ctl_by_name(mixer.handle,name);
    if(!ctl || mixer_ctl_get_num_values(ctl)!=count) return false;
    bool ok=true;
    for(unsigned i=0;i<count;++i) if(mixer_ctl_set_value(ctl,i,value)) ok=false;
    for(unsigned i=0;i<count;++i) if(mixer_ctl_get_value(ctl,i)!=value) ok=false;
    return ok;
}
bool web_pcm_open(unsigned rate)
{
    if(!fm_mixer_open(&mixer) || !fm_mixer_route(&mixer,false)) return false;
    struct pcm_config config={.channels=2,.rate=rate,.period_size=1024,.period_count=4,
        .format=PCM_FORMAT_S16_LE,.start_threshold=1024,.stop_threshold=4096,.avail_min=1024};
    sink=pcm_open(0,0,PCM_OUT|PCM_NONBLOCK|PCM_NORESTART,&config);
    return sink && pcm_is_ready(sink);
}
bool web_pcm_route(output_endpoint_t output)
{
    endpoint=output;
    if(output==OUTPUT_JACK) return fm_mixer_headphones(&mixer,true,false);
    return set("Left SPK Mixer Left DAC Switch",1,1) &&
        set("Right SPK Mixer Right DAC Switch",1,1);
}
bool web_pcm_volume(unsigned volume,bool muted)
{ return fm_mixer_local_volume(&mixer,endpoint,volume,muted); }
int web_pcm_write(const int16_t *data,unsigned frames)
{
    int n=pcm_writei(sink,data,frames);
    if(n<0 && errno==EAGAIN) return 0;
    if(n<0 && errno==EPIPE) {
        fprintf(stderr,"WEB_PCM_UNDERRUN_RECOVER frames=%u\n",frames);
        return pcm_prepare(sink)==0?0:-1;
    }
    if(n<0) fprintf(stderr,"WEB_PCM_WRITE_FAIL rc=%d errno=%d detail=%s frames=%u\n",
                     n,errno,pcm_get_error(sink),frames);
    return n;
}
bool web_pcm_reset(void) { return sink && pcm_stop(sink)==0; }
bool web_pcm_close(void)
{
    bool ok=true;
    if(sink) { (void)pcm_stop(sink); if(pcm_close(sink)) ok=false; sink=NULL; }
    if(mixer.handle) {
        if(endpoint==OUTPUT_JACK && !fm_mixer_headphones(&mixer,false,false)) ok=false;
        endpoint=OUTPUT_INTERNAL;
        if(!fm_mixer_route(&mixer,false)) ok=false;
        fm_mixer_close(&mixer);
    }
    return ok;
}
