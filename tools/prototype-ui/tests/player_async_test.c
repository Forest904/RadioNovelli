#include "core/player.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if(!(x)) { fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x); exit(1); } } while(0)
typedef struct {
    unsigned starts,stops;
    bool owned, reject;
    uint32_t id,stop_id;
    audio_result_t events[32];
    unsigned head,tail;
} fake_t;
static bool start(void *ctx,radio_source_t source,unsigned item,uint32_t id,uint32_t now)
{
    (void)source; (void)item; (void)now;
    fake_t *f=ctx;
    CHECK(!f->owned); f->owned=true; ++f->starts; f->id=id;
    return !f->reject;
}
static bool stop(void *ctx,uint32_t id)
{
    fake_t *f=ctx; ++f->stops; f->stop_id=id; return false;
}
static bool poll(void *ctx,uint32_t now,audio_result_t *event)
{
    (void)now; fake_t *f=ctx;
    if(f->head==f->tail) return false;
    *event=f->events[f->head++];
    if(event->event==AUDIO_RELEASED && event->request==f->stop_id) f->owned=false;
    return true;
}
static void event(fake_t *f,uint32_t id,audio_event_t kind)
{
    CHECK(f->tail<32); f->events[f->tail++]=(audio_result_t){id,kind};
}
static void init(player_t *p,fake_t *f)
{
    memset(f,0,sizeof(*f)); player_init(p,(audio_port_t){.context=f,.start=start,.stop=stop,.poll=poll});
}
int main(void)
{
    player_t p; fake_t f; init(&p,&f);
    CHECK(player_request(&p,RADIO_FM,0,0));
    uint32_t old=f.id;
    CHECK(player_request(&p,RADIO_CD,1,20));
    CHECK(p.status==PLAYER_STOPPING && f.starts==1 && f.stops==1);
    CHECK(player_request(&p,RADIO_SD,2,30));
    CHECK(f.starts==1 && f.stops==1);
    event(&f,old,AUDIO_STARTED); player_poll(&p,40);
    CHECK(p.status==PLAYER_STOPPING);
    event(&f,f.stop_id,AUDIO_RELEASED); player_poll(&p,50);
    CHECK(f.starts==2 && p.source==RADIO_SD && p.item==2 && p.status==PLAYER_STARTING);
    event(&f,f.id,AUDIO_STARTED); player_poll(&p,60);
    CHECK(p.status==PLAYER_PLAYING);
    CHECK(player_request(&p,RADIO_WEB,0,70));
    player_stop(&p,80);
    CHECK(!p.queued && p.status==PLAYER_STOPPING);
    event(&f,f.stop_id,AUDIO_RELEASED); player_poll(&p,90);
    CHECK(p.status==PLAYER_STOPPED && f.starts==2 && !p.owned);

    init(&p,&f); player_request(&p,RADIO_FM,0,UINT32_MAX-100);
    player_poll(&p,14899);
    CHECK(p.status==PLAYER_STOPPING && p.error==PLAYER_START_TIMEOUT);
    event(&f,f.stop_id,AUDIO_RELEASED); player_poll(&p,14900);
    CHECK(p.status==PLAYER_ERROR && !p.owned);
    init(&p,&f);
    p.audio.start_timeout_ms=45000;
    p.audio.release_timeout_ms=8000;
    CHECK(player_request(&p,RADIO_FM,0,0));
    player_poll(&p,30000);
    CHECK(p.status==PLAYER_STARTING);
    player_poll(&p,45000);
    CHECK(p.status==PLAYER_STOPPING && p.error==PLAYER_START_TIMEOUT);
    player_poll(&p,52999);
    CHECK(p.status==PLAYER_STOPPING);
    player_poll(&p,53000);
    CHECK(p.status==PLAYER_FAULT);
    init(&p,&f);
    player_request(&p,RADIO_FM,0,15000);
    event(&f,f.id,AUDIO_STARTED); player_poll(&p,15001);
    event(&f,f.id,AUDIO_FAILED); player_poll(&p,15002);
    CHECK(p.status==PLAYER_STOPPING && p.error==PLAYER_PLAYBACK_FAILED);
    event(&f,f.stop_id,AUDIO_RELEASED); player_poll(&p,15003);
    CHECK(p.status==PLAYER_ERROR && !p.owned);

    init(&p,&f); player_request(&p,RADIO_FM,0,0); player_stop(&p,1);
    player_poll(&p,5001);
    CHECK(p.status==PLAYER_FAULT && p.owned);
    CHECK(!player_request(&p,RADIO_CD,0,5002) && f.starts==1);
    player_stop(&p,5003);
    event(&f,f.stop_id,AUDIO_RELEASED); player_poll(&p,5004);
    CHECK(p.status==PLAYER_FAULT); /* Requires explicit service recovery, no silent retry. */

    init(&p,&f); f.reject=true; player_request(&p,RADIO_FM,0,0);
    CHECK(p.status==PLAYER_STOPPING && f.stops==1);
    event(&f,f.stop_id,AUDIO_FAILED); player_poll(&p,1);
    CHECK(p.status==PLAYER_FAULT);

    init(&p,&f); player_request(&p,RADIO_CD,0,0);
    event(&f,f.id,AUDIO_STARTED); player_poll(&p,1);
    event(&f,f.id,AUDIO_ENDED); player_poll(&p,2);
    event(&f,f.stop_id,AUDIO_RELEASED); player_poll(&p,3);
    CHECK(p.status==PLAYER_STOPPED && f.starts==1);
    init(&p,&f); CHECK(player_request(&p,RADIO_WEB,0,0));
    event(&f,f.id,AUDIO_CONNECTED); player_poll(&p,10);
    CHECK(p.status==PLAYER_STARTING && p.progress==AUDIO_CONNECTED);
    event(&f,f.id,AUDIO_BUFFERING); player_poll(&p,20);
    CHECK(p.status==PLAYER_STARTING && p.progress==AUDIO_BUFFERING);
    event(&f,f.id,AUDIO_STARTED); player_poll(&p,30); CHECK(p.status==PLAYER_PLAYING);
    event(&f,f.id,AUDIO_BUFFERING); player_poll(&p,40); CHECK(p.status==PLAYER_STARTING);
    old=f.id; player_stop(&p,50);
    event(&f,old,AUDIO_STARTED); player_poll(&p,60); CHECK(p.status==PLAYER_STOPPING);
    event(&f,f.stop_id,AUDIO_RELEASED); player_poll(&p,70); CHECK(p.status==PLAYER_STOPPED);
    puts("PASS: exclusive owner, delayed release, latest intent, stop priority, stale result, start timeout, runtime error, failed release, end of stream, Web progress");
    return 0;
}
