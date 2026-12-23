#include "src/core/video/session.h"

#define CAP(action) (1u<<(action))
bool video_begin(video_session_t *session,video_source_t source,uint64_t id)
{
    video_snapshot_t *s=&session->snapshot;
    if(!id || id<=s->id || s->state!=VIDEO_IDLE || (unsigned)source.kind>VIDEO_CAMERA ||
       (source.kind==VIDEO_DVD && (!source.disc.title || source.disc.title>99))) return false;
    *s=(video_snapshot_t){.id=id,.source=source,.state=VIDEO_REQUESTED,.revision=s->revision+1,
        .engine=source.kind==VIDEO_CAMERA?VIDEO_PREVIEW:source.kind==VIDEO_YOUTUBE?VIDEO_CHROMIUM:VIDEO_MPV,
        .required=VIDEO_RELEASE_DISPLAY,.capabilities=CAP(VIDEO_STOP)|CAP(VIDEO_BACK)};
    if(source.kind!=VIDEO_CAMERA) s->required|=VIDEO_RELEASE_PROCESS|VIDEO_RELEASE_AUDIO;
    if(source.kind==VIDEO_FILE || source.kind==VIDEO_DVD)
        s->capabilities|=CAP(VIDEO_PAUSE)|CAP(VIDEO_RESUME)|CAP(VIDEO_SEEK_BACK)|
            CAP(VIDEO_SEEK_FORWARD)|CAP(VIDEO_SEEK_PERCENT)|CAP(VIDEO_SHOW)|CAP(VIDEO_HIDE);
    return true;
}

bool video_accepts(const video_snapshot_t *s,video_command_t c)
{
    if(!c.session || c.session!=s->id || s->state==VIDEO_IDLE ||
       (unsigned)c.action>VIDEO_HIDE || !(s->capabilities&CAP(c.action))) return false;
    if(c.action==VIDEO_STOP || c.action==VIDEO_BACK) return true;
    if(c.action==VIDEO_SEEK_PERCENT && c.percent>100) return false;
    return s->state>=VIDEO_LOADING && s->state<VIDEO_STOPPING;
}

bool video_observe(video_session_t *session,video_event_t e)
{
    video_snapshot_t *s=&session->snapshot;
    if(!e.id || e.id!=s->id || s->state==VIDEO_IDLE || e.state<=VIDEO_IDLE ||
       e.state>VIDEO_UNCERTAIN) return false;
    /* Cleanup evidence can arrive out of order. Playback events cannot revive a stopped owner. */
    if(e.state<VIDEO_STOPPING && (s->state>=VIDEO_STOPPING ||
       (e.state<s->state && e.state<VIDEO_BUFFERING))) return false;
    if(e.state==VIDEO_STOPPING && s->state>VIDEO_STOPPING) return false;
    if(e.released && e.state<VIDEO_RELEASING) return false;
    if(e.state==VIDEO_UNCERTAIN && !e.error) e.error=VIDEO_CLEANUP_ERROR;
    if(e.error && !s->error.kind) s->error=(video_error_t){e.error,s->state,e.native_code};
    if(e.error) s->outcome=VIDEO_FAILED;
    else if(s->outcome==VIDEO_PENDING) s->outcome=e.outcome;
    if(e.state>=VIDEO_STOPPING && s->outcome==VIDEO_PENDING) s->outcome=VIDEO_CANCELLED;
    s->observed|=e.observed;
    s->released|=e.released&s->required;
    if(s->state!=VIDEO_UNCERTAIN) s->state=e.state;
    if(s->released==s->required) s->state=VIDEO_IDLE;
    ++s->revision;
    return true;
}
