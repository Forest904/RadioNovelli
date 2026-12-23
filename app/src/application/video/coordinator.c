#include "src/application/runtime/internal.h"

/* Hardware ownership remains with the player and capture runners. This adapter
 * translates observations on the coordinator thread, never pixels or handles. */
video_snapshot_t app_runtime_video_snapshot(const app_runtime_t *r)
{
    if(r->preview.snapshot.state!=VIDEO_IDLE) return r->preview.snapshot;
    if(r->web_video.snapshot.state!=VIDEO_IDLE) return r->web_video.snapshot;
    return r->media.sd_play.session;
}

static bool stop_preview(void *context,video_command_t command,uint32_t now)
{
    (void)now;
    app_runtime_t *r=context;
    if(!app_runtime_camera(r,CAM_PREVIEW_STOP,0)) return false;
    return video_observe(&r->preview,(video_event_t){.id=command.session,.state=VIDEO_STOPPING});
}
static bool stop_local(void *context,video_command_t command,uint32_t now)
{
    (void)command;
    app_runtime_stop(context,now);
    return true;
}
void runtime_video_init(app_runtime_t *r)
{
    r->video_ports[VIDEO_CAMERA]=(video_backend_port_t){r,NULL,stop_preview};
}
void app_runtime_bind_local_video(app_runtime_t *r,void *context,bool (*submit)(void *,video_command_t))
{
    r->video_ports[VIDEO_FILE]=(video_backend_port_t){context,submit,stop_local};
    r->video_ports[VIDEO_DVD]=r->video_ports[VIDEO_FILE];
}

bool app_runtime_video_command(app_runtime_t *r,video_command_t command,uint32_t now)
{
    video_snapshot_t s=app_runtime_video_snapshot(r);
    if(!video_accepts(&s,command)) return false;
    video_backend_port_t port=r->video_ports[s.source.kind];
    if(command.action==VIDEO_STOP || command.action==VIDEO_BACK)
        return port.stop && port.stop(r,command,now);
    return port.submit && runtime_post(r,(app_transport_t){.kind=APP_TRANSPORT_VIDEO,
        .context=port.context,.dispatch.video=port.submit,.video=command});
}

void app_runtime_video_web_step(app_runtime_t *r)
{
    app_browser_flow_t *f=&r->browser_flow;
    video_session_t *session=&r->web_video;
    video_snapshot_t *s=&session->snapshot;
    bool active=f->youtube?f->visible:f->observed.video_active;
    if(s->state==VIDEO_IDLE && active && !f->closing && !f->suspended) {
        video_source_t source={.kind=f->youtube?VIDEO_YOUTUBE:VIDEO_BROWSER_LINK,.web={f->attempt}};
        video_begin(session,source,s->id?s->id+1:UINT64_C(1)<<62);
    }
    if(s->state==VIDEO_IDLE) return;
    if(r->display_uncertain) {
        video_observe(session,(video_event_t){.id=s->id,.state=VIDEO_UNCERTAIN,.error=VIDEO_DISPLAY_ERROR});
        return;
    }
    if(f->youtube && s->source.web.attempt!=f->attempt &&
       !r->direct_video && f->observed.youtube_attempt==f->attempt) {
        video_observe(session,(video_event_t){.id=s->id,.state=VIDEO_RELEASING,.released=s->required});
        return;
    }
    if(!active || f->closing || f->suspended || f->observed.failed) {
        if(s->state<VIDEO_STOPPING)
            video_observe(session,(video_event_t){.id=s->id,.state=VIDEO_STOPPING,
                .error=f->observed.failed?VIDEO_PROCESS_ERROR:VIDEO_NO_ERROR});
        /* A cleared iframe or a completed broker relinquishes the video surface.
         * The browser may still own audio and the parent window. */
        bool detached=f->youtube?(!f->observed.youtube_attempt && !r->direct_video):!f->observed.video_active;
        if((detached || !f->observed.active) && (!r->direct_video || !f->youtube || !r->display_token))
            video_observe(session,(video_event_t){.id=s->id,.state=VIDEO_RELEASING,.released=s->required});
        return;
    }
    if(f->youtube && (s->source.web.attempt!=f->attempt || f->observed.youtube_attempt!=f->attempt)) return;
    video_event_t e={.id=s->id,.state=VIDEO_LOADING,.observed=VIDEO_PROCESS};
    if(r->player->source==RADIO_BROWSER && r->player->status==PLAYER_PLAYING) e.observed|=VIDEO_AUDIO_READY;
    if(f->youtube) switch(f->youtube_state) {
    case YOUTUBE_PLAYER_PLAYING: e.state=VIDEO_PLAYING; e.observed|=VIDEO_RUNNING; break;
    case YOUTUBE_PLAYER_PAUSED: e.state=VIDEO_PAUSED; break;
    case YOUTUBE_PLAYER_BUFFERING: e.state=VIDEO_BUFFERING; break;
    case YOUTUBE_PLAYER_ENDED: e.state=VIDEO_STOPPING; e.outcome=VIDEO_FINISHED; break;
    case YOUTUBE_PLAYER_ERROR: e.state=VIDEO_STOPPING; e.error=VIDEO_SERVICE_ERROR; break;
    default: break;
    }
    if(s->state!=e.state || (s->observed&e.observed)!=e.observed) video_observe(session,e);
}
