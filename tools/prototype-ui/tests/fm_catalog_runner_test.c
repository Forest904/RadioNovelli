#include "platform/fm_catalog_runner.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned starts,cancels;
static unsigned cache_starts;
static bool release_safe;
static unsigned audio_starts;
static bool audio_start(void *context,radio_source_t source,unsigned item,
                        uint32_t request,uint32_t now_ms)
{
    (void)context; (void)source; (void)item; (void)request; (void)now_ms;
    ++audio_starts;
    return true;
}
static bool audio_stop(void *context,uint32_t request)
{ (void)context; (void)request; return true; }
static bool audio_poll(void *context,uint32_t now_ms,audio_result_t *result)
{ (void)context; (void)now_ms; (void)result; return false; }

void fm_scan_init(fm_scan_t *s)
{
    memset(s,0,sizeof(*s));
    atomic_init(&s->cancel,false);
    atomic_init(&s->done,false);
    atomic_init(&s->count,0);
    atomic_init(&s->complete,false);
    atomic_init(&s->failed,false);
    atomic_init(&s->released,false);
}
bool fm_scan_start(fm_scan_t *s)
{ ++starts; s->running=true; return true; }
void fm_scan_cancel(fm_scan_t *s)
{ ++cancels; atomic_store(&s->cancel,true); }
void fm_scan_poll(fm_scan_t *s)
{
    if(atomic_load(&s->cancel)) {
        s->running=false;
        atomic_store(&s->done,true);
        atomic_store(&s->released,release_safe);
    }
}
void fm_scan_reset(fm_scan_t *s)
{ atomic_store(&s->count,0); s->complete=s->failed=false; }
station_cache_status_t station_cache_load(const char *path,station_kind_t kind,station_cache_t *out)
{ (void)path; (void)kind; (void)out; return CACHE_MISSING; }
void station_cache_writer_init(station_cache_writer_t *w)
{ memset(w,0,sizeof(*w)); atomic_init(&w->done,false); }
bool station_cache_writer_poll(station_cache_writer_t *w)
{ (void)w; return false; }
bool station_cache_writer_start(station_cache_writer_t *w,const station_cache_t *s)
{ (void)w; (void)s; ++cache_starts; return false; }
bool station_cache_writer_close(station_cache_writer_t *w)
{ (void)w; return true; }

static void scan_to_player(bool safe)
{
    starts=cancels=audio_starts=0;
    release_safe=safe;
    resource_arbiter_t resources;
    player_t player;
    controls_t controls;
    app_runtime_t runtime;
    static fm_catalog_runner_t runner;
    radio_catalog_t catalog={0};
    resources_init(&resources);
    player_init(&player,(audio_port_t){.start=audio_start,.stop=audio_stop,
                                      .poll=audio_poll});
    player_bind_resources(&player,&resources);
    controls_init(&controls);
    app_runtime_init(&runtime,&player,&controls,&resources);
    fm_catalog_runner_init(&runner,true,&catalog);
    fm_catalog_runner_start(&runner,&runtime);
    assert(starts==1 && fm_catalog_runner_running(&runner));
    assert(app_runtime_play(&runtime,RADIO_DAB,0,10,(app_play_guard_t){0}));
    app_runtime_step(&runtime,11);
    assert(player.lease_waiting && audio_starts==0);
    app_scan_inputs_t input={.player_lease_waiting=true};
    (void)fm_catalog_runner_step(&runner,&runtime,input,false);
    assert(cancels && starts==1 && !fm_catalog_runner_running(&runner));
    app_runtime_step(&runtime,12);
    if(safe) assert(audio_starts==1 && !player.lease_waiting);
    else assert(audio_starts==0 && player.lease_waiting &&
                resources.slots[SERVICE_SCAN].state==LEASE_UNCERTAIN);
    assert(starts==1);
    if(!safe) {
        assert(!fm_catalog_runner_close(&runner,&runtime));
        uint64_t token=resources.slots[SERVICE_SCAN].token;
        atomic_store(&runner.scan.released,true); /* Later independent safety evidence. */
        assert(resources_release_confirm(&resources,SERVICE_SCAN,token));
        app_runtime_step(&runtime,13);
        assert(audio_starts==1);
    }
    app_runtime_stop(&runtime,14);
    assert(fm_catalog_runner_close(&runner,&runtime));
    fm_catalog_runner_close_writer(&runner,&runtime);
}

int main(void)
{
    scan_to_player(true);
    scan_to_player(false);
    resource_arbiter_t resources;
    player_t player;
    controls_t controls;
    app_runtime_t runtime;
    static fm_catalog_runner_t runner;
    radio_catalog_t catalog={0};
    resources_init(&resources);
    player_init(&player,(audio_port_t){.start=audio_start,.stop=audio_stop,.poll=audio_poll});
    player_bind_resources(&player,&resources);
    controls_init(&controls);
    app_runtime_init(&runtime,&player,&controls,&resources);
    fm_catalog_runner_init(&runner,true,&catalog);
    runner.scan_enabled=false;
    runner.scan_recorded=true;
    runner.cache_pending=true;
    runner.cache_request_id=1;
    (void)fm_catalog_runner_step(&runner,&runtime,(app_scan_inputs_t){0},false);
    assert(cache_starts==1 && runner.cache_blocked && runner.cache_error_display);
    assert(resources.slots[SERVICE_CACHE].state==LEASE_UNCERTAIN);
    assert(!app_runtime_storage_confirmed(&runtime,false));
    puts("FM runner tuner ownership passed");
    return 0;
}
