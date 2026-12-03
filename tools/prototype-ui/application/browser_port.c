#include "application/runtime.h"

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
{ return runtime && browser_session_youtube_frame(runtime->browser,attempt,out); }
void app_runtime_youtube_release_frame(app_runtime_t *runtime,bool detach)
{ if(runtime) browser_session_youtube_release_frame(runtime->browser,detach); }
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
