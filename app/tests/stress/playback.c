#include "tests/fixtures/player.h"
#include <dirent.h>
#include <errno.h>
#include <sys/wait.h>

static unsigned descriptors(void)
{
    DIR *dir=opendir("/proc/self/fd");
    CHECK(dir);
    unsigned n=0;
    while(readdir(dir)) ++n;
    CHECK(!closedir(dir));
    return n;
}
int main(void)
{
    player_t p;
    fake_t f;
    init(&p,&f);
    unsigned baseline=descriptors();
    radio_source_t sources[]={RADIO_FM,RADIO_CD,RADIO_SD,RADIO_WEB,RADIO_DAB};
    for(unsigned i=0;i<1000;++i) {
        uint32_t t=i*100;
        f.head=f.tail=0;
        CHECK(player_request(&p,sources[i%5],0,t));
        uint32_t previous=f.id;
        event(&f,previous,AUDIO_STARTED);
        player_poll(&p,t+1);
        CHECK(player_request(&p,sources[(i+1)%5],0,t+2));
        event(&f,previous,AUDIO_STARTED);
        player_poll(&p,t+3);
        CHECK(p.status==PLAYER_STOPPING);
        event(&f,f.stop_id,AUDIO_RELEASED);
        player_poll(&p,t+4);
        CHECK(p.source==sources[(i+1)%5] && f.id!=previous);
        event(&f,f.id,AUDIO_STARTED);
        player_poll(&p,t+5);
        player_stop(&p,t+6);
        event(&f,f.stop_id,AUDIO_RELEASED);
        player_poll(&p,t+7);
        CHECK(p.status==PLAYER_STOPPED && !p.owned && !p.queued && !f.owned);
        CHECK(descriptors()==baseline);
        CHECK(waitpid(-1,NULL,WNOHANG)==-1 && errno==ECHILD);
    }
    CHECK(f.starts==2000 && f.stops==2000);
    puts("PASS 1000 source transitions, stale events, Stop, fd and child checks");
    return 0;
}
