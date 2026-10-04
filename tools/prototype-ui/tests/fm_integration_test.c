#include "platform/linux_audio.h"
#include "platform/board_port.h"
#include "services/mock_catalog.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if(!(x)) { fprintf(stderr,"FM integration failure %d\n",__LINE__); exit(1); } } while(0)
static unsigned levels[BOARD_CONTROL_COUNT]={0,1,0,0,0,0,0,1};
static unsigned unmute_count,tuner_power_count,stop_count,tune_count,max_raw;
static bool fail_gpio;
static bool fail_codec;
static unsigned codec_count;
bool fm_codec_initialize(void)
{
    CHECK(!levels[BOARD_AMP_POWER] && !levels[BOARD_AMP_UNMUTE] && levels[BOARD_AMP_FAULT]);
    ++codec_count;
    return !fail_codec;
}
bool board_request(board_control_t control,unsigned value)
{
    CHECK(control<BOARD_CONTROL_COUNT && value<2);
    if(fail_gpio) return false;
    if(control==BOARD_AMP_UNMUTE && value) ++unmute_count;
    if(control==BOARD_TUNER_POWER && value) ++tuner_power_count;
    levels[control]=value; return true;
}
bool board_read(board_control_t control,unsigned *value)
{ *value=levels[control]; return true; }
bool fm_mixer_open(fm_mixer_t *m) { m->handle=(struct mixer *)m; return true; }
void fm_mixer_close(fm_mixer_t *m) { m->handle=NULL; }
bool fm_mixer_route(fm_mixer_t *m,bool enabled) { CHECK(m->handle); (void)enabled; return true; }
bool fm_mixer_volume(fm_mixer_t *m,unsigned percent,bool muted)
{
    CHECK(m->handle && percent<=100);
    unsigned raw=muted?0:(percent*16+50)/100;
    if(raw>max_raw) max_raw=raw;
    return true;
}
bool t4b_uart_open(t4b_uart_t *u,const char *path)
{ CHECK(!strcmp(path,"/dev/ttymxc4")); u->fd=1; u->failed=false; return true; }
void t4b_uart_close(t4b_uart_t *u) { u->fd=-1; u->transaction.status=T4B_IDLE; }
void t4b_uart_cancel(t4b_uart_t *u) { u->transaction.status=T4B_IDLE; }
bool t4b_uart_begin(t4b_uart_t *u,const t4b_frame_t *request,uint8_t type,
                    uint8_t message,size_t minimum,size_t maximum,uint32_t now,uint32_t timeout)
{
    (void)now; (void)timeout;
    CHECK(u->fd>=0 && !u->failed && (type==request->type || type==0));
    if (request->type==0 && message==1 && request->length==0)
        CHECK(request->message==0); /* GetSysRdy request 0, response 1. */
    if (request->type==1 && request->message==0x10)
        CHECK(minimum==1 && maximum==3); /* Live T4B status frame has three bytes. */
    u->transaction.status=T4B_WAITING;
    u->transaction.reply_type=type; u->transaction.reply_message=message;
    u->transaction.reply.length=maximum;
    if(request->type==1 && request->message==0) {
        CHECK(request->length==5 && request->payload[0]==1);
        unsigned f=((unsigned)request->payload[1]<<24)|((unsigned)request->payload[2]<<16)|
                   ((unsigned)request->payload[3]<<8)|request->payload[4];
        CHECK(f==87900); ++tune_count;
    }
    if(request->type==1 && request->message==2) ++stop_count;
    if(request->type==1 && request->message==0x22) CHECK(request->payload[0]==2);
    return true;
}
void t4b_uart_poll(t4b_uart_t *u,uint32_t now)
{
    (void)now;
    if(u->transaction.status!=T4B_WAITING) return;
    u->transaction.status=T4B_DONE;
    uint8_t message=u->transaction.reply_message;
    if(message==2 && u->transaction.reply.length==4) {
        u->transaction.reply.payload[0]=0;
        u->transaction.reply.payload[1]=0;
        u->transaction.reply.payload[2]=8;
        u->transaction.reply.payload[3]=10;
    }
    if(message==0x11) u->transaction.reply.payload[0]=1;
    if(message==0x12) {
        u->transaction.reply.payload[0]=0;
        u->transaction.reply.payload[1]=1;
        u->transaction.reply.payload[2]=0x57;
        u->transaction.reply.payload[3]=0x5c;
    }
}
int main(void)
{
    linux_audio_t adapter;
    player_t player;
    audio_port_t port=linux_audio_port(&adapter);
    player_init(&player,port);
    CHECK(linux_audio_controls(&adapter,100,false));
    CHECK(player_request(&player,RADIO_FM,0,0));
    for(uint32_t now=0;now<40000 && player.status==PLAYER_STARTING;++now)
        player_poll(&player,now);
    CHECK(player.status==PLAYER_PLAYING && tune_count==1 && unmute_count==1 && max_raw==16 && codec_count==1);
    CHECK(levels[BOARD_AMP_UNMUTE]==1 && levels[BOARD_TUNER_POWER]==1);
    CHECK(linux_audio_controls(&adapter,35,true));
    CHECK(player_request(&player,RADIO_WEB,0,40001));
    CHECK(player.status==PLAYER_STOPPING);
    for(uint32_t now=40001;now<45000 && player.status!=PLAYER_PLAYING;++now)
        player_poll(&player,now);
    CHECK(player.status==PLAYER_PLAYING && player.source==RADIO_WEB);
    CHECK(stop_count==1 && levels[BOARD_AMP_UNMUTE]==0 && levels[BOARD_AMP_POWER]==0 &&
          levels[BOARD_TUNER_POWER]==0 && !adapter.real_fm);
    player_stop(&player,45000);
    CHECK(player.status==PLAYER_STOPPED && !player.owned);
    /* Stop in the five-second tuner wait: no amplifier unmute may follow. */
    unmute_count=0;
    port=linux_audio_port(&adapter); player_init(&player,port);
    CHECK(linux_audio_controls(&adapter,100,false));
    CHECK(player_request(&player,RADIO_FM,0,0));
    for(uint32_t now=0;now<4000;++now) player_poll(&player,now);
    CHECK(player.status==PLAYER_STARTING && !unmute_count);
    player_stop(&player,4000);
    for(uint32_t now=4000;now<8000 && player.status==PLAYER_STOPPING;++now)
        player_poll(&player,now);
    CHECK(player.status==PLAYER_STOPPED && !player.owned && !unmute_count);
    CHECK(levels[BOARD_TUNER_POWER]==0 && levels[BOARD_AMP_POWER]==0);
    /* PCM configuration failure must clean up without powering the amp. */
    port=linux_audio_port(&adapter); player_init(&player,port);
    fail_codec=true;
    CHECK(player_request(&player,RADIO_FM,0,0));
    for(uint32_t now=0;now<40000;++now) player_poll(&player,now);
    CHECK(!unmute_count && !levels[BOARD_AMP_POWER] && !levels[BOARD_TUNER_POWER]);
    CHECK(player.status!=PLAYER_PLAYING && !player.owned);
    fail_codec=false;
    /* GPIO refusal during startup must never produce AUDIO_STARTED. */
    port=linux_audio_port(&adapter); player_init(&player,port);
    fail_gpio=true;
    CHECK(player_request(&player,RADIO_FM,0,0));
    for(uint32_t now=0;now<12000 && player.status!=PLAYER_FAULT;++now)
        player_poll(&player,now);
    CHECK(player.status==PLAYER_FAULT && !unmute_count);
    fail_gpio=false;
    puts("PASS FM integration: tune/verify, volume cap, release before Web, early stop, GPIO fault");
    return 0;
}
