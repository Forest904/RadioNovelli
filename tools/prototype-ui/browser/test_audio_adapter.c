#include "browser/audio.h"
#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
static int owned=-1;
static bool done,fail_release;
static unsigned legacy_starts,legacy_stops;
int __wrap_chown(const char *path,uid_t owner,gid_t group)
{ (void)path; assert(owner==0 && group==490); return 0; }
void web_linux_init(web_linux_t *w) { memset(w,0,sizeof(*w)); w->raw_fd=-1; }
bool web_linux_start_pcm(web_linux_t *w,int fd)
{ owned=dup(fd); assert(owned>=0); w->running=true; w->safe=false; atomic_store(&w->phase,WEB_CONNECTED); return true; }
void web_linux_stop(web_linux_t *w) { (void)w; done=true; }
bool web_linux_poll(web_linux_t *w)
{ if(!done || !w->running) return false; close(owned); owned=-1; w->running=false; w->safe=!fail_release; done=false; return true; }
static bool legacy_start(void *p,radio_source_t s,unsigned i,uint32_t r,uint32_t t)
{ (void)p;(void)i;(void)r;(void)t; assert(s==RADIO_FM); ++legacy_starts; return true; }
static bool legacy_stop(void *p,uint32_t r) { (void)p;(void)r; ++legacy_stops; return true; }
static bool legacy_poll(void *p,uint32_t t,audio_result_t *r) { (void)p;(void)t;(void)r; return false; }
int main(void)
{
    browser_audio_t a;
    audio_port_t port=browser_audio_port(&a,(audio_port_t){.start=legacy_start,.stop=legacy_stop,.poll=legacy_poll});
    audio_result_t result;
    assert(port.start(port.context,RADIO_FM,0,1,0)); assert(port.stop(port.context,2));
    assert(legacy_starts==1 && legacy_stops==1);
    for(unsigned cycle=0;cycle<2;++cycle) {
        fail_release=cycle==1;
        assert(port.start(port.context,RADIO_BROWSER,0,3,0));
        assert(!port.start(port.context,RADIO_FM,0,4,0));
        atomic_store(&a.pcm.phase,WEB_FAILED);
        assert(!port.poll(port.context,0,&result));
        atomic_store(&a.pcm.phase,WEB_CONNECTED);
        assert(port.poll(port.context,0,&result) && result.request==3 && result.event==AUDIO_STARTED);
        assert(!port.poll(port.context,0,&result));
        int writer=open(BROWSER_PCM_DIRECTORY "/pcm",O_WRONLY|O_NONBLOCK);
        assert(writer>=0); assert(write(writer,"1234",4)==4);
        char buffer[4]; assert(read(owned,buffer,4)==4 && !memcmp(buffer,"1234",4)); close(writer);
        browser_audio_controls(&a,101,true,1);
        assert(atomic_load(&a.pcm.volume)==100 && atomic_load(&a.pcm.muted) && atomic_load(&a.pcm.output)==1);
        assert(!port.stop(port.context,5));
        assert(port.poll(port.context,0,&result) && result.request==5 &&
               result.event==(fail_release?AUDIO_FAILED:AUDIO_RELEASED));
        assert(owned==-1 && access(BROWSER_PCM_DIRECTORY,F_OK)!=0);
    }
    /* A stale/foreign directory is never adopted or removed. */
    assert(mkdir(BROWSER_PCM_DIRECTORY,0700)==0);
    assert(!port.start(port.context,RADIO_BROWSER,0,6,0));
    assert(!port.stop(port.context,7));
    assert(port.poll(port.context,0,&result) && result.event==AUDIO_RELEASED);
    assert(access(BROWSER_PCM_DIRECTORY,F_OK)==0); assert(rmdir(BROWSER_PCM_DIRECTORY)==0);
    puts("PASS Browser audio adapter: exclusive lease, PCM, controls, release failure, reopen, foreign path preservation");
}
