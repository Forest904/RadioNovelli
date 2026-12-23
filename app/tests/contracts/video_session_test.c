#include "src/core/video/session.h"
#include "src/core/resources/resources.h"
#include <assert.h>

int main(void)
{
    video_session_t s={0};
    assert(!video_begin(&s,(video_source_t){.kind=VIDEO_DVD},1));
    for(unsigned i=VIDEO_REQUESTED;i<=VIDEO_PAUSED;i++) {
        assert(video_begin(&s,(video_source_t){.kind=VIDEO_FILE},i));
        assert(video_observe(&s,(video_event_t){.id=i,.state=i}));
        assert(video_accepts(&s.snapshot,(video_command_t){VIDEO_STOP,0,i}));
        assert(!video_accepts(&s.snapshot,(video_command_t){VIDEO_SEEK_PERCENT,101,i}));
        assert(!video_accepts(&s.snapshot,(video_command_t){VIDEO_STOP,0,i-1}));
        assert(video_observe(&s,(video_event_t){.id=i,.state=VIDEO_STOPPING}));
        assert(video_observe(&s,(video_event_t){.id=i,.state=VIDEO_STOPPING}));
        assert(!video_observe(&s,(video_event_t){.id=i,.state=VIDEO_PLAYING}));
        assert(video_observe(&s,(video_event_t){.id=i,.state=VIDEO_RELEASING,.released=VIDEO_RELEASE_PROCESS}));
        assert(!video_begin(&s,(video_source_t){.kind=VIDEO_CAMERA},i+1));
        assert(video_observe(&s,(video_event_t){.id=i,.state=VIDEO_UNCERTAIN,.released=VIDEO_RELEASE_AUDIO}));
        assert(s.snapshot.state==VIDEO_UNCERTAIN && s.snapshot.outcome==VIDEO_FAILED);
        assert(video_observe(&s,(video_event_t){.id=i,.state=VIDEO_RELEASING,.released=VIDEO_RELEASE_DISPLAY}));
        assert(s.snapshot.state==VIDEO_IDLE && s.snapshot.error.kind==VIDEO_CLEANUP_ERROR);
    }
    assert(video_begin(&s,(video_source_t){.kind=VIDEO_CAMERA},55));
    assert(!video_observe(&s,(video_event_t){.id=54,.state=VIDEO_PLAYING}));
    assert(!video_accepts(&s.snapshot,(video_command_t){VIDEO_PAUSE,0,55}));
    assert(video_observe(&s,(video_event_t){.id=55,.state=VIDEO_RELEASING,.released=VIDEO_RELEASE_DISPLAY}));
    assert(video_begin(&s,(video_source_t){.kind=VIDEO_YOUTUBE},56));
    assert(s.snapshot.engine==VIDEO_CHROMIUM);
    assert(video_observe(&s,(video_event_t){.id=56,.state=VIDEO_LOADING,.observed=VIDEO_OPENED}));
    assert(!(s.snapshot.observed&(VIDEO_RUNNING|VIDEO_PRESENTED)));
    assert(video_observe(&s,(video_event_t){.id=56,.state=VIDEO_PLAYING}));
    assert(video_observe(&s,(video_event_t){.id=56,.state=VIDEO_BUFFERING}));
    assert(!video_observe(&s,(video_event_t){.id=56,.state=VIDEO_PREPARING}));
    resource_arbiter_t r; resources_init(&r);
    resource_grant_t g=resources_request(&r,SERVICE_VIDEO_DISPLAY,1,RESOURCE_DISPLAY_VIDEO,true);
    assert(g.result==RESOURCE_GRANTED && resources_uncertain(&r,SERVICE_VIDEO_DISPLAY,g.token));
    assert(resources_request(&r,SERVICE_CAMERA,2,RESOURCE_DISPLAY_VIDEO,true).result==RESOURCE_PENDING);
    assert(resources_release_confirm(&r,SERVICE_VIDEO_DISPLAY,g.token));
    assert(resources_retry(&r,SERVICE_CAMERA,2).result==RESOURCE_GRANTED);
    return 0;
}
