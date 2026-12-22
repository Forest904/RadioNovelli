#include "src/platform/audio/web_audio.h"
#include "src/services/media/web_decode.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned starts,stops,fm_starts;
void web_linux_init(web_linux_t *w) { memset(w,0,sizeof(*w)); }
bool web_linux_start(web_linux_t *w,const char *url)
{ assert(!strcmp(url,"http://test/live")); ++starts; w->running=true; atomic_store(&w->phase,WEB_CONNECTING); return true; }
void web_linux_stop(web_linux_t *w) { ++stops; atomic_store(&w->cancel,true); }
bool web_linux_poll(web_linux_t *w) { (void)w; return false; }
void fm_scan_cancel(fm_scan_t *s) { atomic_store(&s->cancel,true); }
void fm_scan_poll(fm_scan_t *s) { (void)s; }
static bool fm_start(void *c,radio_source_t s,unsigned i,uint32_t r,uint32_t n)
{ (void)c;(void)s;(void)i;(void)r;(void)n; ++fm_starts; return true; }
static bool fm_stop(void *c,uint32_t r) { (void)c;(void)r; return true; }
static bool fm_poll(void *c,uint32_t n,audio_result_t *r) { (void)c;(void)n;(void)r; return false; }
int main(void)
{
    web_station_t station={.url="http://test/live",.codec="MP3",.id="test"};
    web_catalog_t catalog={.stations=&station,.count=1};
    fm_scan_t scan={.running=true};
    web_audio_t a;
    audio_port_t port=web_audio_port(&a,(audio_port_t){.start=fm_start,.stop=fm_stop,.poll=fm_poll},&catalog,&scan);
    player_t p; player_init(&p,port);
    assert(player_request(&p,RADIO_WEB,0,0)); assert(starts==0 && atomic_load(&scan.cancel));
    player_stop(&p,1); player_poll(&p,2); assert(p.status==PLAYER_STOPPING && starts==0);
    scan.running=false; atomic_store(&scan.released,true);
    player_poll(&p,3); assert(p.status==PLAYER_STOPPED && starts==0);
    assert(player_request(&p,RADIO_WEB,0,4)); assert(starts==1);
    atomic_store(&a.web.phase,WEB_CONNECTED); player_poll(&p,5); assert(p.progress==AUDIO_CONNECTED);
    atomic_store(&a.web.phase,WEB_BUFFERING); player_poll(&p,6); assert(p.status==PLAYER_STARTING);
    atomic_store(&a.web.phase,WEB_LISTENING); player_poll(&p,7); assert(p.status==PLAYER_PLAYING);
    web_audio_controls(&a,45,true); assert(atomic_load(&a.web.volume)==45 && atomic_load(&a.web.muted));
    player_request(&p,RADIO_FM,0,8); assert(p.status==PLAYER_STOPPING && fm_starts==0);
    player_poll(&p,9); assert(fm_starts==0);
    a.web.running=false; a.web.safe=true; player_poll(&p,10); assert(fm_starts==1);
    player_stop(&p,11); assert(p.status==PLAYER_STOPPED);
    station.codec=""; /* Missing directory codec must not block network probing. */
    assert(player_request(&p,RADIO_WEB,0,12));
    a.web.running=false; a.web.safe=true; a.web.failed=true;
    atomic_store(&a.web.error,WEB_ERROR_TLS);
    player_poll(&p,13); assert(p.status==PLAYER_ERROR && !p.owned && p.error==PLAYER_WEB_TLS);
    assert(player_request(&p,RADIO_WEB,0,14));
    a.web.running=false; a.web.safe=false; a.web.failed=true;
    player_poll(&p,15); assert(p.status==PLAYER_FAULT && p.owned);
    assert(!player_request(&p,RADIO_FM,0,16));
    /* A tuner Stop ACK may fail while its power-off and UART close still
     * confirm exclusive release. Web may then take the separate audio path. */
    fm_scan_t scan2={.running=true}; web_audio_t a2; player_t p2;
    audio_port_t port2=web_audio_port(&a2,(audio_port_t){.start=fm_start,.stop=fm_stop,.poll=fm_poll},&catalog,&scan2);
    player_init(&p2,port2);
    assert(player_request(&p2,RADIO_WEB,0,20));
    scan2.running=false; atomic_store(&scan2.failed,true);
    atomic_store(&scan2.released,true);
    player_poll(&p2,21);
    assert(a2.web.running && p2.status==PLAYER_STARTING);
    player_stop(&p2,22); a2.web.running=false; a2.web.safe=true;
    player_poll(&p2,23); assert(p2.status==PLAYER_STOPPED);
    fm_scan_t scan3={.running=true}; web_audio_t a3; player_t p3;
    audio_port_t port3=web_audio_port(&a3,(audio_port_t){.start=fm_start,.stop=fm_stop,.poll=fm_poll},&catalog,&scan3);
    player_init(&p3,port3);
    assert(player_request(&p3,RADIO_WEB,0,30));
    scan3.running=false; atomic_store(&scan3.failed,true);
    player_poll(&p3,31); assert(p3.status==PLAYER_FAULT);
    fm_scan_t scan4={0}; atomic_store(&scan4.failed,true);
    web_audio_t a4; player_t p4;
    audio_port_t port4=web_audio_port(&a4,(audio_port_t){.start=fm_start,.stop=fm_stop,.poll=fm_poll},&catalog,&scan4);
    player_init(&p4,port4);
    (void)player_request(&p4,RADIO_WEB,0,40);
    assert(!a4.web.running);
    puts("WEB_AUDIO_TEST_OK"); return 0;
}
