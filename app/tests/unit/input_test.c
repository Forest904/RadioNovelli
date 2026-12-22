#include "src/core/system/input.h"
#include "src/core/system/controls.h"
#include "src/services/simulation/mock_audio.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if(!(x)) { fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x); exit(1); } } while(0)
static unsigned count;
static input_action_t action;
static int delta;
static void receive(void *context,input_action_t next,int value,uint32_t now)
{
    (void)context; (void)now; ++count; action=next; delta=value;
}
int main(void)
{
    input_t input;
    input_init(&input,receive,NULL);
    input_key(&input,INPUT_POWER_KEY,false,0);
    CHECK(count==0);
    input_key(&input,INPUT_POWER_KEY,true,10);
    input_key(&input,INPUT_POWER_KEY,true,500); /* repeat cannot reset the timer */
    input_tick(&input,2009); CHECK(count==0);
    input_key(&input,INPUT_POWER_KEY,false,2009);
    CHECK(count==1 && action==INPUT_POWER_SHORT);
    input_key(&input,INPUT_POWER_KEY,true,3000);
    input_tick(&input,5000);
    CHECK(count==2 && action==INPUT_POWER_LONG);
    input_tick(&input,8000);
    input_key(&input,INPUT_POWER_KEY,false,9000);
    CHECK(count==2);
    input_key(&input,INPUT_POWER_KEY,true,10000);
    input_key(&input,INPUT_POWER_KEY,false,12000); /* delayed poll, exact boundary */
    CHECK(count==3 && action==INPUT_POWER_LONG);
    input_key(&input,INPUT_POWER_KEY,true,13000);
    input_cancel(&input);
    input_key(&input,INPUT_POWER_KEY,false,16000);
    input_tick(&input,17000); CHECK(count==3);
    input_key(&input,INPUT_POWER_KEY,true,UINT32_MAX-1000);
    input_tick(&input,999); CHECK(count==4 && action==INPUT_POWER_LONG);
    input_key(&input,INPUT_POWER_KEY,false,1200); CHECK(count==4);
    input_key(&input,INPUT_MUTE_KEY,true,1500);
    input_key(&input,INPUT_MUTE_KEY,true,1600);
    input_tick(&input,8000); CHECK(count==4);
    input_key(&input,INPUT_MUTE_KEY,false,9000);
    CHECK(count==5 && action==INPUT_MUTE);
    input_rotate(&input,INPUT_LEFT,-3,10000);
    CHECK(count==6 && action==INPUT_NAVIGATE && delta==-3);
    input_rotate(&input,INPUT_RIGHT,2,10000);
    CHECK(count==7 && action==INPUT_VOLUME && delta==2);
    input_rotate(&input,INPUT_RIGHT,0,10000); CHECK(count==7);

    mock_audio_t mock;
    player_t player;
    player_init(&player,mock_audio_port(&mock));
    controls_t c; controls_init(&c);
    controls_apply(&c,&player,INPUT_VOLUME,INT_MAX,0); CHECK(c.volume==100);
    controls_apply(&c,&player,INPUT_VOLUME,INT_MIN,1); CHECK(c.volume==0);
    controls_apply(&c,&player,INPUT_MUTE,0,2); CHECK(c.muted);
    controls_apply(&c,&player,INPUT_VOLUME,25,3); CHECK(c.muted && c.volume==25);
    CHECK(mock.starts==0 && mock.stops==0);
    controls_apply(&c,&player,INPUT_MUTE,0,UINT32_MAX-100);
    controls_tick(&c,1698); CHECK(c.volume_visible);
    controls_tick(&c,1699); CHECK(!c.volume_visible);
    player_request(&player,RADIO_FM,0,2000);
    controls_apply(&c,&player,INPUT_POWER_SHORT,0,2001);
    player_poll(&player,5000);
    CHECK(c.power==CONTROL_STANDBY && player.status==PLAYER_STOPPED);
    controls_apply(&c,&player,INPUT_VOLUME,10,5001); CHECK(c.volume==25);
    controls_apply(&c,&player,INPUT_POWER_SHORT,0,5100);
    CHECK(c.power==CONTROL_AWAKE && mock.starts==1);
    controls_apply(&c,&player,INPUT_POWER_LONG,0,5200);
    CHECK(c.power==CONTROL_SHUTDOWN_PREVIEW && player.status==PLAYER_STOPPED);
    controls_wake(&c); CHECK(c.power==CONTROL_SHUTDOWN_PREVIEW && mock.starts==1);
    controls_init(&c);
    controls_apply(&c,&player,INPUT_POWER_SHORT,0,5300);
    CHECK(c.power==CONTROL_STANDBY);
    controls_apply(&c,&player,INPUT_POWER_LONG,0,5400);
    CHECK(c.power==CONTROL_SHUTDOWN_PREVIEW && mock.starts==1);
    puts("PASS: short/long boundary, repeat, cancellation, tick wrap, distinct encoders, mute, clamped volume, overlay, silent wake");
    return 0;
}
