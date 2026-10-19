#define _GNU_SOURCE
#include "browser/audio.h"
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#ifndef BROWSER_PCM_DIRECTORY
#define BROWSER_PCM_DIRECTORY "/run/radio4g-browser-pcm"
#endif
#define DIRECTORY BROWSER_PCM_DIRECTORY
#define FIFO DIRECTORY "/pcm"

static bool remove_fifo(browser_audio_t *a)
{
    bool okay=true;
    if(a->fifo_owned) { if(unlink(FIFO)) okay=false; else a->fifo_owned=false; }
    if(a->directory_owned) { if(rmdir(DIRECTORY)) okay=false; else a->directory_owned=false; }
    return okay;
}
static bool start(void *context,radio_source_t source,unsigned item,uint32_t request,uint32_t now)
{
    browser_audio_t *a=context;
    if(a->selected) return false;
    if(source!=RADIO_BROWSER) return a->legacy.start(a->legacy.context,source,item,request,now);
    a->selected=true; a->stopping=a->reported=false; a->request=request; a->pcm.safe=true;
    if(mkdir(DIRECTORY,0700)) return false;
    a->directory_owned=true;
    if(mkfifo(FIFO,0600)) return false;
    a->fifo_owned=true;
    if(chown(FIFO,0,490) || chmod(FIFO,0620)) return false;
    int fd=open(FIFO,O_RDONLY|O_NONBLOCK|O_CLOEXEC|O_NOFOLLOW);
    if(fd<0) return false;
    bool okay=web_linux_start_pcm(&a->pcm,fd);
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
            bool removed=remove_fifo(a);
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
