#include "src/platform/audio/linux_audio.h"
#include "src/platform/linux/board_port.h"
#include "src/services/simulation/mock_catalog.h"
#include "src/core/player/fm_request.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if(!(x)) { fprintf(stderr,"FM integration failure %d\n",__LINE__); exit(1); } } while(0)
static unsigned levels[BOARD_CONTROL_COUNT]={0,1,0,0,0,0,0,1};
static bool fail_volume_once,last_mute;
static unsigned unmute_count,tuner_power_count,stop_count,tune_count,max_raw;
static bool fail_gpio;
static bool fail_codec;
static unsigned codec_count;
static unsigned tuned=87900,search_count,search_result=98800;
static bool tuned_dab;
static unsigned stereo_count;
static unsigned stored_total=3, database_reads;
static bool database_nak;
static bool identity_fixture,identity_mismatch,identity_name_changed,identity_nak;
static unsigned identity_reads;
static const uint8_t identity_info[8]={0,1,0,0,0x52,1,0x51,0x11};
static int expected_direction;
static bool searched,search_nak,search_hang,bad_mode;
static bool rds_available,rds_nak,rds_change_ps, text_nak, quality_nak;
static unsigned rds_ps_reads;
static uint32_t search_at;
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
    if(fail_volume_once) { fail_volume_once=false; return false; }
    last_mute=muted;
    unsigned raw=muted?0:(percent*16+50)/100;
    if(raw>max_raw) max_raw=raw;
    return true;
}
bool t4b_uart_open(t4b_uart_t *u,const char *path)
{ CHECK(!strcmp(path,"/dev/ttymxc4")); u->fd=1; u->failed=false; u->sent=0; return true; }
bool t4b_uart_acquire(t4b_uart_t *u,const char *path) { u->configured=false; return t4b_uart_open(u,path); }
bool t4b_uart_configure(t4b_uart_t *u) { u->configured=u->fd>=0 && !u->failed; return u->configured; }
void t4b_uart_close(t4b_uart_t *u) { u->fd=-1; u->sent=0; u->transaction.status=T4B_IDLE; }
void t4b_uart_cancel(t4b_uart_t *u)
{
    if(u->transaction.status==T4B_WAITING && u->sent) u->failed=true;
    u->sent=0; u->transaction.status=T4B_IDLE;
}
bool t4b_uart_begin(t4b_uart_t *u,const t4b_frame_t *request,uint8_t type,
                    uint8_t message,size_t minimum,size_t maximum,uint32_t now,uint32_t timeout)
{
    (void)timeout;
    if(u->fd<0 || u->failed) return false;
    CHECK(type==request->type || type==0);
    u->sent=0;
    if (request->type==0 && message==1 && request->length==0)
        CHECK(request->message==0); /* GetSysRdy request 0, response 1. */
    if (request->type==1 && request->message==0x10)
        CHECK(minimum==1 && maximum==3); /* Live T4B status frame has three bytes. */
    u->transaction.status=T4B_WAITING;
    u->transaction.reply_type=type; u->transaction.reply_message=message;
    u->transaction.reply.length=maximum;
    memset(u->transaction.reply.payload,0,sizeof(u->transaction.reply.payload));
    if(request->type==1 && request->message==0) {
        CHECK(request->length==5 && request->payload[0]<=1);
        unsigned f=((unsigned)request->payload[1]<<24)|((unsigned)request->payload[2]<<16)|
                   ((unsigned)request->payload[3]<<8)|request->payload[4];
        tuned_dab=request->payload[0]==0;
        CHECK(tuned_dab?f<64:fm_frequency_valid(f)); tuned=f; searched=false; ++tune_count;
        rds_ps_reads=0;
    }
    if(request->type==1 && request->message==0x20) {
        CHECK(request->length==1 && request->payload[0]==1);
        ++stereo_count;
    }
    if(request->type==1 && request->message==3) {
        CHECK(request->length==1 && request->payload[0]==(expected_direction>0?1:0));
        CHECK(!levels[BOARD_AMP_POWER] && !levels[BOARD_AMP_UNMUTE]);
        searched=true; search_at=now; ++search_count;
        if(search_nak) u->transaction.status=T4B_NAK;
    }
    if(request->type==1 && request->message==2) ++stop_count;
    if(request->type==1 && request->message==0x22) CHECK(request->payload[0]==2);
    if(request->type==1 && request->message==0x13) {
        ++database_reads;
        CHECK(!request->length && minimum==4 && maximum==4);
        if(database_nak) u->transaction.status=T4B_NAK;
    }
    if(request->type==1 && request->message==0x2d && !identity_fixture) {
        const uint8_t expected[]={0xff,0xff,0xff,0xff,1};
        CHECK(request->length==sizeof(expected) && !memcmp(request->payload,expected,sizeof(expected)));
    }
    if(request->type==1 && request->message==0x2d && rds_nak)
        u->transaction.status=T4B_NAK;
    if(request->type==1 && request->message==0x49) {
        CHECK(request->length==4 && minimum==8 && maximum==8);
        if(identity_nak) u->transaction.status=T4B_NAK;
    }
    if(request->type==1 && ((request->message==0x2e && text_nak) ||
        (request->message==0x48 && quality_nak))) u->transaction.status=T4B_NAK;
    return true;
}
void t4b_uart_poll(t4b_uart_t *u,uint32_t now)
{
    (void)now;
    if(u->transaction.status!=T4B_WAITING) return;
    u->sent=7; /* This mock completes the response in the same poll. */
    u->transaction.status=T4B_DONE;
    uint8_t message=u->transaction.reply_message;
    if(message==2 && u->transaction.reply.length==4) {
        u->transaction.reply.payload[0]=0;
        u->transaction.reply.payload[1]=0;
        u->transaction.reply.payload[2]=8;
        u->transaction.reply.payload[3]=10;
    }
    if(message==0x10 && searched && (search_hang || now-search_at<800))
        u->transaction.reply.payload[0]=1;
    if(message==0x11) u->transaction.reply.payload[0]=tuned_dab?0:searched && bad_mode?0:1;
    if(message==0x12) {
        unsigned khz=searched?search_result:tuned;
        for(unsigned i=0;i<4;++i) u->transaction.reply.payload[i]=(uint8_t)(khz>>(24-i*8));
    }
    if(message==0x15) u->transaction.reply.payload[0]=42;
    if(message==0x13)
        for(unsigned i=0;i<4;++i) u->transaction.reply.payload[i]=(uint8_t)(stored_total>>(24-i*8));
    if(message==0x48) u->transaction.reply.payload[0]=0; /* Zero is a valid measurement. */
    if(identity_fixture && message==0x49) {
        ++identity_reads;
        memcpy(u->transaction.reply.payload,identity_info,8);
        if(identity_mismatch) ++u->transaction.reply.payload[5];
    }
    if(identity_fixture && (message==0x2d || message==0x41)) {
        const uint8_t text[]={0,(uint8_t)(identity_name_changed?'X':message==0x2d?'R':'M'),0,'1',0,0};
        u->transaction.reply.length=sizeof(text);
        memcpy(u->transaction.reply.payload,text,sizeof(text));
        return;
    }
    if(rds_available && message==0x68) {
        u->transaction.reply.length=2;
        u->transaction.reply.payload[0]=0x52;
        u->transaction.reply.payload[1]=0x01;
    }
    if(rds_available && message==0x2d) {
        const uint8_t ps[]={0,'R',0,(uint8_t)(rds_change_ps && ++rds_ps_reads%2==0?'2':'1'),0,0};
        u->transaction.reply.length=sizeof(ps);
        memcpy(u->transaction.reply.payload,ps,sizeof(ps));
    }
    if(rds_available && message==0x2e) {
        const uint8_t text[]={0,'R',0,'A',0,'I',0,0};
        u->transaction.reply.length=sizeof(text);
        memcpy(u->transaction.reply.payload,text,sizeof(text));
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
    fail_volume_once=true;
    CHECK(!linux_audio_controls(&adapter,35,true) && !last_mute);
    CHECK(linux_audio_controls(&adapter,35,true) && last_mute);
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
    /* Manual 50 kHz, both boundaries, both seek directions (including wrap),
     * invalid indices, NAK, deadline and cancellation use the real adapter. */
    CHECK(!fm_frequency_valid(87450) && !fm_frequency_valid(108050) && !fm_frequency_valid(98701));
    unsigned decoded; int direction;
    CHECK(!fm_request_decode(FM_REQUEST_FLAG|FM_BACKWARD_FLAG|FM_FORWARD_FLAG|98700,&decoded,&direction));
    const unsigned manual[]={87500,98750,108000};
    for(unsigned i=0;i<3;++i) {
        port=linux_audio_port(&adapter); player_init(&player,port);
        CHECK(player_request(&player,RADIO_FM,fm_request(manual[i],0),0));
        for(uint32_t now=0;now<40000;++now) player_poll(&player,now);
        CHECK(player.status==PLAYER_PLAYING && player.fm_frequency==manual[i]);
        player_stop(&player,40000);
        for(uint32_t now=40000;now<45000;++now) player_poll(&player,now);
        CHECK(player.status==PLAYER_STOPPED && !player.owned);
    }
    for(int scenario=0;scenario<9;++scenario) {
        port=linux_audio_port(&adapter); player_init(&player,port);
        unmute_count=search_count=0; searched=false;
        expected_direction=scenario%2?-1:1;
        search_result=scenario==0?87500:scenario==1?108000:98800;
        search_nak=scenario==2; search_hang=scenario==3 || scenario==4;
        bad_mode=scenario==5;
        if(scenario==6) search_result=108050;
        if(scenario==7) search_result=98700; /* No new station. */
        if(scenario==8) search_result=98701;
        CHECK(player_request(&player,RADIO_FM,fm_request(98700,expected_direction),0));
        uint32_t now=0;
        for(;now<100000;++now) {
            player_poll(&player,now);
            if(scenario==4 && searched) { player_stop(&player,now); break; }
        }
        if(scenario<2) CHECK(player.status==PLAYER_PLAYING && player.fm_frequency==search_result && unmute_count==1);
        else if(scenario!=4) CHECK(player.status==PLAYER_ERROR && !player.owned && !unmute_count && !player.fm_frequency);
        else CHECK(player.status==PLAYER_STOPPING);
        CHECK(search_count==1);
        player_stop(&player,now);
        for(unsigned elapsed=0;elapsed<8000;++elapsed) player_poll(&player,now+elapsed);
        CHECK(player.status==PLAYER_STOPPED && !player.owned);
        CHECK(!levels[BOARD_AMP_POWER] && !levels[BOARD_AMP_UNMUTE] &&
              levels[BOARD_AMP_FAULT] && !levels[BOARD_TUNER_POWER]);
    }
    /* A complete repeated same-tune RDS observation may name the current
     * playback; a PS NAK must keep FM playing and fall back to frequency. */
    port=linux_audio_port(&adapter); player_init(&player,port);
    rds_available=true; rds_nak=false;
    CHECK(player_request(&player,RADIO_FM,fm_request(87600,0),0));
    for(uint32_t now=0;now<50000;++now) player_poll(&player,now);
    CHECK(player.status==PLAYER_PLAYING && adapter.fm.rds.valid &&
          adapter.fm.rds.sample_generation>0 &&
          adapter.fm.rds.frequency==87600 && !strcmp(adapter.fm.rds.name,"R1") &&
          !strcmp(adapter.fm.rds.text,"RAI"));
    CHECK(!adapter.fm.reception.strength_valid);
    text_nak=true;
    for(uint32_t now=50000;now<70000;++now) player_poll(&player,now);
    CHECK(adapter.fm.rds.valid && !strcmp(adapter.fm.rds.name,"R1") && !adapter.fm.rds.text[0]);
    text_nak=false;
    player_stop(&player,70000);
    CHECK(!adapter.fm.rds.valid && !adapter.fm.reception.strength_valid);
    for(uint32_t now=70000;now<74000;++now) player_poll(&player,now);
    CHECK(player.status==PLAYER_STOPPED && !levels[BOARD_TUNER_POWER]);
    port=linux_audio_port(&adapter); player_init(&player,port);
    rds_change_ps=true;
    CHECK(player_request(&player,RADIO_FM,fm_request(87600,0),0));
    for(uint32_t now=0;now<50000;++now) player_poll(&player,now);
    CHECK(player.status==PLAYER_PLAYING && !adapter.fm.rds.valid);
    player_stop(&player,50000);
    for(uint32_t now=50000;now<54000;++now) player_poll(&player,now);
    CHECK(player.status==PLAYER_STOPPED && !levels[BOARD_TUNER_POWER]);
    port=linux_audio_port(&adapter); player_init(&player,port);
    rds_change_ps=false; rds_nak=true;
    CHECK(player_request(&player,RADIO_FM,fm_request(98700,0),0));
    for(uint32_t now=0;now<50000;++now) player_poll(&player,now);
    CHECK(player.status==PLAYER_PLAYING && !adapter.fm.rds.valid);
    rds_nak=false;
    for(uint32_t now=50000;now<70000;++now) player_poll(&player,now);
    CHECK(adapter.fm.rds.valid && adapter.fm.rds.frequency==98700);
    player_stop(&player,70000);
    for(uint32_t now=70000;now<74000;++now) player_poll(&player,now);
    CHECK(player.status==PLAYER_STOPPED && !levels[BOARD_TUNER_POWER]);
    /* DAB uses stored index, stereo mode and the same validated speaker
     * power/route/stop chain; an absent catalog cannot start hardware. */
    port=linux_audio_port(&adapter); player_init(&player,port);
    CHECK(!player_request(&player,RADIO_DAB,1,0));
    linux_audio_set_dab_count(&adapter,3);
    unmute_count=stereo_count=0;
    CHECK(player_request(&player,RADIO_DAB,1,0));
    for(uint32_t now=0;now<40000 && player.status==PLAYER_STARTING;++now) player_poll(&player,now);
    CHECK(player.status==PLAYER_PLAYING && adapter.fm.dab_mode && adapter.fm.dab_index==1 &&
          stereo_count==1 && tuned==1 && unmute_count==1 && !adapter.fm.rds.valid);
    for(uint32_t now=40000;now<45000;++now) player_poll(&player,now);
    CHECK(adapter.fm.reception.dab && adapter.fm.reception.identity==1 &&
          adapter.fm.reception.quality_valid && adapter.fm.reception.quality==0);
    quality_nak=true;
    for(uint32_t now=45000;now<55000;++now) player_poll(&player,now);
    CHECK(!adapter.fm.reception.quality_valid && player.status==PLAYER_PLAYING);
    player_stop(&player,55000);
    for(uint32_t now=55000;now<60000 && player.status==PLAYER_STOPPING;++now) player_poll(&player,now);
    CHECK(player.status==PLAYER_STOPPED && !levels[BOARD_TUNER_POWER] &&
          !levels[BOARD_AMP_POWER] && !levels[BOARD_AMP_UNMUTE]);
    /* DAB cannot acquire the UART before scan cleanup is confirmed. */
    fm_scan_t scan; fm_scan_init(&scan); scan.running=true;
    linux_audio_set_scan(&adapter,&scan);
    unsigned prior_tunes=tune_count;
    CHECK(player_request(&player,RADIO_DAB,1,60000));
    for(uint32_t now=60000;now<61000;++now) player_poll(&player,now);
    CHECK(atomic_load(&scan.cancel) && adapter.deferred && tune_count==prior_tunes);
    scan.running=false; scan.failed=true; atomic_store(&scan.released,true);
    for(uint32_t now=61000;now<90000;++now) player_poll(&player,now);
    CHECK(player.status==PLAYER_PLAYING && tune_count==prior_tunes+1 && tuned_dab);
    player_stop(&player,90000);
    for(uint32_t now=90000;now<95000;++now) player_poll(&player,now);
    atomic_store(&scan.released,false);
    CHECK(!player_request(&player,RADIO_DAB,1,95000));
    CHECK(!player_request(&player,RADIO_FM,fm_request(98700,0),95001));
    CHECK(!adapter.real_fm && !levels[BOARD_TUNER_POWER]);
    /* A cache hit has no scanner owner: FM must remain available. */
    atomic_store(&scan.released,true);
    CHECK(player_request(&player,RADIO_FM,fm_request(98700,0),96000));
    for(uint32_t now=96000;now<125000;++now) player_poll(&player,now);
    CHECK(player.status==PLAYER_PLAYING);
    player_stop(&player,125000);
    for(uint32_t now=125000;now<130000;++now) player_poll(&player,now);
    CHECK(player.status==PLAYER_STOPPED && !levels[BOARD_TUNER_POWER]);
    /* Host catalog present, but target DB empty/out-of-range/unreadable:
     * no Play and no amplifier unmute; Stop/power-off still required. */
    for(unsigned scenario=0;scenario<3;++scenario) {
        port=linux_audio_port(&adapter); player_init(&player,port);
        linux_audio_set_dab_count(&adapter,57);
        stored_total=scenario==0?0:scenario==1?3:57;
        database_nak=scenario==2;
        unsigned before_tunes=tune_count, before_unmute=unmute_count;
        CHECK(player_request(&player,RADIO_DAB,3,0));
        for(uint32_t now=0;now<40000;++now) player_poll(&player,now);
        CHECK(tune_count==before_tunes && unmute_count==before_unmute);
        CHECK(!levels[BOARD_TUNER_POWER] && !levels[BOARD_AMP_POWER]);
    }
    CHECK(database_reads>=5);
    database_nak=false; stored_total=1; identity_fixture=true;
    const uint8_t ids[1][8]={{0,1,0,0,0x52,1,0x51,0x11}};
    const char names[1][96]={"R1"}, ensembles[1][64]={"M1"};
    for(unsigned scenario=0;scenario<5;++scenario) {
        port=linux_audio_port(&adapter); player_init(&player,port);
        linux_audio_set_dab_catalog(&adapter,1,ids,names,ensembles);
        identity_mismatch=scenario==1;
        identity_name_changed=scenario==2;
        identity_nak=scenario==3;
        stored_total=scenario==4?0:1;
        unsigned before=tune_count,unmute=unmute_count;
        CHECK(player_request(&player,RADIO_DAB,0,0));
        for(uint32_t now=0;now<40000;++now) player_poll(&player,now);
        if(!scenario) {
            CHECK(player.status==PLAYER_PLAYING && tune_count==before+1 && identity_reads==2);
            player_stop(&player,40000);
            for(uint32_t now=40000;now<45000;++now) player_poll(&player,now);
            CHECK(player.status==PLAYER_STOPPED && !player.owned);
        } else CHECK(tune_count==before && unmute_count==unmute && !player.owned);
        CHECK(!levels[BOARD_TUNER_POWER] && !levels[BOARD_AMP_POWER]);
    }
    identity_fixture=identity_mismatch=identity_name_changed=identity_nak=false;
    CHECK(player_request(&player,RADIO_FM,fm_request(98700,0),45000));
    for(uint32_t now=45000;now<75000;++now) player_poll(&player,now);
    CHECK(player.status==PLAYER_PLAYING);
    player_stop(&player,75000);
    for(uint32_t now=75000;now<80000;++now) player_poll(&player,now);
    CHECK(player.status==PLAYER_STOPPED && !player.owned);
    puts("PASS FM integration: tune/verify, RDS valid/unstable/NAK, release before Web, early stop, GPIO fault");
    return 0;
}
