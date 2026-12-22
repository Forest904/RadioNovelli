#include "src/core/player/player.h"
#include "src/services/simulation/mock_audio.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if(!(x)) { fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while(0)
int main(void)
{
    mock_audio_t m;
    player_t p;
    player_init(&p, mock_audio_port(&m));
    CHECK(p.status == PLAYER_STOPPED && m.starts == 0 && m.stops == 0);
    CHECK(!player_request(&p, RADIO_DAB, 0, 0) && m.starts == 0);
    CHECK(p.status == PLAYER_ERROR);
    player_stop(&p,0);
    CHECK(player_request(&p, RADIO_FM, 1, 10));
    CHECK(p.status == PLAYER_STARTING);
    player_poll(&p, 259);
    CHECK(p.status == PLAYER_STARTING);
    player_poll(&p, 260);
    CHECK(p.status == PLAYER_PLAYING && p.item == 1);
    CHECK(!player_request(&p, (radio_source_t)99, 0, 300));
    CHECK(p.status == PLAYER_PLAYING && p.source == RADIO_FM);
    CHECK(player_request(&p, RADIO_CD, 2, 300));
    player_stop(&p,0);
    player_poll(&p, 900);
    CHECK(p.status == PLAYER_STOPPED);
    CHECK(player_request(&p, RADIO_SD, 0, 1000));
    uint32_t obsolete = p.request;
    CHECK(player_request(&p, RADIO_WEB, 1, 1001));
    m.request = obsolete; /* An old completion must not start a new intent. */
    player_poll(&p, 2000);
    CHECK(p.status == PLAYER_STARTING);
    player_stop(&p,0);
    m.fail_next = true;
    CHECK(player_request(&p, RADIO_FM, 0, UINT32_MAX - 100));
    player_poll(&p, 200);
    CHECK(p.status == PLAYER_ERROR);
    player_stop(&p,0);
    CHECK(p.status == PLAYER_STOPPED);
    puts("PASS: silent init, DAB, confirmed playback, cancel, stale result, failure, tick wrap");
    return 0;
}
