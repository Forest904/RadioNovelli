#include "src/platform/tuner/fm_catalog_runner.h"
#include "src/platform/workers/shutdown_worker.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static unsigned starts,cancels;
static unsigned cache_starts;
static bool writer_succeeds;
static station_cache_status_t cache_load_status=CACHE_MISSING;
static bool release_safe;
static atomic_bool hold_poll,poll_entered,release_poll;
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
{ ++starts; s->running=true; s->cancel=s->done=s->released=false; return true; }
void fm_scan_cancel(fm_scan_t *s)
{ if(s->running) { ++cancels; atomic_store(&s->cancel,true); } }
void fm_scan_poll(fm_scan_t *s)
{
    if(atomic_load(&hold_poll)) {
        atomic_store(&poll_entered,true);
        while(!atomic_load(&release_poll)) {
            const struct timespec delay={0,1000000}; nanosleep(&delay,NULL);
        }
    }
    if(atomic_load(&s->cancel)) {
        s->running=false;
        atomic_store(&s->done,true);
        atomic_store(&s->released,release_safe);
    }
}
static bool close_scanner_worker(void *context)
{ return fm_catalog_runner_close_hardware(context); }
void fm_scan_reset(fm_scan_t *s)
{ atomic_store(&s->count,0); s->complete=s->failed=false; }
station_cache_status_t station_cache_load(const char *path,station_kind_t kind,station_cache_t *out)
{
    (void)path;
    if(kind==STATION_DAB) return CACHE_MISSING;
    if(cache_load_status==CACHE_RECOVERED) {
        *out=(station_cache_t){.kind=STATION_FM,.count=1,.generation=3};
        out->entries[0].key=87600;
        snprintf(out->entries[0].name,sizeof(out->entries[0].name),"Ultima valida");
    }
    return cache_load_status;
}
void station_cache_writer_init(station_cache_writer_t *w)
{ memset(w,0,sizeof(*w)); atomic_init(&w->done,false); }
bool station_cache_writer_poll(station_cache_writer_t *w)
{ if(w->running) { w->running=false; w->success=true; return true; } return false; }
bool station_cache_writer_start(station_cache_writer_t *w,const station_cache_t *s)
{ ++cache_starts; w->snapshot=*s; w->running=writer_succeeds; return writer_succeeds; }
bool station_cache_writer_close(station_cache_writer_t *w)
{ (void)w; return true; }
bool station_cache_dab_hash(const uint8_t info[8],unsigned char hash[32])
{ memset(hash,0,32); memcpy(hash,info,8); return true; }

static void scan_to_player(bool safe,bool scan_failed)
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
    assert(!runner.scan_enabled && starts==0);
    fm_catalog_runner_start(&runner,&runtime);
    assert(starts==0 && !fm_catalog_runner_running(&runner));
    assert(fm_catalog_runner_close(&runner,&runtime));
    runner.scan_enabled=true; /* Explicit scan request. */
    fm_catalog_runner_start(&runner,&runtime);
    assert(starts==1 && fm_catalog_runner_running(&runner));
    runner.scan.failed=scan_failed;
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

static void close_observed_only_after_hardware(void)
{
    starts=cancels=0; release_safe=true;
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
    runner.scan_enabled=true;
    fm_catalog_runner_start(&runner,&runtime);
    assert(resources_active(&resources,SERVICE_SCAN));
    runner.scan.failed=true; /* Catalog failure does not retain hardware. */
    assert(fm_catalog_runner_close_hardware(&runner));
    assert(resources_active(&resources,SERVICE_SCAN));
    assert(fm_catalog_runner_close_observe(&runner,&runtime,true));
    assert(!resources_active(&resources,SERVICE_SCAN));
}

static void held_scanner_keeps_lease(void)
{
    starts=cancels=0; release_safe=true;
    atomic_store(&hold_poll,true);
    atomic_store(&poll_entered,false);
    atomic_store(&release_poll,false);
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
    runner.scan_enabled=true;
    fm_catalog_runner_start(&runner,&runtime);
    shutdown_worker_t worker={0};
    assert(shutdown_worker_start(&worker,close_scanner_worker,&runner));
    for(unsigned i=0;i<1000 && !atomic_load(&poll_entered);++i) {
        const struct timespec delay={0,1000000}; nanosleep(&delay,NULL);
    }
    assert(atomic_load(&poll_entered));
    assert(!shutdown_worker_poll(&worker,NULL));
    assert(resources_active(&resources,SERVICE_SCAN));
    atomic_store(&release_poll,true);
    bool joined=false,safe=false;
    for(unsigned i=0;i<1000 && !joined;++i) {
        joined=shutdown_worker_poll(&worker,&safe);
        if(!joined) { const struct timespec delay={0,1000000}; nanosleep(&delay,NULL); }
    }
    assert(joined && safe && resources_active(&resources,SERVICE_SCAN));
    assert(fm_catalog_runner_close_observe(&runner,&runtime,safe));
    assert(!resources_active(&resources,SERVICE_SCAN));
    atomic_store(&hold_poll,false);
}

static void rds_name_updates_only_a_matching_catalog_entry(void)
{
    static fm_catalog_runner_t runner;
    radio_catalog_t catalog={0};
    fm_catalog_runner_init(&runner,true,&catalog);
    runner.have_cache=true;
    runner.cache.kind=STATION_FM;
    runner.cache.count=1;
    runner.cache.entries[0].key=87600;
    runner.displayed=1;
    runner.cache_generation=7;
    runner.items[0]=(radio_item_t){runner.titles[0],runner.details[0],87600};
    catalog.sources[RADIO_FM]=(radio_collection_t){runner.items,1};
    snprintf(runner.titles[0],sizeof(runner.titles[0]),"FM 87,60");
    fm_rds_t rds={.frequency=87900,.pi=0x5201,.sample_generation=1,.valid=true};
    snprintf(rds.name,sizeof(rds.name),"Radio Uno");
    assert(!fm_catalog_runner_observe_rds(&runner,&rds,false));
    assert(!strcmp(catalog.sources[RADIO_FM].items[0].title,"FM 87,60"));
    rds.frequency=87600;
    rds.sample_generation=2;
    assert(!fm_catalog_runner_observe_rds(&runner,&rds,false));
    assert(!fm_catalog_runner_observe_rds(&runner,&rds,false)); /* UI polls same sample. */
    assert(!strcmp(catalog.sources[RADIO_FM].items[0].title,"FM 87,60"));
    rds.sample_generation=3;
    snprintf(rds.name,sizeof(rds.name),"PS temporaneo");
    assert(!fm_catalog_runner_observe_rds(&runner,&rds,false));
    rds.sample_generation=4;
    snprintf(rds.name,sizeof(rds.name),"Radio Uno");
    assert(!fm_catalog_runner_observe_rds(&runner,&rds,false));
    rds.sample_generation=5;
    fm_rds_t absent={0}; /* Stop/tune gap must break name confirmation. */
    assert(!fm_catalog_runner_observe_rds(&runner,&absent,false));
    assert(!fm_catalog_runner_observe_rds(&runner,&rds,false));
    rds.sample_generation=6;
    assert(fm_catalog_runner_observe_rds(&runner,&rds,false));
    assert(!strcmp(catalog.sources[RADIO_FM].items[0].title,"Radio Uno"));
    assert(!strcmp(runner.cache.entries[0].name,"Radio Uno"));
    assert(runner.cache.generation==8 && runner.cache_pending);
    assert(!fm_catalog_runner_observe_rds(&runner,&rds,false));
}

static void recovered_cache_is_read_only(void)
{
    cache_load_status=CACHE_RECOVERED;
    static fm_catalog_runner_t runner;
    radio_catalog_t catalog={0};
    fm_catalog_runner_init(&runner,true,&catalog);
    assert(runner.have_cache && runner.cache_blocked &&
           runner.cache_loaded_display && runner.cache_error_display);
    assert(catalog.sources[RADIO_FM].count==1 &&
           !strcmp(catalog.sources[RADIO_FM].items[0].title,"Ultima valida"));
    cache_load_status=CACHE_MISSING;
}

static void explicit_stop_preserves_catalog(void)
{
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
    cache_load_status=CACHE_RECOVERED;
    fm_catalog_runner_init(&runner,true,&catalog);
    cache_load_status=CACHE_MISSING;
    unsigned before=starts, writes=cache_starts;
    release_safe=true;
    app_runtime_scan_rescan(&runtime,1);
    app_runtime_step(&runtime,2);
    (void)fm_catalog_runner_step(&runner,&runtime,(app_scan_inputs_t){0},false);
    assert(runner.scan.running && starts==before+1);
    runner.scan.frequencies[0]=94200;
    atomic_store(&runner.scan.count,1);
    app_runtime_stop(&runtime,3);
    app_runtime_stop(&runtime,3);
    for(unsigned i=0;i<3;i++) {
        app_runtime_step(&runtime,4+i);
        (void)fm_catalog_runner_step(&runner,&runtime,(app_scan_inputs_t){0},false);
    }
    assert(!runner.scan.running && !runner.scan_enabled && starts==before+1);
    assert(!resources_active(&resources,SERVICE_SCAN));
    assert(cache_starts==writes && runner.cache.generation==3);
    assert(catalog.sources[RADIO_FM].count==1 && catalog.sources[RADIO_FM].items[0].frequency_khz==87600);
    assert(fm_catalog_runner_close(&runner,&runtime));
}

static void dab_refresh_publication_and_cancel(void)
{
    resource_arbiter_t resources;
    player_t player; controls_t controls; app_runtime_t runtime;
    static fm_catalog_runner_t runner;
    radio_catalog_t catalog={0};
    resources_init(&resources);
    player_init(&player,(audio_port_t){.start=audio_start,.stop=audio_stop,.poll=audio_poll});
    player_bind_resources(&player,&resources); controls_init(&controls);
    app_runtime_init(&runtime,&player,&controls,&resources);
    fm_catalog_runner_init(&runner,true,&catalog);
    writer_succeeds=release_safe=true;
    for(unsigned cycle=0;cycle<3;++cycle) {
        app_runtime_dab_refresh(&runtime,cycle*10,cycle==1);
        app_runtime_step(&runtime,cycle*10+1);
        (void)fm_catalog_runner_step(&runner,&runtime,(app_scan_inputs_t){0},false);
        assert(runner.scan.running && runner.scan.mode==(cycle==1?2u:1u));
        assert(!runtime.dab_verified);
        if(cycle==1) {
            app_runtime_stop(&runtime,12);
        } else {
            runner.scan.running=false; runner.scan.done=runner.scan.released=true;
            runner.scan.complete=true; runner.scan.count=cycle==0?1:0;
            const uint8_t info[]={0,1,0,0,0x52,1,0x51,0x11};
            memcpy(runner.scan.dab_info[0],info,8);
            strcpy(runner.scan.names[0],"R1"); strcpy(runner.scan.ensembles[0],"M1");
        }
        (void)fm_catalog_runner_step(&runner,&runtime,(app_scan_inputs_t){0},false);
        (void)fm_catalog_runner_step(&runner,&runtime,(app_scan_inputs_t){0},false);
        assert(!resources_active(&resources,SERVICE_SCAN));
        assert(catalog.sources[RADIO_DAB].count==(cycle<2?1u:0u));
        assert(runner.dab_generation==(cycle<2?1u:2u));
        assert(runtime.dab_verified==(cycle!=1));
        if(cycle<2) assert(!strcmp(catalog.sources[RADIO_DAB].items[0].title,"R1"));
    }
    assert(!resources_active(&resources,SERVICE_CACHE));
    writer_succeeds=false; cache_starts=0;
}

int main(void)
{
    scan_to_player(true,false);
    scan_to_player(true,true);
    scan_to_player(false,false);
    close_observed_only_after_hardware();
    held_scanner_keeps_lease();
    rds_name_updates_only_a_matching_catalog_entry();
    recovered_cache_is_read_only();
    explicit_stop_preserves_catalog();
    dab_refresh_publication_and_cancel();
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
