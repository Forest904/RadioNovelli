#include "src/application/runtime.h"
#include <stdio.h>
#include <string.h>

bool app_runtime_direct_video(const app_runtime_t *r) { return r->direct_video; }

void app_runtime_bind_browser(app_runtime_t *runtime,browser_session_t *session)
{ if(runtime) runtime->browser=session; }
bool app_runtime_browser_create(app_runtime_t *runtime)
{
    if(!runtime || runtime->browser) return false;
    runtime->browser=browser_session_create();
    return runtime->browser!=NULL;
}
bool app_runtime_browser_destroy(app_runtime_t *runtime)
{
    if(!runtime || !runtime->browser) return true;
    if(!browser_session_destroy(runtime->browser)) return false;
    runtime->browser=NULL;
    return true;
}
bool app_runtime_browser_command(app_runtime_t *runtime,const char *json)
{ return runtime && runtime->browser && browser_session_command(runtime->browser,json); }
bool app_runtime_browser_text(app_runtime_t *runtime,const char *operation,const char *value)
{ return runtime && runtime->browser && browser_session_text(runtime->browser,operation,value); }
bool app_runtime_browser_open(app_runtime_t *runtime,bool audio_safe,bool closing,
                              bool already_requested,bool failed)
{
    return runtime && runtime->browser && runtime->controls->power==CONTROL_AWAKE &&
        audio_safe && !closing && !already_requested && !failed &&
        !runtime->stop_pending && browser_session_open(runtime->browser);
}
bool app_runtime_youtube_open(app_runtime_t *runtime)
{
    return runtime && runtime->browser && runtime->controls->power==CONTROL_AWAKE &&
        browser_session_open_youtube(runtime->browser);
}
bool app_runtime_browser_wait_failed(bool visible,bool audio_safe,bool closing,
                                     bool active,bool start_requested,uint32_t now_ms,
                                     uint32_t opened_at_ms)
{
    return visible && !audio_safe && !closing && !active && !start_requested &&
        now_ms-opened_at_ms>=15000;
}
void app_runtime_browser_stop(app_runtime_t *runtime,uint32_t now_ms)
{ if(runtime && runtime->browser) browser_session_stop(runtime->browser,now_ms); }
browser_snapshot_t app_runtime_browser_snapshot(app_runtime_t *runtime,uint32_t now_ms)
{ return runtime && runtime->browser?browser_session_snapshot(runtime->browser,now_ms):
    (browser_snapshot_t){0}; }
bool app_runtime_browser_frame_presented(app_runtime_t *runtime)
{ return runtime && runtime->browser && browser_session_frame_presented(runtime->browser); }
void app_runtime_browser_frame_retired(app_runtime_t *runtime)
{ if(runtime && runtime->browser) browser_session_frame_retired(runtime->browser); }
bool app_runtime_youtube_frame(app_runtime_t *runtime,uint32_t attempt,browser_snapshot_t *out)
{
    if(!runtime || !browser_session_youtube_frame(runtime->browser,attempt,out)) return false;
    video_snapshot_t *s=&runtime->web_video.snapshot;
    if(s->source.kind==VIDEO_YOUTUBE && s->source.web.attempt==attempt && !(s->observed&VIDEO_DECODED))
        video_observe(&runtime->web_video,(video_event_t){.id=s->id,.state=s->state,.observed=VIDEO_DECODED});
    return true;
}
void app_runtime_youtube_release_frame(app_runtime_t *runtime,bool detach)
{
    if(!runtime) return;
    video_snapshot_t *s=&runtime->web_video.snapshot;
    if(!detach && (s->observed&VIDEO_DECODED) && !(s->observed&VIDEO_PRESENTED))
        video_observe(&runtime->web_video,(video_event_t){.id=s->id,.state=s->state,.observed=VIDEO_PRESENTED});
    browser_session_youtube_release_frame(runtime->browser,detach);
}
bool app_runtime_browser_reset(app_runtime_t *runtime)
{ return runtime && runtime->browser && browser_session_reset(runtime->browser); }

app_browser_decision_t app_runtime_browser_audio_step(app_runtime_t *runtime,
    bool enabled,bool resources_safe,bool closing,bool failed,bool active,bool youtube,uint32_t now_ms)
{
    app_browser_decision_t decision={0};
    if(!runtime) return decision;
    player_t *player=runtime->player;
    if(enabled && !closing && app_browser_audio_request(true,closing,
       runtime->browser_audio_requested,resources_safe,player->status==PLAYER_STOPPED,
       player->owned,player->queued)) {
        runtime->browser_audio_requested=app_runtime_play(runtime,RADIO_BROWSER,youtube?YOUTUBE_AUDIO_ITEM:0,
            now_ms,(app_play_guard_t){0});
    }
    if(enabled && app_browser_audio_stop(true,runtime->browser_audio_requested,
       player->source==RADIO_BROWSER,
       player->status==PLAYER_ERROR || player->status==PLAYER_FAULT,
       player->status==PLAYER_STOPPED,player->status==PLAYER_STOPPING))
        decision.stop_browser=true;
    decision.audio_ready=app_browser_audio_ready(enabled,
        player->source==RADIO_BROWSER,player->status==PLAYER_PLAYING,
        player->status==PLAYER_STOPPED,player->owned,player->queued);
    if(enabled && failed && !active) decision.stop_browser=true;
    if(enabled && closing && !active && player->source==RADIO_BROWSER && player->owned)
        app_runtime_stop(runtime,now_ms);
    decision.audio_requested=runtime->browser_audio_requested;
    return decision;
}

void app_runtime_browser_audio_reset(app_runtime_t *runtime)
{ if(runtime) runtime->browser_audio_requested=false; }


void app_runtime_bind_youtube(app_runtime_t *r,youtube_search_port_t port)
{ r->youtube_search=port; }
bool app_runtime_youtube_available(const app_runtime_t *r)
{ return r->youtube_search.submit && r->youtube_search.cancel && r->youtube_search.snapshot; }
app_browser_flow_t app_runtime_browser_flow(const app_runtime_t *r)
{ return r->browser_flow; }
void app_runtime_browser_flow_clear(app_runtime_t *r)
{
    uint32_t attempt=r->browser_flow.attempt;
    r->browser_flow=(app_browser_flow_t){.attempt=attempt};
    app_runtime_browser_audio_reset(r);
}
static bool stop_browser(void *context,video_command_t command,uint32_t now)
{
    app_runtime_t *r=context;
    if(command.action==VIDEO_BACK) return r->web_video.snapshot.source.kind==VIDEO_YOUTUBE?
        app_runtime_browser_back_to_search(r,now):
        app_runtime_browser_command(r,"{\"command\":\"video_back\"}\n");
    app_runtime_browser_close_intent(r,now);
    return true;
}
void app_runtime_browser_begin(app_runtime_t *r,bool youtube,bool portal,bool connected,bool online,uint32_t now)
{
    if(r->browser_flow.open) return;
    r->video_ports[VIDEO_YOUTUBE]=(video_backend_port_t){r,NULL,stop_browser};
    r->video_ports[VIDEO_BROWSER_LINK]=r->video_ports[VIDEO_YOUTUBE];
    browser_snapshot_t observed=app_runtime_browser_snapshot(r,now);
    uint32_t attempt=r->browser_flow.attempt;
    r->browser_flow=(app_browser_flow_t){.open=true,.youtube=youtube,.portal=portal,
        .suspended=youtube && !online,.opened_at=now,.activity=now,
        .expected_generation=observed.generation+1,.attempt=attempt};
    if(portal) snprintf(r->browser_flow.pending_address,sizeof(r->browser_flow.pending_address),
        "%s",WIFI_PORTAL_HTTP_URL);
    else if(connected && !youtube) snprintf(r->browser_flow.pending_address,
        sizeof(r->browser_flow.pending_address),"%s","https://radio4g.invalid/youtube/");
}
static void flow_notice(app_browser_flow_t *flow,const char *notice)
{ snprintf(flow->notice,sizeof(flow->notice),"%s",notice); }
static void flow_stage(app_browser_flow_t *flow,unsigned stage)
{ flow->timing_mask|=1u<<stage; }

void app_runtime_browser_close_intent(app_runtime_t *r,uint32_t now)
{
    app_browser_flow_t *flow=&r->browser_flow;
    if(flow->closing) return;
    if(flow->youtube && r->youtube_search.cancel) r->youtube_search.cancel(r->youtube_search.context);
    flow->visible=false;
    flow->waiting=false;
    flow->closing=true;
    app_runtime_browser_stop(r,now);
}
void app_runtime_browser_activity(app_runtime_t *r,bool online,uint32_t now)
{
    app_browser_flow_t *flow=&r->browser_flow;
    flow->activity=now;
    if(flow->suspended && online) flow->rewarm=true;
}
bool app_runtime_browser_submit(app_runtime_t *r,const char *query,bool online,uint32_t now)
{
    app_browser_flow_t *flow=&r->browser_flow;
    if(flow->closing || flow->waiting || !app_runtime_youtube_available(r)) return false;
    query+=strspn(query," \r\n\t");
    if(!*query) { flow_notice(flow,"Scrivi cosa vuoi cercare."); return false; }
    app_runtime_browser_activity(r,online,now);
    if(!online) { flow_notice(flow,"Connessione Internet assente."); return false; }
    if(!++flow->attempt) ++flow->attempt;
    flow->started_at=now;
    flow->resolved=false;
    flow->timing_mask=0;
    flow->waiting=r->youtube_search.submit(r->youtube_search.context,query);
    if(flow->waiting && !flow->audio_intent) {
        flow->audio_intent=true;
        app_runtime_stop(r,now);
    }
    flow_notice(flow,flow->waiting?"Ricerca YouTube…":"Connessione Internet assente.");
    flow_stage(flow,APP_YOUTUBE_SUBMIT);
    return flow->waiting;
}
bool app_runtime_browser_back_to_search(app_runtime_t *r,uint32_t now)
{
    if(r->direct_video) {
        r->browser_flow.suspended=true;
        r->browser_flow.audio_intent=false;
        app_runtime_browser_stop(r,now);
    } else if(!app_runtime_browser_command(r,"{\"command\":\"youtube_clear\"}\n")) return false;
    r->browser_flow.visible=false;
    flow_notice(&r->browser_flow,"");
    r->browser_flow.activity=now;
    return true;
}
bool app_runtime_browser_address(app_runtime_t *r,const char *address)
{
    app_browser_flow_t *flow=&r->browser_flow;
    if(strlen(address)>=sizeof(flow->pending_address)) return false;
    if(!flow->observed.frame && !flow->observed.failed && !flow->audio_wait_failed) {
        snprintf(flow->pending_address,sizeof(flow->pending_address),"%s",address);
        return true;
    }
    return app_runtime_browser_text(r,"navigate",address);
}
static void flow_suspend(app_runtime_t *r,uint32_t now,const char *notice)
{
    app_browser_flow_t *flow=&r->browser_flow;
    flow->suspended=true; flow->rewarm=false; flow->waiting=false; flow->audio_intent=false;
    if(r->youtube_search.cancel) r->youtube_search.cancel(r->youtube_search.context);
    flow->visible=false;
    if(notice) flow_notice(flow,notice);
    app_runtime_browser_stop(r,now);
}
static bool acquire_surface(app_runtime_t *r)
{
    if(r->display_uncertain) return false;
    if(r->display_token || !r->resources) return true;
    resource_grant_t grant=resources_request(r->resources,SERVICE_VIDEO_DISPLAY,
        r->browser_flow.expected_generation,RESOURCE_DISPLAY_VIDEO,true);
    if(grant.result!=RESOURCE_GRANTED) return false;
    r->display_token=grant.token;
    return true;
}

static void update_surface(app_runtime_t *r,bool busy)
{
    app_browser_flow_t *f=&r->browser_flow;
    bool keep=busy || (f->started && !f->closing && !f->suspended);
    if(!r->display_token || r->display_uncertain) {
        if(!keep && r->resources && (f->closing || f->suspended))
            resources_cancel_pending(r->resources,SERVICE_VIDEO_DISPLAY,f->expected_generation);
        return;
    }
    bool safe=!f->youtube || !r->direct_video ||
        r->video_display.present(r->video_display.context,keep,f->visible);
    if(!keep || !safe) {
        resources_release_request(r->resources,SERVICE_VIDEO_DISPLAY,r->display_token);
        if(safe && resources_release_confirm(r->resources,SERVICE_VIDEO_DISPLAY,r->display_token))
            r->display_token=0;
        else {
            resources_uncertain(r->resources,SERVICE_VIDEO_DISPLAY,r->display_token);
            r->display_uncertain=true;
        }
    }
}

static void flow_youtube(app_runtime_t *r,app_browser_environment_t env,bool audio_safe,uint32_t now)
{
    app_browser_flow_t *flow=&r->browser_flow;
    if(flow->closing) return;
    if(!flow->suspended && !env.online) { app_runtime_browser_close_intent(r,now); return; }
    if(!flow->suspended && (flow->observed.failed || flow->audio_wait_failed)) {
        flow_suspend(r,now,flow->audio_wait_failed?"Audio non disponibile. Riprova.":"Player non disponibile. Riprova.");
        return;
    }
    if(!flow->suspended && !flow->visible && !flow->waiting && now-flow->activity>=60000) {
        flow_suspend(r,now,NULL); return;
    }
    if(!flow->suspended && env.resources_safe && !flow->started && (!r->direct_video || (flow->waiting && !r->stop_pending && acquire_surface(r))))
        flow->started=app_runtime_youtube_open(r);
    if(flow->waiting && r->youtube_search.snapshot) {
        if(flow->observed.youtube_ready) flow_stage(flow,APP_YOUTUBE_DOCUMENT);
        if(audio_safe) flow_stage(flow,APP_YOUTUBE_AUDIO_READY);
        youtube_search_result_t result=r->youtube_search.snapshot(r->youtube_search.context);
        if(result.state==YOUTUBE_FOUND && !flow->resolved) {
            flow->resolved=true; flow_stage(flow,APP_YOUTUBE_RESULT);
            flow_notice(flow,"Preparazione del player…");
        }
        if(result.state==YOUTUBE_FOUND && flow->observed.youtube_ready && audio_safe && !flow->suspended && acquire_surface(r)) {
            char command[96];
            snprintf(command,sizeof(command),"{\"command\":\"youtube_play\",\"video\":\"%s\",\"attempt\":%u}\n",
                result.video_id,flow->attempt);
            if(app_runtime_browser_command(r,command)) {
                flow->waiting=false; flow->youtube_state=YOUTUBE_PLAYER_LOADING;
                flow->visible=true; flow_stage(flow,APP_YOUTUBE_IFRAME);
                flow_notice(flow,"Caricamento video…");
            }
        } else if(result.state>=YOUTUBE_EMPTY && result.state<=YOUTUBE_UNAVAILABLE) {
            static const char *const errors[]={"Nessun video disponibile.","Connessione Internet assente.",
                "Limite di ricerca raggiunto. Riprova più tardi.","Ricerca non disponibile. Riprova."};
            flow->waiting=false; flow->activity=now;
            flow_notice(flow,errors[result.state-YOUTUBE_EMPTY]);
            flow_stage(flow,APP_YOUTUBE_SEARCH_FAILED);
        }
    }
    if(flow->visible && flow->observed.youtube_attempt==flow->attempt &&
       flow->observed.youtube_state!=flow->youtube_state) {
        static const char *const notices[]={"","Caricamento video…","Tocca Play nel player.",
            "Tocca Play nel player.","","In pausa","Buffering…","Video terminato","Video non disponibile."};
        flow->youtube_state=flow->observed.youtube_state;
        flow_notice(flow,notices[flow->youtube_state]);
    }
}
void app_runtime_browser_flow_step(app_runtime_t *r,app_browser_environment_t env,uint32_t now)
{
    app_browser_flow_t *flow=&r->browser_flow;
    browser_snapshot_t latest=app_runtime_browser_snapshot(r,now);
    app_observe_external(&r->coordinator,APP_EXTERNAL_BROWSER,latest.operation);
    if(!flow->open) return;
    flow->observed=latest;
    if(latest.generation<flow->expected_generation) {
        flow->observed.frame=NULL; flow->observed.active=false; flow->observed.failed=false;
        flow->observed.youtube_ready=false; flow->observed.video_active=false; flow->observed.revision=0;
    }
    if(r->controls->power!=CONTROL_AWAKE || (flow->portal && !env.portal_valid))
        app_runtime_browser_close_intent(r,now);
    bool busy=latest.active || latest.operation.stopping;
    bool audio_released=(flow->youtube && !r->browser_audio_requested) ||
        (!r->player->owned && !r->player->queued && r->player->status==PLAYER_STOPPED);
    if(flow->suspended && !busy) update_surface(r,false);
    if(flow->suspended && !flow->closing && !busy && audio_released) {
        app_runtime_browser_audio_reset(r);
        if(flow->rewarm && env.online) {
            flow->suspended=false; flow->rewarm=false; flow->started=false; flow->audio_wait_failed=false;
            flow->expected_generation=latest.generation+1; flow->opened_at=now;
        }
    }
    bool wants_audio=!flow->youtube || (flow->audio_intent && latest.active);
    app_browser_decision_t decision=app_runtime_browser_audio_step(r,env.enabled,
        env.resources_safe && wants_audio,flow->closing || flow->suspended,
        !flow->youtube && latest.failed,busy,flow->youtube,now);
    if(decision.stop_browser && !flow->suspended && !flow->closing)
        app_runtime_browser_close_intent(r,now);
    bool audio_safe=env.resources_safe && decision.audio_ready;
    if(flow->youtube) {
        if(flow->audio_intent && !audio_safe && now-flow->started_at>=15000) flow->audio_wait_failed=true;
        flow_youtube(r,env,audio_safe,now);
    } else {
        if(app_runtime_browser_wait_failed(true,audio_safe,flow->closing,
           flow->observed.active,flow->started,now,flow->opened_at)) flow->audio_wait_failed=true;
        if(audio_safe && !flow->closing && !flow->started && !flow->audio_wait_failed && !flow->observed.failed && acquire_surface(r))
            flow->started=app_runtime_browser_open(r,audio_safe,flow->closing,flow->started,flow->audio_wait_failed);
        if(flow->pending_address[0] && flow->observed.frame && !flow->observed.failed && !flow->closing)
            if(app_runtime_browser_text(r,"navigate",flow->pending_address)) flow->pending_address[0]=0;
        if(env.enabled && latest.failed && !latest.active) app_runtime_browser_close_intent(r,now);
    }
    bool ready=flow->closing && !busy &&
        (!env.enabled || !r->player->owned || (flow->youtube && !r->browser_audio_requested));
    if(ready && !flow->ready_to_close && flow->portal && env.portal_valid &&
       r->controls->power==CONTROL_AWAKE)
        (void)app_runtime_wifi_intent(r,WIFI_CHECK_INTERNET,NULL,NULL);
    update_surface(r,busy);
    app_runtime_video_web_step(r);
    flow->ready_to_close=ready;
}
