#define _GNU_SOURCE
#include "components/browser/audio.h"
#include "src/application/ports/youtube.h"
#include <errno.h>
#include <string.h>

static bool clear_pcm(int fd)
{
    unsigned char ignored[4096];
    for(unsigned i=0;i<256;++i) {
        ssize_t size=read(fd,ignored,sizeof(ignored));
        if(!size || (size<0 && errno==EAGAIN)) return true;
        if(size<0 && errno!=EINTR) return false;
    }
    return false;
}
static bool start(void *context,radio_source_t source,unsigned item,uint32_t request,uint32_t now)
{
    browser_audio_t *a=context;
    if(a->selected) return false;
    if(source!=RADIO_BROWSER) return a->legacy.start(a->legacy.context,source,item,request,now);
    a->selected=true; a->stopping=a->reported=false; a->request=request; a->pcm.safe=true;
    bool prepared=item==YOUTUBE_AUDIO_ITEM;
    int fd=prepared?browser_pcm_open_prepared():browser_pcm_create(&a->path);
    if(fd<0) return false;
    bool okay=(!prepared || clear_pcm(fd)) && web_linux_start_pcm(&a->pcm,fd,prepared);
    close(fd); return okay;
}
static bool stop(void *context,uint32_t request)
{
    browser_audio_t *a=context;
    if(!a->selected) return a->legacy.stop(a->legacy.context,request);
    a->request=request; a->stopping=true;
    web_linux_stop(&a->pcm); return false;
}
static bool poll(void *context,uint32_t now,audio_result_t *result)
{
    browser_audio_t *a=context;
    if(!a->selected) return a->legacy.poll(a->legacy.context,now,result);
    *result=(audio_result_t){a->request,AUDIO_FAILED};
    web_linux_poll(&a->pcm);
    if(!a->pcm.running) {
        if(a->stopping) {
            bool removed=browser_pcm_unlink(&a->path);
            result->event=a->pcm.safe && removed?AUDIO_RELEASED:AUDIO_FAILED;
            a->selected=false; return true;
        }
        return true;
    }
    int phase=atomic_load(&a->pcm.phase);
    if(!a->stopping && !a->reported &&
       (phase==WEB_CONNECTED || phase==WEB_BUFFERING || phase==WEB_LISTENING)) {
        a->reported=true; result->event=AUDIO_STARTED; return true;
    }
    return false;
}
static unsigned frequency(void *context)
{
    browser_audio_t *a=context;
    return a->legacy.fm_frequency?a->legacy.fm_frequency(a->legacy.context):0;
}
audio_port_t browser_audio_port(browser_audio_t *a,audio_port_t legacy)
{
    memset(a,0,sizeof(*a)); web_linux_init(&a->pcm); a->legacy=legacy;
    audio_port_t port=legacy; port.context=a; port.start=start; port.stop=stop; port.poll=poll;
    port.fm_frequency=frequency; return port;
}
void browser_audio_controls(browser_audio_t *a,unsigned volume,bool muted,unsigned output)
{
    atomic_store(&a->pcm.volume,volume>100?100:volume);
    atomic_store(&a->pcm.muted,muted);
    atomic_store(&a->pcm.output,output==1?1:0);
}
