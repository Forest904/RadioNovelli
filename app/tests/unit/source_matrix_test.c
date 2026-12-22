#include "src/core/player/player.h"
#include <assert.h>
#include <stdio.h>

typedef struct { uint32_t request; bool ready; unsigned starts,stops; } port_fixture_t;
static bool start(void *context,radio_source_t source,unsigned item,uint32_t request,uint32_t now)
{
    (void)source; (void)item; (void)now;
    port_fixture_t *fixture=context;
    fixture->request=request; fixture->ready=true; ++fixture->starts; return true;
}
static bool stop(void *context,uint32_t request)
{ (void)request; ++((port_fixture_t *)context)->stops; return true; }
static bool poll(void *context,uint32_t now,audio_result_t *result)
{
    (void)now;
    port_fixture_t *fixture=context;
    if(!fixture->ready) return false;
    fixture->ready=false;
    *result=(audio_result_t){fixture->request,AUDIO_STARTED};
    return true;
}
int main(void)
{
    unsigned seed=606;
    for(unsigned repetition=0;repetition<10;++repetition)
        for(unsigned pair=0;pair<RADIO_SOURCE_COUNT*RADIO_SOURCE_COUNT;++pair) {
            /* Bijective stride covers each ordered pair once per repetition. */
            unsigned index=(pair*5u+repetition*7u)%36u;
            unsigned from=index/RADIO_SOURCE_COUNT;
            unsigned to=index%RADIO_SOURCE_COUNT;
            seed=seed*1664525u+1013904223u;
            resource_arbiter_t resources;
            resources_init(&resources);
            port_fixture_t fixture={0};
            player_t player;
            player_init(&player,(audio_port_t){.context=&fixture,.start=start,
                .stop=stop,.poll=poll});
            player_bind_resources(&player,&resources);
            assert(player_request(&player,(radio_source_t)from,seed,1));
            player_poll(&player,2);
            assert(player.status==PLAYER_PLAYING && player.source==(radio_source_t)from);
            assert(player_request(&player,(radio_source_t)to,2,3));
            player_poll(&player,4);
            assert(player.status==PLAYER_PLAYING && player.source==(radio_source_t)to);
            assert(resources_valid(&resources,SERVICE_PLAYER,player.request,player.lease_token));
            player_stop(&player,5);
            player_stop(&player,6);
            assert(player.status==PLAYER_STOPPED && !player.owned && !player.queued);
            for(unsigned i=0;i<SERVICE_COUNT;++i)
                assert(resources.slots[i].state==LEASE_FREE);
            assert(fixture.starts==2 && fixture.stops==2);
        }
    puts("PASS 360 directional player transitions, seed=606, repeated Stop and lease release");
}
