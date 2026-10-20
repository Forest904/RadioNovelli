#include "application/runtime.h"
#include "services/mock_audio.h"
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

int main(void)
{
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
    assert(!app_runtime_display_should_dim(&app,false,false,false,false,60,59999,0));
    assert(app_runtime_display_should_dim(&app,false,false,false,false,60,60000,0));
    assert(!app_runtime_display_should_dim(&app,false,true,false,false,60,60000,0));
    assert(!app_runtime_shutdown_notice_due(&app,2000,0));
    controls.power=CONTROL_SHUTDOWN_PREVIEW;
    assert(!app_runtime_shutdown_notice_due(&app,1999,0));
    assert(app_runtime_shutdown_notice_due(&app,2000,0));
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
    app_runtime_step(&other,341);
    assert(!app_snapshot(&other.coordinator).stopping);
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
    assert(app_runtime_bluetooth(&other,(bt_port_t){&transport,bluetooth_request},BT_CONNECT,path));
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
    assert(app_runtime_camera(&other,&transport,camera_request,7,1234));
    assert(app_runtime_microphone(&other,&transport,microphone_request));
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
    assert(app_runtime_camera(&other,&held_camera,camera_queue,9,42));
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
    puts("shared application step passed");
    return 0;
}
