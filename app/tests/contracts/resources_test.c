#include "src/core/resources/resources.h"
#include "src/core/player/player.h"
#include <assert.h>
#include <stdio.h>
typedef struct { unsigned starts,stops; } fake_audio_t;
static unsigned decisions;
static resource_result_t last_result;
static resource_service_t last_blocker;
static uint64_t last_token;
static void decision(void *context,resource_service_t service,uint64_t generation,
    resource_result_t result,resource_service_t blocker,resource_mask_t mask,uint64_t token)
{
    (void)context; (void)service; (void)generation; (void)mask;
    ++decisions; last_result=result; last_blocker=blocker; last_token=token;
}
static bool start(void *context,radio_source_t source,unsigned item,uint32_t request,uint32_t now)
{ (void)source; (void)item; (void)request; (void)now; ++((fake_audio_t *)context)->starts; return true; }
static bool stop(void *context,uint32_t request)
{ (void)request; ++((fake_audio_t *)context)->stops; return true; }
static bool poll(void *context,uint32_t now,audio_result_t *result)
{ (void)context; (void)now; (void)result; return false; }

int main(void)
{
    resource_arbiter_t a; resources_init(&a);
    a.decision_observer=decision;
    resource_grant_t scan=resources_request(&a,SERVICE_SCAN,1,RESOURCE_TUNER,true);
    assert(scan.result==RESOURCE_GRANTED && resources_valid(&a,SERVICE_SCAN,1,scan.token));
    resource_grant_t fm=resources_request(&a,SERVICE_PLAYER,1,RESOURCE_TUNER|RESOURCE_AUDIO,true);
    assert(fm.result==RESOURCE_PENDING && fm.blocker==SERVICE_SCAN);
    assert(decisions==1 && last_result==RESOURCE_PENDING && last_blocker==SERVICE_SCAN && last_token==scan.token);
    assert(!resources_mask(&a,SERVICE_PLAYER) || a.slots[SERVICE_PLAYER].state==LEASE_PENDING);
    resource_grant_t cd=resources_request(&a,SERVICE_PLAYER,2,RESOURCE_AUDIO,true);
    assert(cd.result==RESOURCE_PENDING && cd.blocker==SERVICE_SCAN);
    assert(resources_retry(&a,SERVICE_PLAYER,1).result==RESOURCE_STALE);
    assert(last_result==RESOURCE_STALE);
    assert(resources_release_request(&a,SERVICE_SCAN,scan.token));
    assert(resources_uncertain(&a,SERVICE_SCAN,scan.token));
    assert(resources_retry(&a,SERVICE_PLAYER,2).result==RESOURCE_PENDING);
    assert(!resources_release_confirm(&a,SERVICE_SCAN,scan.token+1));
    assert(resources_release_confirm(&a,SERVICE_SCAN,scan.token));
    cd=resources_retry(&a,SERVICE_PLAYER,2);
    assert(cd.result==RESOURCE_GRANTED && resources_valid(&a,SERVICE_PLAYER,2,cd.token));
    assert(!resources_release_confirm(&a,SERVICE_PLAYER,scan.token));
    assert(resources_request(&a,SERVICE_CAMERA,1,RESOURCE_CAMERA,true).result==RESOURCE_PENDING);
    assert(resources_request(&a,SERVICE_MICROPHONE,1,RESOURCE_MICROPHONE|RESOURCE_P4,true).result==RESOURCE_PENDING);
    assert(resources_request(&a,SERVICE_NETWORK,1,RESOURCE_NETWORK_CONTROL,true).result==RESOURCE_GRANTED);
    assert(resources_request(&a,SERVICE_PREFERENCES,1,RESOURCE_P10,true).result==RESOURCE_GRANTED);
    assert(resources_request(&a,SERVICE_CACHE,1,RESOURCE_P10,false).result==RESOURCE_PENDING);
    assert(resources_request(&a,SERVICE_GALLERY,1,RESOURCE_P4_READ,false).result==RESOURCE_GRANTED);
    assert(resources_request(&a,SERVICE_SD,1,RESOURCE_SD,true).result==RESOURCE_GRANTED);
    assert(resources_release_request(&a,SERVICE_PLAYER,cd.token));
    assert(resources_release_confirm(&a,SERVICE_PLAYER,cd.token));
    assert(!resources_release_confirm(&a,SERVICE_PLAYER,cd.token));
    assert(resources_retry(&a,SERVICE_CAMERA,1).result==RESOURCE_GRANTED);
    resources_cancel_pending(&a,SERVICE_MICROPHONE,1);
    assert(a.slots[SERVICE_MICROPHONE].state==LEASE_FREE);
    resources_suspend(&a);
    assert(resources_request(&a,SERVICE_MICROPHONE,2,RESOURCE_MICROPHONE,true).result==RESOURCE_SUSPENDED);
    resources_init(&a);
    scan=resources_request(&a,SERVICE_SCAN,1,RESOURCE_TUNER,false);
    fake_audio_t fake={0}; player_t player;
    player_init(&player,(audio_port_t){.context=&fake,.start=start,.stop=stop,.poll=poll});
    player_bind_resources(&player,&a);
    assert(player_request(&player,RADIO_CD,0,1));
    assert(player.lease_waiting && fake.starts==0);
    player_stop(&player,2);
    assert(!player.owned && fake.stops==0 && a.slots[SERVICE_PLAYER].state==LEASE_FREE);
    assert(player_request(&player,RADIO_FM,0,3));
    assert(player.lease_waiting && fake.starts==0);
    assert(resources_release_request(&a,SERVICE_SCAN,scan.token));
    assert(resources_release_confirm(&a,SERVICE_SCAN,scan.token));
    player_poll(&player,4);
    assert(!player.lease_waiting && fake.starts==1 && resources_valid(&a,SERVICE_PLAYER,player.request,player.lease_token));
    player_stop(&player,5);
    assert(!player.owned && fake.stops==1 && a.slots[SERVICE_PLAYER].state==LEASE_FREE);
    resources_init(&a);
    resource_grant_t camera=resources_request(&a,SERVICE_CAMERA,1,RESOURCE_CAMERA|RESOURCE_P4,true);
    assert(camera.result==RESOURCE_GRANTED);
    assert(resources_blocker(&a,SERVICE_PLAYER,RESOURCE_AUDIO)==SERVICE_CAMERA);
    assert(resources_active(&a,SERVICE_CAMERA));
    assert(resources_request(&a,SERVICE_GALLERY,1,RESOURCE_P4,true).result==RESOURCE_PENDING);
    assert(resources_request(&a,SERVICE_MIC_ARCHIVE,1,RESOURCE_P4_READ,false).result==RESOURCE_GRANTED);
    resource_grant_t prefs=resources_request(&a,SERVICE_PREFERENCES,1,RESOURCE_P10,true);
    assert(prefs.result==RESOURCE_GRANTED);
    assert(resources_request(&a,SERVICE_CACHE,1,RESOURCE_P10,false).result==RESOURCE_PENDING);
    assert(resources_release_request(&a,SERVICE_PREFERENCES,prefs.token));
    assert(resources_release_confirm(&a,SERVICE_PREFERENCES,prefs.token));
    assert(resources_retry(&a,SERVICE_CACHE,1).result==RESOURCE_GRANTED);
    resources_suspend(&a);
    assert(resources_request(&a,SERVICE_NETWORK,1,RESOURCE_NETWORK_CONTROL,true).result==RESOURCE_SUSPENDED);
    resources_resume(&a);
    assert(resources_request(&a,SERVICE_NETWORK,2,RESOURCE_NETWORK_CONTROL,true).result==RESOURCE_GRANTED);
    resources_init(&a);
    assert(resources_final_preferences(&a,1).result==RESOURCE_INVALID);
    resource_grant_t active=resources_request(&a,SERVICE_CAMERA,3,RESOURCE_P4,true);
    resources_suspend(&a);
    assert(resources_final_preferences(&a,1).result==RESOURCE_PENDING);
    assert(resources_release_request(&a,SERVICE_CAMERA,active.token));
    assert(resources_release_confirm(&a,SERVICE_CAMERA,active.token));
    resource_grant_t final=resources_final_preferences(&a,4);
    assert(final.result==RESOURCE_GRANTED);
    assert(resources_request(&a,SERVICE_PLAYER,5,RESOURCE_AUDIO,true).result==RESOURCE_SUSPENDED);
    assert(resources_final_preferences(&a,5).result==RESOURCE_PENDING);
    assert(resources_release_request(&a,SERVICE_PREFERENCES,final.token));
    assert(resources_release_confirm(&a,SERVICE_PREFERENCES,final.token));
    assert(a.suspended);
    puts("R02 resource ownership: PASS");
    return 0;
}
