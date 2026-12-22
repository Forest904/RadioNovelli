#include "src/application/playback/coordinator.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void diagnostics(void)
{
    app_coordinator_t app;
    radio_diagnostics_t sink={0};
    app_coordinator_init(&app);
    app_coordinator_diagnostics(&app,&sink);
    uint64_t id=0;
    assert(app_submit(&app,APP_PLAY,0,1,&id)==APP_ACCEPTED);
    app_command_t command;
    assert(app_take_command(&app,&command));
    assert(app_post_event(&app,(app_event_t){APP_EVENT_STARTED,APP_PLAY,id,
        command.generation,0}));
    app_step(&app,1);
    assert(sink.count==2 && sink.events[0].operation==id &&
           sink.events[1].phase==RADIO_DIAG_STARTED);
    assert(app_post_event(&app,(app_event_t){APP_EVENT_OBSERVED,APP_PLAY,id+1,
        command.generation,0}));
    app_step(&app,2);
    assert(sink.count==3 && sink.events[2].outcome==1 &&
           app_snapshot(&app).observed==APP_RUNNING);
    for(unsigned i=0;i<RADIO_DIAGNOSTIC_CAPACITY;++i)
        radio_diag_record(&sink,APP_PLAY,RADIO_DIAG_TIMEOUT,0,id,command.generation);
    assert(sink.count==RADIO_DIAGNOSTIC_CAPACITY && sink.dropped==3);
    FILE *out=tmpfile();
    assert(out && radio_diag_export(&sink,out)==0);
    rewind(out);
    char line[160];
    assert(fgets(line,sizeof(line),out) && strstr(line,"dropped=3"));
    fclose(out);
    radio_diagnostics_t lease_sink={0};
    resource_arbiter_t resources;
    resources_init(&resources);
    radio_diag_attach_resources(&resources,&lease_sink);
    resource_grant_t grant=resources_request(&resources,SERVICE_PLAYER,7,
        RESOURCE_AUDIO,true);
    assert(grant.result==RESOURCE_GRANTED);
    assert(resources_release_request(&resources,SERVICE_PLAYER,grant.token));
    assert(resources_uncertain(&resources,SERVICE_PLAYER,grant.token));
    assert(resources_release_confirm(&resources,SERVICE_PLAYER,grant.token));
    assert(lease_sink.count==4 &&
        lease_sink.events[0].phase==RADIO_DIAG_LEASE_GRANTED &&
        lease_sink.events[1].phase==RADIO_DIAG_RELEASE_REQUESTED &&
        lease_sink.events[2].phase==RADIO_DIAG_UNCERTAIN &&
        lease_sink.events[3].phase==RADIO_DIAG_RELEASED &&
        lease_sink.events[3].generation==7 &&
        lease_sink.events[3].operation==grant.token);
}

static void pressure(void)
{
    app_coordinator_t app;
    app_coordinator_init(&app);
    for(unsigned i=0;i<APP_COMMAND_CAPACITY;++i)
        assert(app_submit(&app,APP_PLAY,0,i,NULL)==APP_ACCEPTED);
    assert(app_submit(&app,APP_PLAY,0,999,NULL)==APP_BUSY);
    assert(app_snapshot(&app).command_high_water==APP_COMMAND_CAPACITY);
    uint64_t stop_id=0;
    assert(app_submit(&app,APP_STOP,0,0,&stop_id)==APP_ACCEPTED);
    assert(app_submit(&app,APP_STOP,0,0,NULL)==APP_ACCEPTED);
    assert(app_submit(&app,APP_PLAY,0,1000,NULL)==APP_STOPPING);
    app_command_t command;
    assert(app_take_command(&app,&command));
    assert(command.kind==APP_STOP && command.id==stop_id);
    assert(!app_take_command(&app,&command));
    assert(app_snapshot(&app).pending_commands==0);
    app_coordinator_init(&app);
    assert(app_submit(&app,APP_CANCEL,0,0,NULL)==APP_ACCEPTED);
    assert(app_submit(&app,APP_STOP,0,0,NULL)==APP_ACCEPTED);
    assert(app_take_command(&app,&command) && command.kind==APP_STOP);
    assert(!app_take_command(&app,&command));
    app_coordinator_init(&app);
    assert(app_submit(&app,APP_STOP,0,0,NULL)==APP_ACCEPTED);
    assert(app_submit(&app,APP_SHUTDOWN,0,0,NULL)==APP_ACCEPTED);
    assert(app_take_command(&app,&command) && command.kind==APP_SHUTDOWN);
    assert(!app_take_command(&app,&command));
}

static void stale_and_release(void)
{
    app_coordinator_t app;
    app_coordinator_init(&app);
    uint64_t first=0,second=0;
    assert(app_submit(&app,APP_PLAY,0,1,&first)==APP_ACCEPTED);
    app_command_t first_command,second_command;
    assert(app_take_command(&app,&first_command));
    assert(app_submit(&app,APP_PLAY,0,2,&second)==APP_ACCEPTED);
    assert(app_take_command(&app,&second_command));
    assert(first!=second);
    assert(app_post_event(&app,(app_event_t){APP_EVENT_OBSERVED,APP_PLAY,
        first,first_command.generation,0}));
    assert(app_post_event(&app,(app_event_t){APP_EVENT_RELEASED,APP_PLAY,
        first,first_command.generation,42}));
    app_step(&app,123);
    app_snapshot_t snapshot=app_snapshot(&app);
    assert(snapshot.observed==APP_PENDING && snapshot.released_token==42);
    assert(app_post_event(&app,(app_event_t){APP_EVENT_STARTED,APP_PLAY,
        second,second_command.generation,0}));
    app_step(&app,124);
    assert(app_snapshot(&app).observed==APP_RUNNING);
}

static void preferences_and_values(void)
{
    app_coordinator_t app;
    app_coordinator_init(&app);
    uint64_t saved=0,volume=0;
    assert(app_submit(&app,APP_PREFERENCES,0,0,&saved)==APP_ACCEPTED);
    app_command_t save;
    assert(app_take_command(&app,&save));
    assert(app_submit(&app,APP_VOLUME,10,0,&volume)==APP_ACCEPTED);
    assert(app_submit(&app,APP_VOLUME,20,0,NULL)==APP_ACCEPTED);
    app_command_t value;
    assert(app_take_command(&app,&value));
    assert(value.kind==APP_VOLUME && value.id==volume && value.value==20);
    assert(app_post_event(&app,(app_event_t){APP_EVENT_COMMITTED,APP_PREFERENCES,
        saved,save.generation,0}));
    app_step(&app,5);
    assert(app_snapshot(&app).preferences==APP_IDLE);
    assert(app_post_event(&app,(app_event_t){APP_EVENT_FAILED,APP_VOLUME,
        volume,value.generation,0}));
    app_step(&app,6);
    assert(app_snapshot(&app).observed==APP_FAILED);
}

static void event_capacity(void)
{
    app_coordinator_t app;
    app_coordinator_init(&app);
    uint64_t id=0;
    assert(app_submit(&app,APP_PLAY,0,0,&id)==APP_ACCEPTED);
    app_command_t command;
    assert(app_take_command(&app,&command));
    app_event_t event={APP_EVENT_STARTED,APP_PLAY,id,command.generation,0};
    for(unsigned i=0;i<APP_EVENT_CAPACITY;++i)
        assert(app_post_event(&app,event));
    assert(!app_post_event(&app,(app_event_t){APP_EVENT_FAILED,APP_PLAY,
        id,command.generation,0}));
    assert(app_snapshot(&app).event_high_water==APP_EVENT_CAPACITY);
    app_step(&app,10);
    assert(app_snapshot(&app).pending_events==0);
    assert(app_post_event(&app,(app_event_t){APP_EVENT_FAILED,APP_PLAY,
        id,command.generation,0}));
    app_step(&app,11);
    assert(app_snapshot(&app).observed==APP_FAILED);
}

static void stop_in_flight_and_late_events(void)
{
    app_coordinator_t app;
    app_coordinator_init(&app);
    uint64_t old_id=0,stop_id=0,again=0,shutdown_id=0;
    assert(app_submit(&app,APP_PLAY,0,0,&old_id)==APP_ACCEPTED);
    app_command_t play,stop,shutdown;
    assert(app_take_command(&app,&play));
    assert(app_submit(&app,APP_STOP,0,0,&stop_id)==APP_ACCEPTED);
    assert(app_take_command(&app,&stop));
    for(unsigned i=0;i<APP_COMMAND_CAPACITY+2;++i) {
        assert(app_submit(&app,APP_STOP,0,0,&again)==APP_ACCEPTED);
        assert(again==stop_id);
        assert(!app_take_command(&app,&shutdown));
    }
    assert(app_post_event(&app,(app_event_t){APP_EVENT_RELEASED,APP_PLAY,
        old_id,play.generation,77}));
    app_step(&app,1);
    assert(app_snapshot(&app).stopping && !app_snapshot(&app).can_start);
    assert(app_snapshot(&app).released_token==77);
    assert(app_submit(&app,APP_SHUTDOWN,0,0,&shutdown_id)==APP_ACCEPTED);
    assert(shutdown_id!=stop_id);
    assert(app_take_command(&app,&shutdown) && shutdown.kind==APP_SHUTDOWN);
    assert(app_post_event(&app,(app_event_t){APP_EVENT_RELEASED,APP_STOP,
        stop_id,stop.generation,88}));
    app_step(&app,2);
    assert(app_snapshot(&app).shutdown && app_snapshot(&app).stopping);
    assert(app_snapshot(&app).released_token==88);
    assert(app_post_event(&app,(app_event_t){APP_EVENT_RELEASED,APP_SHUTDOWN,
        shutdown_id,shutdown.generation,0}));
    app_step(&app,3);
    assert(!app_snapshot(&app).can_start);
    assert(app_submit(&app,APP_PLAY,0,0,NULL)==APP_STOPPING);
}

static void wrong_command_cannot_complete(void)
{
    app_coordinator_t app;
    app_coordinator_init(&app);
    uint64_t id=0;
    assert(app_submit(&app,APP_CAMERA,0,0,&id)==APP_ACCEPTED);
    app_command_t command;
    assert(app_take_command(&app,&command));
    assert(app_post_event(&app,(app_event_t){APP_EVENT_OBSERVED,APP_NETWORK,
        id,command.generation,0}));
    app_step(&app,1);
    assert(app_snapshot(&app).observed==APP_PENDING);
}

static void stop_supersedes_in_flight_cancel(void)
{
    app_coordinator_t app;
    app_coordinator_init(&app);
    uint64_t cancel_id=0,stop_id=0;
    assert(app_submit(&app,APP_CANCEL,0,0,&cancel_id)==APP_ACCEPTED);
    app_command_t cancel,stop;
    assert(app_take_command(&app,&cancel));
    assert(app_submit(&app,APP_STOP,0,0,&stop_id)==APP_ACCEPTED);
    assert(stop_id!=cancel_id);
    assert(app_take_command(&app,&stop) && stop.kind==APP_STOP);
    assert(app_post_event(&app,(app_event_t){APP_EVENT_RELEASED,APP_CANCEL,
        cancel_id,cancel.generation,0}));
    app_step(&app,1);
    assert(app_snapshot(&app).stopping);
    assert(app_post_event(&app,(app_event_t){APP_EVENT_RELEASED,APP_STOP,
        stop_id,stop.generation,0}));
    app_step(&app,2);
    assert(!app_snapshot(&app).stopping && app_snapshot(&app).can_start);
}

static void service_gates(void)
{
    assert(!app_wake_ready(false,false,false,false,false));
    assert(app_wake_ready(true,false,false,false,false));
    assert(!app_wake_ready(true,true,false,false,false));
    assert(!app_wake_ready(true,false,true,false,false));
    assert(!app_wake_ready(true,false,false,true,false));
    assert(!app_wake_ready(true,false,false,false,true));
    assert(app_browser_safe(false,false,false,true,true));
    assert(!app_browser_safe(true,false,false,true,true));
    assert(!app_browser_safe(false,true,false,true,true));
    assert(!app_browser_safe(false,false,true,true,true));
    assert(!app_browser_safe(false,false,false,false,true));
    assert(!app_browser_safe(false,false,false,true,false));
    assert(app_capture_ready(false,false,false,false,false,true));
    assert(!app_capture_ready(true,false,false,false,false,true));
    assert(!app_capture_ready(false,true,false,false,false,true));
    assert(!app_capture_ready(false,false,true,false,false,true));
    assert(!app_capture_ready(false,false,false,true,false,true));
    assert(!app_capture_ready(false,false,false,false,true,true));
    assert(!app_capture_ready(false,false,false,false,false,false));
    assert(!app_scan_cancel_needed(true,false,false,false,false,false));
    assert(app_scan_cancel_needed(false,false,false,false,false,false));
    assert(app_scan_cancel_needed(true,true,false,false,false,false));
    assert(app_scan_cancel_needed(true,false,true,false,false,false));
    assert(app_scan_cancel_needed(true,false,false,true,false,false));
    assert(app_scan_cancel_needed(true,false,false,false,true,false));
    assert(app_scan_cancel_needed(true,false,false,false,false,true));
    assert(app_scan_start_ready(true,false,false,false,false,false,false,false,false,false,false));
    assert(!app_scan_start_ready(true,false,false,false,false,false,false,false,false,true,false));
    assert(!app_scan_start_ready(true,false,false,false,false,false,false,false,false,false,true));
    assert(app_network_stop_needed(false,false,true,false,false));
    assert(!app_network_stop_needed(false,true,true,false,false));
    assert(!app_network_stop_needed(false,false,true,false,true));
    assert(!app_cd_refresh_due(true,true,2999,0));
    assert(app_cd_refresh_due(true,true,3000,0));
    assert(app_cd_refresh_due(true,true,1000,UINT32_MAX-1999));
    assert(!app_preferences_due(true,false,false,false,1999,0));
    assert(app_preferences_due(true,false,false,false,2000,0));
    assert(!app_preferences_due(true,false,true,false,2000,0));
    assert(app_browser_audio_request(true,false,false,true,true,false,false));
    assert(!app_browser_audio_request(true,false,false,false,true,false,false));
    assert(app_browser_audio_ready(true,true,true,false,true,false));
    assert(!app_browser_audio_ready(true,true,false,false,true,false));
    assert(app_browser_audio_ready(false,false,false,true,false,false));
    assert(app_browser_audio_stop(true,true,false,false,false,false));
    assert(app_browser_audio_stop(true,true,true,true,false,false));
    assert(!app_browser_audio_stop(true,true,true,false,false,false));
}

int main(void)
{
    diagnostics();
    pressure();
    stale_and_release();
    preferences_and_values();
    event_capacity();
    stop_in_flight_and_late_events();
    wrong_command_cannot_complete();
    stop_supersedes_in_flight_cancel();
    service_gates();
    app_coordinator_t observed;
    app_coordinator_init(&observed);
    uint64_t id,generation;
    assert(app_track_request(&observed,APP_BROWSER,&id,&generation));
    app_track_depth(&observed,2);
    assert(app_post_event(&observed,(app_event_t){APP_EVENT_STARTED,APP_BROWSER,id,generation,0}));
    app_step(&observed,0);
    assert(app_snapshot(&observed).pending_commands==2);
    app_track_depth(&observed,0);
    assert(app_snapshot(&observed).pending_commands==0);
    app_snapshot_t external={.revision=4,.request_id=17,.generation=3,
        .desired=APP_BROWSER,.observed=APP_RUNNING,.pending_commands=1};
    app_observe_external(&observed,APP_EXTERNAL_BROWSER,external);
    app_snapshot_t merged=app_snapshot(&observed);
    assert(merged.external[APP_EXTERNAL_BROWSER].id==17);
    assert(merged.external[APP_EXTERNAL_BROWSER].pending);
    assert(merged.external[APP_EXTERNAL_NETWORK].id==0);
    uint64_t revision=merged.revision;
    app_observe_external(&observed,APP_EXTERNAL_BROWSER,external);
    assert(app_snapshot(&observed).revision==revision);
    external.observed=APP_IDLE; external.pending_commands=0; ++external.revision;
    app_observe_external(&observed,APP_EXTERNAL_BROWSER,external);
    assert(app_snapshot(&observed).external[APP_EXTERNAL_BROWSER].observed==APP_IDLE);
    puts("application coordinator contracts passed");
    return 0;
}
