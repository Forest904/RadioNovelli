#ifndef PLAYER_FIXTURE_H
#define PLAYER_FIXTURE_H
#include "src/core/player/player.h"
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
#endif
