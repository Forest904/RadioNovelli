#include "components/browser/audio.h"
#include "src/application/ports/youtube.h"
#include "src/platform/audio/web_audio.h"
#include "src/core/player/player.h"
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
static unsigned web_starts,web_stops;
int __wrap_chown(const char *path,uid_t owner,gid_t group)
{ (void)path; assert(owner==0 && group==490); return 0; }
int __real_fstat(int fd,struct stat *status);
int __wrap_fstat(int fd,struct stat *status)
{
    int result=__real_fstat(fd,status);
    if(!result && (S_ISFIFO(status->st_mode) || S_ISDIR(status->st_mode))) {
        status->st_uid=0;
        if(S_ISFIFO(status->st_mode)) status->st_gid=490;
    }
    return result;
}
void web_linux_init(web_linux_t *w) { memset(w,0,sizeof(*w)); w->raw_fd=-1; }
bool web_linux_start_pcm(web_linux_t *w,int fd,bool youtube)
{ owned=dup(fd); assert(owned>=0); w->running=true; w->safe=false; w->youtube_pcm=youtube;
  atomic_store(&w->phase,WEB_CONNECTED); return true; }
bool web_linux_start(web_linux_t *w,const char *url)
{ assert(!strcmp(url,"http://fixture.invalid/live")); ++web_starts;
  w->running=true; w->safe=false; atomic_store(&w->phase,WEB_LISTENING); return true; }
void web_linux_stop(web_linux_t *w) { if(owned<0) ++web_stops; (void)w; done=true; }
bool web_linux_poll(web_linux_t *w)
{ if(!done || !w->running) return false; close(owned); owned=-1; w->running=false; w->safe=!fail_release; done=false; return true; }
void fm_scan_cancel(fm_scan_t *scan) { (void)scan; }
void fm_scan_poll(fm_scan_t *scan) { (void)scan; }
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
    browser_pcm_path_t prepared={0};
    int reader=browser_pcm_create(&prepared);
    assert(reader>=0 && owned<0);
    assert(port.start(port.context,RADIO_FM,0,20,0));
    assert(owned<0);
    int stale=open(BROWSER_PCM_FIFO,O_WRONLY|O_NONBLOCK);
    assert(stale>=0 && write(stale,"old!",4)==4);
    assert(port.stop(port.context,21));
    assert(port.start(port.context,RADIO_BROWSER,YOUTUBE_AUDIO_ITEM,22,0));
    assert(a.pcm.youtube_pcm);
    char pcm[4];
    assert(read(owned,pcm,sizeof(pcm))<0);
    assert(write(stale,"new!",4)==4 && read(owned,pcm,sizeof(pcm))==4 && !memcmp(pcm,"new!",4));
    close(stale);
    assert(!port.stop(port.context,23));
    assert(port.poll(port.context,0,&result) && result.event==AUDIO_RELEASED);
    assert(access(BROWSER_PCM_FIFO,F_OK)==0);
    close(reader);
    assert(browser_pcm_unlink(&prepared));
    for(unsigned cycle=0;cycle<2;++cycle) {
        fail_release=cycle==1;
        assert(port.start(port.context,RADIO_BROWSER,0,3,0));
        assert(!a.pcm.youtube_pcm);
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
    fail_release=false; done=false; web_stops=0;
    /* The foreign-path fixture never started a worker. */
    browser_audio_t browser;
    web_audio_t web;
    web_station_t station={.url="http://fixture.invalid/live",.codec="MP3",.id="fixture"};
    web_catalog_t catalog={.stations=&station,.count=1};
    audio_port_t web_port=web_audio_port(&web,(audio_port_t){
        .start=legacy_start,.stop=legacy_stop,.poll=legacy_poll},&catalog,NULL);
    player_t player;
    player_init(&player,browser_audio_port(&browser,web_port));
    assert(player_request(&player,RADIO_BROWSER,0,10));
    player_poll(&player,11);
    assert(player.status==PLAYER_PLAYING && access(BROWSER_PCM_DIRECTORY,F_OK)==0);
    assert(player_request(&player,RADIO_WEB,0,12));
    player_poll(&player,13);
    assert(player.status==PLAYER_PLAYING && player.source==RADIO_WEB &&
           web_starts==1 && access(BROWSER_PCM_DIRECTORY,F_OK)!=0);
    assert(player_request(&player,RADIO_BROWSER,0,14));
    player_poll(&player,15);
    assert(player.status==PLAYER_PLAYING && player.source==RADIO_BROWSER &&
           web_stops==1 && access(BROWSER_PCM_DIRECTORY,F_OK)==0);
    player_stop(&player,16); player_poll(&player,17);
    assert(player.status==PLAYER_STOPPED && !player.owned &&
           access(BROWSER_PCM_DIRECTORY,F_OK)!=0 && owned==-1);
    puts("PASS Browser audio adapter: prepared FIFO, stale PCM, Browser/Web/Browser, release failure and foreign path");
}
