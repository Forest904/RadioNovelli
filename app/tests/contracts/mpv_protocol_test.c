#include "src/services/video/mpv_protocol.h"
#include <assert.h>
#include <string.h>

int main(void)
{
    video_session_t s={0};
    assert(video_begin(&s,(video_source_t){.kind=VIDEO_DVD,.disc={2,3}},77));
    mpv_protocol_t p={0};
    char huge[4096]; memset(huge,' ',sizeof(huge));
    const char *loaded="{\"event\":\"file-loaded\"}\n";
    mpv_receive(&p,&s,huge,sizeof(huge));
    mpv_receive(&p,&s,loaded,strlen(loaded));
    const char *fake="{\"data\":\"file-loaded\"}\n{\"event\":\"playback-restart\"}\n";
    mpv_receive(&p,&s,fake,strlen(fake));
    assert(!s.snapshot.observed);
    for(size_t i=0;loaded[i];i++) mpv_receive(&p,&s,loaded+i,1);
    assert(s.snapshot.observed==VIDEO_OPENED);
    mpv_receive(&p,&s,fake,strlen(fake));
    assert(s.snapshot.state==VIDEO_PLAYING && !(s.snapshot.observed&VIDEO_PRESENTED));
    video_command_t pause={VIDEO_PAUSE,0,77};
    assert(mpv_encode(&p,&s.snapshot,pause,huge,sizeof(huge))>0);
    assert(strstr(huge,"\"request_id\":1"));
    const char *wrong="{\"request_id\":2,\"error\":\"success\"}\n";
    mpv_receive(&p,&s,wrong,strlen(wrong));
    const char *metric="{\"request_id\":-1,\"error\":\"success\",\"data\":42.8}\n";
    mpv_receive(&p,&s,metric,strlen(metric));
    assert(s.snapshot.position_s==42);
    assert(p.pending==1 && s.snapshot.state==VIDEO_PLAYING);
    const char *reply="{\"error\":\"success\",\"request_id\":1}\n";
    mpv_receive(&p,&s,reply,strlen(reply));
    assert(!p.pending && s.snapshot.state==VIDEO_PAUSED);
    assert(mpv_encode(&p,&s.snapshot,(video_command_t){VIDEO_SEEK_PERCENT,42,77},huge,sizeof(huge))>0);
    const char *bad="{\"request_id\":2,\"error\":\"failed\"}\n";
    mpv_receive(&p,&s,bad,strlen(bad));
    assert(p.failed && !p.pending);
    return 0;
}
