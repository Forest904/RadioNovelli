#include "src/core/audio/presets.h"
#include "src/application/runtime.h"
#include "src/services/simulation/mock_audio.h"
#include "src/core/player/fm_request.h"
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>

typedef struct { unsigned media,signals,bluetooth,camera_action,camera_item,microphone;
                 char path[128]; } transport_fixture_t;
static wifi_network_t captured_network;
static char captured_secret[WIFI_SECRET_SIZE];
static unsigned wifi_calls,cellular_calls;
static bool wifi_request(void *context,wifi_action_t action,const wifi_network_t *network,const char *secret)
{
    (void)context; (void)action;
    ++wifi_calls;
    if(network) captured_network=*network;
    if(secret) snprintf(captured_secret,sizeof(captured_secret),"%s",secret);
    return true;
}
static bool cellular_request(void *context,cellular_action_t action,const char *value)
{ (void)context; (void)action; (void)value; ++cellular_calls; return true; }
static bool media_request(void *context,cd_command_t action)
{ transport_fixture_t *f=context; f->media+=(unsigned)action+1; return true; }
static void scan_request(void *context)
{ ++((transport_fixture_t *)context)->signals; }
static bool camera_request(void *context,unsigned action,unsigned item)
{
    transport_fixture_t *f=context;
    f->camera_action=action; f->camera_item=item; return true;
}
static bool microphone_request(void *context)
{ ++((transport_fixture_t *)context)->microphone; return true; }
static bool bluetooth_request(void *context,bt_action_t action,const char *path)
{
    transport_fixture_t *f=context; f->bluetooth=(unsigned)action+1;
    snprintf(f->path,sizeof(f->path),"%s",path); return true;
}
static void encoder_sink(void *context,input_action_t action,int value,uint32_t now)
{ app_runtime_control(context,action,value,now); }
static app_snapshot_t external_observe(void *context,uint32_t now)
{ (void)now; return *(app_snapshot_t *)context; }
typedef struct { time_status_t status; app_command_kind_t last; unsigned value; char text[32]; } time_fixture_t;
static bool time_submit(void *context,app_command_kind_t kind,unsigned value,const char *text)
{
    time_fixture_t *fixture=context;
    fixture->last=kind; fixture->value=value;
    snprintf(fixture->text,sizeof(fixture->text),"%s",text?text:"");
    return true;
}
static time_status_t time_snapshot(void *context)
{ return ((time_fixture_t *)context)->status; }
typedef struct {
    pthread_mutex_t lock;
    pthread_cond_t changed;
    bool queued,entered,release,complete;
    unsigned action,item;
} camera_worker_t;
static bool camera_queue(void *context,unsigned action,unsigned item)
{
    camera_worker_t *w=context;
    pthread_mutex_lock(&w->lock);
    w->action=action; w->item=item; w->queued=true;
    pthread_cond_broadcast(&w->changed);
    pthread_mutex_unlock(&w->lock);
    return true;
}
static void *camera_worker(void *context)
{
    camera_worker_t *w=context;
    pthread_mutex_lock(&w->lock);
    while(!w->queued) pthread_cond_wait(&w->changed,&w->lock);
    w->entered=true; pthread_cond_broadcast(&w->changed);
    while(!w->release) pthread_cond_wait(&w->changed,&w->lock);
    w->complete=true;
    pthread_mutex_unlock(&w->lock);
    return NULL;
}

typedef struct {
    unsigned starts,stops;
    radio_source_t last_source;
    bool defer_release,releasing,release_clock_set;
    uint32_t release_request,release_at;
} tuner_audio_t;
static bool tuner_start(void *context,radio_source_t source,unsigned item,
                        uint32_t request,uint32_t now)
{
    (void)source; (void)item; (void)request; (void)now;
    tuner_audio_t *audio=context;
    ++audio->starts; audio->last_source=source; return true;
}
static bool tuner_stop(void *context,uint32_t request)
{
    tuner_audio_t *audio=context;
    ++audio->stops;
    if(!audio->defer_release) return true;
    audio->releasing=true; audio->release_clock_set=false;
    audio->release_request=request; return false;
}
static bool tuner_poll(void *context,uint32_t now,audio_result_t *result)
{
    tuner_audio_t *audio=context;
    if(!audio->releasing) return false;
    if(!audio->release_clock_set) {
        audio->release_at=now+40; audio->release_clock_set=true;
    }
    if(now<audio->release_at) return false;
    audio->releasing=false;
    *result=(audio_result_t){audio->release_request,AUDIO_RELEASED};
    return true;
}
static audio_port_t tuner_port(tuner_audio_t *audio)
{ return (audio_port_t){.context=audio,.start=tuner_start,.stop=tuner_stop,.poll=tuner_poll}; }

static void tuner_ownership(void)
{
    for(unsigned source=RADIO_FM;source<=RADIO_DAB;++source) {
        resource_arbiter_t resources;
        tuner_audio_t audio={0};
        player_t player;
        controls_t controls;
        app_runtime_t app;
        resources_init(&resources);
        player_init(&player,tuner_port(&audio));
        player_bind_resources(&player,&resources);
        controls_init(&controls);
        app_runtime_init(&app,&player,&controls,&resources);
        assert(app_runtime_scan_acquire(&app));
        uint64_t token=app_runtime_scan_token(&app);
        assert(token && resources_valid(&resources,SERVICE_SCAN,
                                         app.scan_generation,token));
        ++resources.slots[SERVICE_SCAN].token;
        app_runtime_scan_finished(&app,true);
        assert(app_runtime_scan_token(&app)==token);
        resources.slots[SERVICE_SCAN].token=token;
        assert(!app_runtime_scan_acquire(&app));
        assert(app_runtime_play(&app,(radio_source_t)source,
            source==RADIO_FM?fm_request(94200,0):0,10,(app_play_guard_t){0}));
        app_runtime_step(&app,11);
        assert(player.lease_waiting && audio.starts==0);
        assert(resources_blocker(&resources,SERVICE_PLAYER,
            player_resource_mask((radio_source_t)source))==SERVICE_SCAN);
        app_runtime_scan_finished(&app,false);
        assert(resources.slots[SERVICE_SCAN].state==LEASE_UNCERTAIN);
        app_runtime_step(&app,12);
        assert(player.lease_waiting && audio.starts==0);
        assert(!app_runtime_scan_acquire(&app));
        assert(resources_release_confirm(&resources,SERVICE_SCAN,token));
        app_runtime_step(&app,13);
        assert(!player.lease_waiting && audio.starts==1);
        app_runtime_stop(&app,14);
    }
    resource_arbiter_t resources;
    tuner_audio_t audio={0};
    player_t player;
    controls_t controls;
    app_runtime_t app;
    resources_init(&resources);
    player_init(&player,tuner_port(&audio));
    player_bind_resources(&player,&resources);
    controls_init(&controls);
    app_runtime_init(&app,&player,&controls,&resources);
    assert(app_runtime_scan_acquire(&app));
    assert(app_runtime_play(&app,RADIO_DAB,0,20,(app_play_guard_t){0}));
    app_runtime_step(&app,21);
    assert(audio.starts==0);
    app_runtime_scan_finished(&app,true);
    app_runtime_step(&app,22);
    assert(audio.starts==1);
    app_runtime_stop(&app,23);
}

static void capture_ownership(void)
{
    for(unsigned capture=SERVICE_CAMERA;capture<=SERVICE_MICROPHONE;++capture) {
        resource_arbiter_t resources;
        tuner_audio_t audio={0};
        player_t player;
        controls_t controls;
        app_runtime_t app;
        resources_init(&resources);
        player_init(&player,tuner_port(&audio));
        player_bind_resources(&player,&resources);
        controls_init(&controls);
        app_runtime_init(&app,&player,&controls,&resources);
        assert(app_runtime_capture_plan(&app,100,1,false,false,false,true).ready);
        assert(!app_runtime_capture_plan(&app,100,1,true,false,false,true).ready);
        assert(app_runtime_capture_plan(&app,15002,1,false,false,false,true).expired);
        assert(app_runtime_capture_plan(&app,100,1,false,true,false,true).expired);
        assert(app_runtime_capture_request(&app,(resource_service_t)capture,41));
        uint64_t token=app_runtime_capture_token(&app,(resource_service_t)capture);
        assert(token && app_runtime_capture_request(&app,(resource_service_t)capture,41)==token);
        assert(resources_valid(&resources,(resource_service_t)capture,41,token));
        assert(!app_runtime_play(&app,RADIO_DAB,0,1,(app_play_guard_t){0}));
        app_runtime_capture_release(&app,(resource_service_t)capture,false);
        assert(resources.slots[capture].state==LEASE_UNCERTAIN);
        assert(!app_runtime_capture_request(&app,(resource_service_t)capture,42));
        assert(!app_runtime_play(&app,RADIO_FM,0,2,(app_play_guard_t){0}));
        assert(resources_release_confirm(&resources,(resource_service_t)capture,token));
        assert(app_runtime_capture_request(&app,(resource_service_t)capture,42));
        app_runtime_capture_release(&app,(resource_service_t)capture,true);
        assert(resources.slots[capture].state==LEASE_FREE);
        assert(app_runtime_play(&app,RADIO_DAB,0,3,(app_play_guard_t){0}));
        assert(audio.starts==1);
        app_runtime_stop(&app,4);
    }
}

static void tuner_source_transition(void)
{
    resource_arbiter_t resources;
    tuner_audio_t audio={.defer_release=true};
    player_t player;
    controls_t controls;
    app_runtime_t app;
    resources_init(&resources);
    player_init(&player,tuner_port(&audio));
    player_bind_resources(&player,&resources);
    controls_init(&controls);
    app_runtime_init(&app,&player,&controls,&resources);
    assert(app_runtime_play(&app,RADIO_FM,fm_request(94200,0),1,(app_play_guard_t){0}));
    uint64_t old_token=player.lease_token;
    assert(old_token && audio.starts==1 && audio.last_source==RADIO_FM);
    assert(app_runtime_play(&app,RADIO_DAB,0,2,(app_play_guard_t){0}));
    assert(player.status==PLAYER_STOPPING && audio.starts==1);
    assert(resources.slots[SERVICE_PLAYER].state==LEASE_RELEASING);
    assert(!app_runtime_scan_acquire(&app));
    app_runtime_step(&app,3);
    app_runtime_step(&app,42);
    assert(audio.starts==1 && resources.slots[SERVICE_PLAYER].token==old_token);
    app_runtime_step(&app,43);
    assert(audio.starts==2 && audio.last_source==RADIO_DAB);
    assert(player.lease_token!=old_token &&
        resources_valid(&resources,SERVICE_PLAYER,player.request,player.lease_token));
    assert(!app_runtime_scan_acquire(&app));
    app_runtime_stop(&app,44);
    app_runtime_step(&app,45);
    app_runtime_step(&app,85);
    assert(player.status==PLAYER_STOPPED && !player.owned);
    assert(app_runtime_scan_acquire(&app));
    app_runtime_scan_finished(&app,true);
}

static void writer_ownership(void)
{
    resource_arbiter_t resources;
    tuner_audio_t audio={0};
    player_t player;
    controls_t controls;
    app_runtime_t app;
    resources_init(&resources);
    player_init(&player,tuner_port(&audio));
    player_bind_resources(&player,&resources);
    controls_init(&controls);
    app_runtime_init(&app,&player,&controls,&resources);
    assert(app_runtime_save_feedback(&app,false,false,false,false,false)==APP_SAVE_UNCHANGED);
    assert(app_runtime_storage_confirmed(&app,false));
    assert(!app_runtime_storage_confirmed(&app,true));
    assert(app_runtime_save_feedback(&app,false,false,false,true,false)==APP_SAVE_DIRTY);
    assert(app_runtime_save_feedback(&app,true,false,true,true,false)==APP_SAVE_RUNNING);
    assert(app_runtime_save_feedback(&app,false,false,false,false,true)==APP_SAVE_CONFIRMED);
    uint64_t cache=app_runtime_writer_request(&app,SERVICE_CACHE,1);
    assert(cache && !app_runtime_writer_request(&app,SERVICE_PREFERENCES,2));
    assert(resources.slots[SERVICE_PREFERENCES].state==LEASE_PENDING);
    app_runtime_writer_finished(&app,SERVICE_CACHE,false);
    assert(resources.slots[SERVICE_CACHE].state==LEASE_UNCERTAIN);
    assert(!app_runtime_storage_confirmed(&app,false));
    assert(app_runtime_save_feedback(&app,false,false,false,true,true)==APP_SAVE_UNCONFIRMED);
    assert(!app_runtime_writer_request(&app,SERVICE_CACHE,1));
    assert(!app_runtime_writer_request(&app,SERVICE_PREFERENCES,2));
    assert(resources_release_confirm(&resources,SERVICE_CACHE,cache));
    uint64_t preferences=app_runtime_writer_request(&app,SERVICE_PREFERENCES,2);
    assert(preferences && !app_runtime_writer_request(&app,SERVICE_CACHE,3));
    app_runtime_writer_finished(&app,SERVICE_PREFERENCES,true);
    assert(resources.slots[SERVICE_PREFERENCES].state==LEASE_FREE);
    assert(app_runtime_writer_request(&app,SERVICE_CACHE,3));
    app_runtime_writer_finished(&app,SERVICE_CACHE,true);
    assert(resources.slots[SERVICE_CACHE].state==LEASE_FREE);
    assert(app_runtime_storage_confirmed(&app,false));
}

static void shutdown_gate(void)
{
    resource_arbiter_t resources;
    tuner_audio_t audio={0};
    player_t player;
    controls_t controls;
    app_runtime_t app;
    resources_init(&resources);
    player_init(&player,tuner_port(&audio));
    player_bind_resources(&player,&resources);
    controls_init(&controls);
    app_runtime_init(&app,&player,&controls,&resources);
    app_cleanup_report_t all={true,true,true,true,true,true,true,true};
    assert(!app_runtime_shutdown_confirmed(&app,all));
    assert(app_runtime_scan_acquire(&app));
    uint64_t token=app_runtime_scan_token(&app);
    controls.power=CONTROL_SHUTDOWN_PREVIEW;
    assert(!app_runtime_shutdown_confirmed(&app,all));
    app_runtime_scan_finished(&app,false);
    assert(resources.slots[SERVICE_SCAN].state==LEASE_UNCERTAIN);
    assert(!app_runtime_shutdown_confirmed(&app,all));
    assert(resources_release_confirm(&resources,SERVICE_SCAN,token));
    assert(app_runtime_shutdown_confirmed(&app,all));
    all.storage=false;
    assert(!app_runtime_shutdown_confirmed(&app,all));
}

static void scan_rescan_intent(void)
{
    resource_arbiter_t resources;
    tuner_audio_t audio={0};
    player_t player;
    controls_t controls;
    app_runtime_t app;
    resources_init(&resources);
    player_init(&player,tuner_port(&audio));
    player_bind_resources(&player,&resources);
    controls_init(&controls);
    app_runtime_init(&app,&player,&controls,&resources);
    app_scan_inputs_t scan_inputs={.scan_enabled=true};
    assert(app_runtime_scan_plan(&app,scan_inputs).start);
    scan_inputs.player_owned=true;
    assert(!app_runtime_scan_plan(&app,scan_inputs).start);
    scan_inputs.player_owned=false;
    scan_inputs.camera_busy=true;
    assert(app_runtime_scan_plan(&app,scan_inputs).cancel &&
           !app_runtime_scan_plan(&app,scan_inputs).start);
    scan_inputs.camera_busy=false;
    scan_inputs.player_lease_waiting=true;
    assert(app_runtime_scan_plan(&app,scan_inputs).cancel &&
           !app_runtime_scan_plan(&app,scan_inputs).start);
    scan_inputs.player_lease_waiting=false;
    assert(app_runtime_scan_observe(&app,true,false,false,true,false));
    app_scan_snapshot_t prior=app_runtime_scan_snapshot(&app);
    assert(!app_runtime_scan_observe(&app,true,false,false,true,false));
    assert(app_runtime_scan_observe(&app,false,true,false,false,false));
    assert(prior.running && prior.cache_loaded && !prior.complete);
    assert(app_runtime_scan_snapshot(&app).complete &&
        app_runtime_scan_snapshot(&app).revision>prior.revision);
    assert(app_runtime_play(&app,RADIO_DAB,0,1,(app_play_guard_t){0}));
    app_runtime_scan_rescan(&app,2);
    app_runtime_scan_rescan(&app,2);
    assert(!app_runtime_play(&app,RADIO_FM,fm_request(94200,0),3,(app_play_guard_t){0}));
    app_runtime_step(&app,2);
    assert(app_runtime_scan_rescan_pending(&app));
    assert(!app_runtime_play(&app,RADIO_FM,fm_request(94200,0),3,(app_play_guard_t){0}));
    assert(!app_runtime_play(&app,RADIO_DAB,0,3,(app_play_guard_t){0}));
    scan_inputs.scan_complete=true;
    assert(app_runtime_scan_acquire(&app));
    uint64_t scan_token=app_runtime_scan_token(&app);
    app_runtime_scan_finished(&app,false);
    assert(!app_runtime_scan_plan(&app,scan_inputs).reset);
    assert(!app_runtime_scan_plan(&app,scan_inputs).start);
    assert(resources_release_confirm(&resources,SERVICE_SCAN,scan_token));
    assert(app_runtime_scan_plan(&app,scan_inputs).reset &&
           app_runtime_scan_plan(&app,scan_inputs).start);
    assert(player.status==PLAYER_STOPPED && !player.owned && audio.stops==1);
    app_runtime_step(&app,3);
    app_runtime_scan_rescan_ack(&app);
    assert(!app_runtime_scan_rescan_pending(&app) && audio.starts==1);
    app.dab_revision=2;
    assert(!app_runtime_play(&app,RADIO_DAB,0,3,(app_play_guard_t){.dab_revision=1}));
    app.dab_revision=0;
    /* Stop wins over a queued refresh and cannot restart a cancelled scan. */
    app_runtime_scan_rescan(&app,4);
    app_runtime_stop(&app,5);
    app_runtime_stop(&app,5);
    scan_inputs.scan_complete=false;
    scan_inputs.scan_running=true;
    assert(!app_runtime_scan_rescan_pending(&app));
    assert(app_runtime_scan_plan(&app,scan_inputs).cancel);
    scan_inputs.scan_running=false;
    app_runtime_step(&app,6);
    assert(!app_runtime_scan_plan(&app,scan_inputs).reset);
    assert(!app_runtime_scan_plan(&app,scan_inputs).start);
    app_runtime_scan_rescan(&app,7);
    app_runtime_step(&app,8);
    assert(app_runtime_scan_plan(&app,scan_inputs).reset);
    assert(app_runtime_scan_plan(&app,scan_inputs).start);
}

static void bluetooth_target_snapshot(void)
{
    bt_state_t state={.count=2};
    char address[18],preferred[18]="AA:BB:CC:DD:EE:02";
    snprintf(state.devices[0].address,18,"AA:BB:CC:DD:EE:01");
    snprintf(state.devices[1].address,18,"%s",preferred);
    state.devices[0].connected=state.devices[0].resolved=
        state.devices[0].sink=state.devices[0].pcm=true;
    state.devices[1].connected=state.devices[1].resolved=
        state.devices[1].sink=state.devices[1].pcm=true;
    assert(app_runtime_bluetooth_target(&state,false,NULL,address));
    assert(!strcmp(address,state.devices[0].address));
    assert(app_runtime_bluetooth_target(&state,true,preferred,address));
    assert(!strcmp(address,preferred));
    state.devices[1].pcm=false;
    assert(!app_runtime_bluetooth_target(&state,true,preferred,address));
    assert(!address[0]);
}

typedef struct { uint32_t request; bool pending; unsigned starts,stops; } r06_audio_t;
static bool r06_start(void *context,radio_source_t source,unsigned item,
                      uint32_t request,uint32_t now)
{
    (void)source; (void)item; (void)now;
    r06_audio_t *audio=context;
    audio->request=request; audio->pending=true; ++audio->starts;
    return true;
}
static bool r06_stop(void *context,uint32_t request)
{
    (void)request;
    r06_audio_t *audio=context;
    audio->pending=false; ++audio->stops;
    return true;
}
static bool r06_poll(void *context,uint32_t now,audio_result_t *result)
{
    (void)now;
    r06_audio_t *audio=context;
    if(!audio->pending) return false;
    audio->pending=false;
    *result=(audio_result_t){audio->request,AUDIO_STARTED};
    return true;
}
static void r06_eight_function_sequence(void)
{
    resource_arbiter_t resources;
    r06_audio_t audio={0};
    player_t player;
    controls_t controls;
    app_runtime_t app;
    resources_init(&resources);
    player_init(&player,(audio_port_t){.context=&audio,.start=r06_start,
        .stop=r06_stop,.poll=r06_poll});
    player_bind_resources(&player,&resources);
    controls_init(&controls);
    app_runtime_init(&app,&player,&controls,&resources);
    assert(app_runtime_play(&app,RADIO_FM,fm_request(94200,0),1,(app_play_guard_t){0}));
    app_runtime_step(&app,2);
    assert(player.status==PLAYER_PLAYING);
    assert(!app_runtime_scan_acquire(&app));
    assert(app_runtime_play(&app,RADIO_DAB,0,3,(app_play_guard_t){.dab_legacy_unverified=true})==false);
    assert(app_runtime_play(&app,RADIO_DAB,0,4,(app_play_guard_t){0}));
    app_runtime_step(&app,5);
    assert(player.status==PLAYER_PLAYING && player.source==RADIO_DAB);
    app_runtime_stop(&app,6); app_runtime_step(&app,7);
    assert(!player.owned && app_runtime_scan_acquire(&app));
    assert(app_runtime_play(&app,RADIO_FM,fm_request(94200,0),8,(app_play_guard_t){0}));
    assert(player.lease_waiting);
    app_runtime_scan_finished(&app,true);
    app_runtime_step(&app,9);
    app_runtime_stop(&app,10); app_runtime_step(&app,11);
    assert(app_runtime_play(&app,RADIO_CD,0,12,(app_play_guard_t){0}));
    app_runtime_step(&app,13);
    assert(player.status==PLAYER_PLAYING);
    app_runtime_stop(&app,14); app_runtime_step(&app,15);
    assert(app_runtime_capture_request(&app,SERVICE_CAMERA,16));
    uint64_t camera=app_runtime_capture_token(&app,SERVICE_CAMERA);
    app_runtime_capture_observed(&app,SERVICE_CAMERA,true,true,false,true);
    assert(app_runtime_video_snapshot(&app).source.kind==VIDEO_CAMERA);
    assert(app_runtime_video_snapshot(&app).state==VIDEO_PLAYING);
    assert(!app_runtime_play(&app,RADIO_WEB,0,17,(app_play_guard_t){0}));
    app_runtime_capture_release(&app,SERVICE_CAMERA,false);
    assert(resources.slots[SERVICE_CAMERA].state==LEASE_UNCERTAIN);
    assert(app_runtime_video_snapshot(&app).state==VIDEO_UNCERTAIN);
    assert(!app_runtime_play(&app,RADIO_WEB,0,18,(app_play_guard_t){0}));
    assert(resources_release_confirm(&resources,SERVICE_CAMERA,camera));
    assert(app_runtime_play(&app,RADIO_WEB,0,19,(app_play_guard_t){0}));
    app_runtime_step(&app,20);
    assert(app_runtime_play(&app,RADIO_SD,0,21,(app_play_guard_t){0}));
    app_runtime_step(&app,22);
    assert(player.status==PLAYER_PLAYING && player.source==RADIO_SD);
    app_runtime_stop(&app,23); app_runtime_step(&app,24);
    assert(app_runtime_capture_request(&app,SERVICE_MICROPHONE,25));
    assert(!app_runtime_play(&app,RADIO_BROWSER,0,26,(app_play_guard_t){0}));
    app_runtime_capture_release(&app,SERVICE_MICROPHONE,true);
    assert(app_runtime_play(&app,RADIO_BROWSER,0,27,(app_play_guard_t){0}));
    app_runtime_step(&app,28);
    assert(player.status==PLAYER_PLAYING && player.source==RADIO_BROWSER);
    app_runtime_stop(&app,29); app_runtime_stop(&app,30); app_runtime_step(&app,31);
    assert(player.status==PLAYER_STOPPED && !player.owned);
    for(unsigned i=0;i<SERVICE_COUNT;++i) assert(resources.slots[i].state==LEASE_FREE);
    assert(audio.starts>=7 && audio.stops>=7);
}

static eq_preferences_t published;
static void observe_eq(eq_preferences_t eq) { published=eq; }

static void verify_factory(app_runtime_t *app)
{
    eq_preferences_t original=app_runtime_preferences_snapshot(app).eq;
    app->ports.eq_change=observe_eq;
    app_runtime_equalizer(app,(eq_preferences_t){.route=3});
    assert(!app_runtime_factory(app,EQ_CUSTOM));
    for(unsigned i=0;i<EQ_CUSTOM;i++) {
        assert(app_runtime_factory(app,i));
        assert(eq_identify(&published)==i && published.route==3);
        app_runtime_compare(app,true);
        assert(eq_identify(&published)==EQ_NATURAL && published.route==3);
        eq_preferences_t saved=app_runtime_preferences_snapshot(app).eq;
        assert(eq_identify(&saved)==i);
        app_runtime_compare(app,false);
        assert(eq_identify(&published)==i);
    }
    app_runtime_equalizer(app,original);
    app->ports.eq_change=NULL;
}

int main(void)
{
    r06_eight_function_sequence();
    tuner_ownership();
    capture_ownership();
    tuner_source_transition();
    writer_ownership();
    shutdown_gate();
    scan_rescan_intent();
    bluetooth_target_snapshot();
    resource_arbiter_t resources;
    mock_audio_t mock={0};
    player_t player;
    controls_t controls;
    app_runtime_t app;
    resources_init(&resources);
    player_init(&player,mock_audio_port(&mock));
    player_bind_resources(&player,&resources);
    controls_init(&controls);
    app_runtime_init(&app,&player,&controls,&resources);
    verify_factory(&app);
    unsigned saved_volume=controls.volume;
    app_runtime_display_wake_control(&app,INPUT_VOLUME,10);
    assert(!controls.muted && controls.volume==saved_volume);
    app_runtime_display_wake_control(&app,INPUT_MUTE,20);
    assert(controls.muted && controls.volume==saved_volume);
    app_runtime_display_wake_control(&app,INPUT_MUTE,30);
    assert(controls.muted && !player.owned);
    app_runtime_control(&app,INPUT_MUTE,0,40);
    assert(!controls.muted && controls.volume==saved_volume);
    assert(!app_runtime_display_should_dim(&app,false,false,false,false,60,59999,0));
    assert(app_runtime_display_should_dim(&app,false,false,false,false,60,60000,0));
    app.browser_flow.youtube=true;
    app.browser_flow.waiting=true;
    assert(!app_runtime_display_should_dim(&app,false,false,false,false,60,120000,0));
    app.browser_flow.waiting=false;
    app.browser_flow.visible=true;
    assert(!app_runtime_display_should_dim(&app,false,false,false,false,60,180000,0));
    app.browser_flow.visible=false;
    assert(app_runtime_display_should_dim(&app,false,false,false,false,60,180000,0));
    app.browser_flow.youtube=false;
    assert(!app_runtime_display_should_dim(&app,false,true,false,false,60,60000,0));
    assert(!app_runtime_shutdown_notice_due(&app,2000));
    controls.power=CONTROL_SHUTDOWN_PREVIEW;
    assert(!app_runtime_shutdown_notice_due(&app,2000));
    controls.power=CONTROL_AWAKE;
    app_runtime_control(&app,INPUT_POWER_LONG,0,3000);
    assert(!app_runtime_shutdown_notice_due(&app,4999));
    assert(app_runtime_shutdown_notice_due(&app,5000));
    controls.power=CONTROL_AWAKE;
    time_fixture_t time_fixture={0};
    assert(!app_runtime_time_available(&app));
    app_runtime_bind_time(&app,&time_fixture,time_submit,time_snapshot);
    assert(app_runtime_time_available(&app));
    assert(app_runtime_time(&app,APP_TIME_SET,0,"2026-10-20 12:00"));
    assert(time_fixture.last==APP_TIME_SET && !strcmp(time_fixture.text,"2026-10-20 12:00"));
    snprintf(time_fixture.status.local,sizeof(time_fixture.status.local),"12:00");
    app_runtime_step(&app,0);
    assert(!strcmp(app_runtime_time_snapshot(&app).local,"12:00"));
    snprintf(time_fixture.status.local,sizeof(time_fixture.status.local),"13:00");
    assert(!strcmp(app_runtime_time_snapshot(&app).local,"12:00"));
    app_snapshot_t external={.revision=1,.request_id=21,.generation=2,
        .desired=APP_NETWORK,.observed=APP_RUNNING};
    app_runtime_bind_external(&app,APP_EXTERNAL_NETWORK,&external,external_observe);
    app_runtime_step(&app,0);
    assert(app_snapshot(&app.coordinator).external[APP_EXTERNAL_NETWORK].id==21);
    assert(player.status==PLAYER_STOPPED && mock.starts==0);
    assert(app_runtime_play(&app,RADIO_FM,0,10,(app_play_guard_t){0}));
    app_runtime_step(&app,260);
    assert(player.status==PLAYER_PLAYING);
    app_runtime_control(&app,INPUT_POWER_SHORT,0,300);
    app_runtime_step(&app,300);
    assert(resources.suspended && !player.queued);
    app_runtime_wake(&app);
    app_runtime_step(&app,600);
    assert(!resources.suspended && mock.starts==1);
    assert(player.status==PLAYER_STOPPED);
    assert(!app_runtime_play(&app,RADIO_DAB,0,601,
                             (app_play_guard_t){.dab_legacy_unverified=true}));
    assert(!app_runtime_play(&app,RADIO_WEB,0,601,
                             (app_play_guard_t){.web_network_busy=true}));
    app_runtime_control(&app,INPUT_VOLUME,5,602);
    assert(controls.volume==30);
    app_runtime_stop(&app,603);

    /* Touch Stop and encoder standby enter the same player stop path. The
     * first wake changes power only and must not enqueue another play. */
    resource_arbiter_t other_resources;
    mock_audio_t other_mock={0};
    player_t other_player;
    controls_t other_controls;
    app_runtime_t other;
    resources_init(&other_resources);
    player_init(&other_player,mock_audio_port(&other_mock));
    player_bind_resources(&other_player,&other_resources);
    controls_init(&other_controls);
    app_runtime_init(&other,&other_player,&other_controls,&other_resources);
    input_t encoder;
    input_init(&encoder,encoder_sink,&other);
    other_mock.release_delay=40; /* Virtual clock holds the adapter release. */
    assert(app_runtime_play(&other,RADIO_FM,0,10,(app_play_guard_t){0}));
    app_runtime_step(&other,260);
    app_runtime_stop(&other,300);
    app_runtime_stop(&other,300);
    assert(!other_player.queued);
    assert(other_player.status==PLAYER_STOPPING || other_player.status==PLAYER_STOPPED);
    app_runtime_step(&other,301);
    assert(app_snapshot(&other.coordinator).stopping);
    assert(!app_runtime_play(&other,RADIO_FM,0,302,(app_play_guard_t){0}));
    transport_fixture_t held_cancel={0};
    assert(app_runtime_signal(&other,&held_cancel,scan_request,true));
    assert(held_cancel.signals==1 && other.transport_count==0);
    input_key(&encoder,INPUT_POWER_KEY,true,302);
    input_key(&encoder,INPUT_POWER_KEY,false,303);
    app_runtime_step(&other,303);
    assert(other_controls.power==CONTROL_STANDBY);
    input_key(&encoder,INPUT_POWER_KEY,true,304);
    input_key(&encoder,INPUT_POWER_KEY,false,305);
    app_runtime_step(&other,305);
    assert(other_controls.power==CONTROL_AWAKE && other_mock.starts==1);
    assert(!app_runtime_play(&other,RADIO_FM,0,306,(app_play_guard_t){0}));
    /* A full queue of obsolete completions must not discard Stop's release. */
    for(unsigned i=0;i<APP_EVENT_CAPACITY;++i)
        assert(app_post_event(&other.coordinator,(app_event_t){
            APP_EVENT_STARTED,APP_PLAY,UINT64_MAX,UINT64_MAX,0}));
    app_runtime_step(&other,341);
    assert(!app_snapshot(&other.coordinator).stopping);
    assert(app_snapshot(&other.coordinator).pending_events==0);
    unsigned starts=other_mock.starts;
    app_runtime_control(&other,INPUT_POWER_SHORT,0,342); /* Touch standby. */
    app_runtime_step(&other,343);
    assert(other_controls.power==CONTROL_STANDBY);
    app_runtime_wake(&other);
    app_runtime_step(&other,344);
    assert(other_controls.power==CONTROL_AWAKE && other_mock.starts==starts);
    transport_fixture_t transport={0};
    for(unsigned i=0;i<APP_TRANSPORT_CAPACITY;++i)
        assert(app_runtime_media(&other,&transport,media_request,CD_CMD_PAUSE));
    assert(!app_runtime_media(&other,&transport,media_request,CD_CMD_PAUSE));
    assert(other.transport_high_water==APP_TRANSPORT_CAPACITY);
    assert(app_snapshot(&other.coordinator).command_high_water==APP_COMMAND_CAPACITY);
    app_runtime_stop(&other,345);
    app_runtime_step(&other,346);
    assert(transport.media==0 && other.transport_count==0);
    char path[128]="device-one";
    app_runtime_bind_bluetooth(&other,(bt_port_t){&transport,bluetooth_request});
    assert(app_runtime_bluetooth(&other,BT_CONNECT,path));
    strcpy(path,"changed-after-submit");
    assert(app_runtime_signal(&other,&transport,scan_request,false));
    assert(transport.bluetooth==0 && transport.signals==0);
    app_runtime_step(&other,347);
    assert(transport.bluetooth==(unsigned)BT_CONNECT+1);
    assert(!strcmp(transport.path,"device-one") && transport.signals==1);
    wifi_network_t network={.supported=true,.security=WIFI_WPA2};
    strcpy(network.ssid,"first");
    char secret[]="abcdefgh";
    assert(app_runtime_wifi(&other,(wifi_port_t){&transport,wifi_request},
                            WIFI_CONNECT,&network,secret));
    strcpy(network.ssid,"changed"); strcpy(secret,"changed");
    assert(wifi_calls==0);
    app_runtime_step(&other,348);
    assert(wifi_calls==1 && !strcmp(captured_network.ssid,"first"));
    assert(!strcmp(captured_secret,"abcdefgh"));
    app_runtime_bind_camera(&other,&transport,camera_request);
    app_runtime_bind_microphone(&other,&transport,microphone_request,NULL,NULL);
    assert(app_runtime_capture_wait(&other,SERVICE_CAMERA,(app_capture_transition_t){.operation=7},348));
    app_capture_transition_t abandoned=app_runtime_capture_transition(&other,SERVICE_CAMERA);
    assert(abandoned.operation==7 && abandoned.started_at==348);
    app_runtime_stop(&other,348);
    assert(!app_runtime_capture_transition(&other,SERVICE_CAMERA).operation);
    assert(app_runtime_capture_wait(&other,SERVICE_CAMERA,(app_capture_transition_t){.operation=8},348));
    app_capture_transition_t current_camera=app_runtime_capture_transition(&other,SERVICE_CAMERA);
    assert(current_camera.generation!=abandoned.generation);
    app_runtime_capture_complete(&other,SERVICE_CAMERA,abandoned.generation);
    assert(app_runtime_capture_transition(&other,SERVICE_CAMERA).operation==8);
    app_runtime_capture_complete(&other,SERVICE_CAMERA,current_camera.generation);
    assert(!app_runtime_capture_transition(&other,SERVICE_CAMERA).operation);
    assert(app_runtime_capture_wait(&other,SERVICE_MICROPHONE,
        (app_capture_transition_t){.operation=2,.source=2,.item=42},348));
    app_capture_transition_t mic=app_runtime_capture_transition(&other,SERVICE_MICROPHONE);
    assert(mic.operation==2 && mic.source==2 && mic.item==42);
    app_runtime_microphone_cancel(&other);
    assert(!app_runtime_capture_transition(&other,SERVICE_MICROPHONE).operation);
    app_runtime_step(&other,348);
    assert(app_runtime_camera(&other,7,1234));
    assert(app_runtime_microphone_refresh(&other));
    app_runtime_step(&other,349);
    assert(transport.camera_action==7 && transport.camera_item==1234);
    assert(transport.microphone==1);
    assert(app_runtime_wifi(&other,(wifi_port_t){&transport,wifi_request},WIFI_SCAN,NULL,NULL));
    assert(app_runtime_cellular(&other,(cellular_port_t){&transport,cellular_request},
                                CELL_CANCEL,NULL));
    assert(app_runtime_cellular(&other,(cellular_port_t){&transport,cellular_request},
                                CELL_CANCEL,NULL));
    app_runtime_step(&other,350);
    assert(wifi_calls==1 && cellular_calls==1);
    assert(!app_snapshot(&other.coordinator).stopping);
    assert(app_snapshot(&other.coordinator).observed==APP_IDLE);
    /* Different owners may cancel in the same tick, in either order. */
    unsigned old_scans=transport.signals, old_cells=cellular_calls;
    cellular_port_t cell_port={&transport,cellular_request};
    assert(app_runtime_signal(&other,&transport,scan_request,true));
    assert(app_runtime_cellular(&other,cell_port,CELL_CANCEL,NULL));
    app_runtime_step(&other,350);
    assert(transport.signals==old_scans+1 && cellular_calls==old_cells+1);
    assert(app_runtime_cellular(&other,cell_port,CELL_CANCEL,NULL));
    assert(app_runtime_signal(&other,&transport,scan_request,true));
    app_runtime_step(&other,350);
    assert(transport.signals==old_scans+2 && cellular_calls==old_cells+2);
    assert(app_runtime_dispatch_snapshot(&other,APP_TRANSPORT_CANCEL).state==APP_DISPATCH_ACCEPTED);
    assert(app_runtime_dispatch_snapshot(&other,APP_TRANSPORT_CELLULAR).state==APP_DISPATCH_ACCEPTED);
    unsigned old_media=transport.media;
    for(unsigned i=0;i<APP_TRANSPORT_CAPACITY;++i)
        assert(app_runtime_media(&other,&transport,media_request,CD_CMD_PAUSE));
    assert(app_runtime_signal(&other,&transport,scan_request,true));
    assert(app_runtime_cellular(&other,cell_port,CELL_CANCEL,NULL));
    app_runtime_stop(&other,350);
    app_runtime_step(&other,350);
    assert(transport.signals==old_scans+3 && cellular_calls==old_cells+3);
    assert(transport.media==old_media && !other.transport_count);
    assert(app_runtime_play(&other,RADIO_CD,0,351,(app_play_guard_t){0}));
    app_runtime_step(&other,601);
    assert(other_player.status==PLAYER_PLAYING);
    unsigned media_before=transport.media;
    assert(app_runtime_media_after_stop(&other,&transport,media_request,CD_CMD_EJECT,611));
    app_runtime_step(&other,612);
    assert(transport.media==media_before && app_snapshot(&other.coordinator).stopping);
    app_runtime_step(&other,652);
    assert(!app_snapshot(&other.coordinator).stopping);
    app_runtime_step(&other,653);
    assert(transport.media==media_before+(unsigned)CD_CMD_EJECT+1);
    camera_worker_t held_camera={.lock=PTHREAD_MUTEX_INITIALIZER,
        .changed=PTHREAD_COND_INITIALIZER};
    pthread_t camera_thread;
    assert(!pthread_create(&camera_thread,NULL,camera_worker,&held_camera));
    app_runtime_bind_camera(&other,&held_camera,camera_queue);
    assert(app_runtime_camera(&other,9,42));
    app_runtime_step(&other,654);
    pthread_mutex_lock(&held_camera.lock);
    while(!held_camera.entered) pthread_cond_wait(&held_camera.changed,&held_camera.lock);
    assert(held_camera.action==9 && held_camera.item==42);
    pthread_mutex_unlock(&held_camera.lock);
    resource_grant_t camera_lease=resources_request(&other_resources,SERVICE_CAMERA,
        1,RESOURCE_CAMERA,false);
    assert(camera_lease.result==RESOURCE_GRANTED);
    unsigned before_camera=other_mock.starts;
    app_runtime_stop(&other,655); /* Touch Stop while camera worker is held. */
    input_key(&encoder,INPUT_POWER_KEY,true,656);
    input_key(&encoder,INPUT_POWER_KEY,false,657);
    app_runtime_step(&other,657);
    input_key(&encoder,INPUT_POWER_KEY,true,658);
    input_key(&encoder,INPUT_POWER_KEY,false,659);
    app_runtime_step(&other,659);
    assert(other_controls.power==CONTROL_AWAKE);
    assert(!app_runtime_play(&other,RADIO_FM,0,660,(app_play_guard_t){0}));
    assert(other_mock.starts==before_camera);
    pthread_mutex_lock(&held_camera.lock);
    held_camera.release=true; pthread_cond_broadcast(&held_camera.changed);
    pthread_mutex_unlock(&held_camera.lock);
    assert(!pthread_join(camera_thread,NULL));
    assert(held_camera.complete);
    assert(resources_release_request(&other_resources,SERVICE_CAMERA,camera_lease.token));
    assert(resources_release_confirm(&other_resources,SERVICE_CAMERA,camera_lease.token));
    pthread_cond_destroy(&held_camera.changed); pthread_mutex_destroy(&held_camera.lock);
    assert(app_runtime_play(&other,RADIO_FM,0,700,(app_play_guard_t){0}));
    app_runtime_step(&other,950);
    assert(other_player.status==PLAYER_PLAYING);
    unsigned cellular_before=cellular_calls;
    assert(app_runtime_cellular_after_stop(&other,
        (cellular_port_t){&transport,cellular_request},CELL_CONNECT,951));
    assert(app_runtime_cellular_pending(&other));
    assert(!app_runtime_capture_expired(&other,952,951,false));
    assert(app_runtime_capture_expired(&other,15952,951,false));
    assert(app_runtime_capture_expired(&other,952,951,true));
    app_runtime_step(&other,952);
    assert(cellular_calls==cellular_before);
    app_runtime_step(&other,992);
    app_runtime_step(&other,993);
    assert(cellular_calls==cellular_before+1);
    assert(!app_runtime_cellular_pending(&other));
    battery_guard_t battery={0};
    battery_policy_t policy={false,9,100,120,50,100}; /* synthetic only */
    energy_sample_t sample={.channel=ENERGY_LTC_VOLTAGE_UV,.value=90,
        .mono_ms=1000,.validity=SAMPLE_VALID,.calibration_id=9};
    assert(!app_runtime_battery(&other,&battery,&policy,&sample,1000));
    assert(other_controls.power==CONTROL_AWAKE);
    policy.enabled=true;
    assert(!app_runtime_battery(&other,&battery,&policy,&sample,1000));
    sample.mono_ms=1100;
    assert(app_runtime_battery(&other,&battery,&policy,&sample,1100));
    assert(other_controls.power==CONTROL_SHUTDOWN_PREVIEW && other.shutdown_notice_armed);
    assert(!other.after_stop_pending);
    assert(!app_runtime_battery(&other,&battery,&policy,&sample,1101));
    puts("shared application step passed");
    return 0;
}
