#define _GNU_SOURCE
#include "platform/fm_scan.h"
#include "platform/linux_audio.h"
#include "platform/t4b_uart.h"
#include "platform/board_port.h"
#include "services/t4b_frame.h"
#include "core/resources.h"
#include "core/fm_request.h"
#include <assert.h>
#include <errno.h>
#include <poll.h>
#include <pty.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static char peer_path[128];
static atomic_bool search_seen,peer_done;
static atomic_uint stop_count;
static unsigned levels[BOARD_CONTROL_COUNT];
static fm_scan_t scan;
static atomic_bool dab_mode;
static atomic_uint tuned_frequency;
static bool fail_thread_create;
int __real_pthread_create(pthread_t *,const pthread_attr_t *,void *(*)(void *),void *);
int __wrap_pthread_create(pthread_t *thread,const pthread_attr_t *attr,
                          void *(*run)(void *),void *context)
{
    return fail_thread_create?EAGAIN:__real_pthread_create(thread,attr,run,context);
}
bool fm_codec_initialize(void) { return true; }
bool fm_mixer_open(fm_mixer_t *m) { m->handle=(struct mixer *)m; return true; }
void fm_mixer_close(fm_mixer_t *m) { m->handle=NULL; }
bool fm_mixer_route(fm_mixer_t *m,bool enabled)
{ assert(m->handle); (void)enabled; return true; }
bool fm_mixer_volume(fm_mixer_t *m,unsigned volume,bool muted)
{ assert(m->handle && volume<=100); (void)muted; return true; }

bool __real_t4b_uart_open(t4b_uart_t *,const char *);
bool __real_t4b_uart_acquire(t4b_uart_t *,const char *);
bool __wrap_t4b_uart_acquire(t4b_uart_t *uart,const char *path)
{
    assert(!strcmp(path,"/dev/ttymxc4"));
    return __real_t4b_uart_acquire(uart,peer_path);
}
bool __wrap_t4b_uart_open(t4b_uart_t *uart,const char *path)
{
    assert(!strcmp(path,"/dev/ttymxc4"));
    return __real_t4b_uart_open(uart,peer_path);
}
bool board_read(board_control_t pin,unsigned *value)
{ assert(pin<BOARD_CONTROL_COUNT); *value=levels[pin]; return true; }
bool board_request(board_control_t pin,unsigned value)
{ assert(pin<BOARD_CONTROL_COUNT && value<=1); levels[pin]=value; return true; }
static void reply(int fd,const t4b_frame_t *request)
{
    t4b_frame_t response={.serial=request->serial};
    if(request->type==0 && request->message==2) {
        response.type=0; response.message=2; response.length=4;
        response.payload[2]=8; response.payload[3]=10;
    } else if(request->type==1 && request->message==0) {
        atomic_store(&dab_mode,request->payload[0]==0);
        unsigned frequency=0;
        for(unsigned i=1;i<5;++i) frequency=(frequency<<8)|request->payload[i];
        atomic_store(&tuned_frequency,frequency);
        response.type=0; response.message=1;
    } else if(request->type==1 && request->message==0x13) {
        response.type=1; response.message=0x13; response.length=4;
        response.payload[3]=1;
    } else if(request->type==1 && request->message>=0x10 && request->message<=0x15) {
        response.type=1; response.message=request->message;
        response.length=request->message==0x12?4:request->message==0x15?3:1;
        if(request->message==0x11) response.payload[0]=atomic_load(&dab_mode)?0:1;
        if(request->message==0x12) {
            unsigned frequency=atomic_load(&tuned_frequency);
            for(unsigned i=0;i<4;++i) response.payload[i]=(uint8_t)(frequency>>(24-8*i));
        }
    } else if(request->type==1 && request->message==0x48) {
        response.type=1; response.message=0x48; response.length=1;
    } else {
        response.type=0; response.message=1;
    }
    if(request->type==1 && request->message==3) {
        atomic_store(&search_seen,true);
        while(!atomic_load(&scan.cancel) && !atomic_load(&peer_done)) {
            const struct timespec pause={0,1000000}; nanosleep(&pause,NULL);
        }
        const struct timespec delay={0,30000000}; nanosleep(&delay,NULL);
    }
    if(request->type==1 && request->message==2) ++stop_count;
    unsigned char bytes[T4B_FRAME_MAX];
    size_t n=t4b_encode(bytes,sizeof(bytes),&response);
    assert(n && write(fd,bytes,n)==(ssize_t)n);
}
static void *peer(void *context)
{
    int fd=*(int *)context;
    t4b_parser_t parser={0};
    while(!atomic_load(&peer_done)) {
        struct pollfd pollfd={.fd=fd,.events=POLLIN};
        if(poll(&pollfd,1,100)<=0) continue;
        if(pollfd.revents&(POLLERR|POLLHUP|POLLNVAL)) break;
        unsigned char bytes[256]; ssize_t n=read(fd,bytes,sizeof(bytes));
        if(n<0 && errno==EINTR) continue;
        if(n<=0) break;
        for(ssize_t i=0;i<n;++i) {
            t4b_frame_t request;
            if(t4b_feed(&parser,bytes[i],&request)) reply(fd,&request);
        }
    }
    return NULL;
}
int main(void)
{
    fm_scan_init(&scan);
    fail_thread_create=true;
    assert(!fm_scan_start(&scan));
    assert(scan.failed && !scan.running && atomic_load(&scan.released));
    assert(!levels[BOARD_TUNER_POWER] && !levels[BOARD_TUNER_ENABLE]);
    fail_thread_create=false;
    int master,slave;
    assert(openpty(&master,&slave,peer_path,NULL,NULL)==0);
    levels[BOARD_AMP_FAULT]=1;
    fm_scan_init(&scan);
    resource_arbiter_t resources;
    resources_init(&resources);
    resource_grant_t grant=resources_request(&resources,SERVICE_SCAN,1,
                                               RESOURCE_TUNER,true);
    assert(grant.result==RESOURCE_GRANTED);
    pthread_t responder;
    assert(!pthread_create(&responder,NULL,peer,&master));
    assert(fm_scan_start(&scan));
    for(unsigned i=0;i<10000 && !atomic_load(&search_seen);++i) {
        const struct timespec pause={0,1000000}; nanosleep(&pause,NULL);
    }
    assert(atomic_load(&search_seen));
    fm_scan_cancel(&scan);
    for(unsigned i=0;i<5000 && scan.running;++i) {
        fm_scan_poll(&scan);
        const struct timespec pause={0,1000000}; nanosleep(&pause,NULL);
    }
    assert(!scan.running && atomic_load(&scan.done) &&
           atomic_load(&scan.released) && !scan.failed && !scan.complete);
    assert(atomic_load(&stop_count)==1 && !levels[BOARD_TUNER_POWER]);
    assert(resources_release_request(&resources,SERVICE_SCAN,grant.token));
    assert(resources_release_confirm(&resources,SERVICE_SCAN,grant.token));
    linux_audio_t adapter;
    player_t player;
    audio_port_t audio=linux_audio_port(&adapter);
    player_init(&player,audio);
    player_bind_resources(&player,&resources);
    linux_audio_set_dab_count(&adapter,1); /* Synthetic verified fixture only. */
    assert(player_request(&player,RADIO_FM,fm_request(94200,0),0));
    for(uint32_t now=0;now<12000 && player.status!=PLAYER_PLAYING;++now) {
        player_poll(&player,now);
        const struct timespec pause={0,1000000}; nanosleep(&pause,NULL);
    }
    assert(player.status==PLAYER_PLAYING && atomic_load(&tuned_frequency)==94200 &&
           player.lease_token && resources_valid(&resources,SERVICE_PLAYER,
                                                 player.request,player.lease_token));
    uint64_t fm_token=player.lease_token;
    assert(player_request(&player,RADIO_DAB,0,12000));
    for(uint32_t now=12000;now<26000 && player.status!=PLAYER_PLAYING;++now) {
        player_poll(&player,now);
        const struct timespec pause={0,1000000}; nanosleep(&pause,NULL);
    }
    assert(player.status==PLAYER_PLAYING && atomic_load(&dab_mode) &&
           player.lease_token!=fm_token &&
           resources_valid(&resources,SERVICE_PLAYER,player.request,player.lease_token));
    player_stop(&player,26000);
    for(uint32_t now=26000;now<32000 && player.status!=PLAYER_STOPPED;++now) {
        player_poll(&player,now);
        const struct timespec pause={0,1000000}; nanosleep(&pause,NULL);
    }
    assert(player.status==PLAYER_STOPPED && !levels[BOARD_TUNER_POWER] &&
           !player.lease_token && resources.slots[SERVICE_PLAYER].state==LEASE_FREE);
    atomic_store(&peer_done,true);
    assert(!pthread_join(responder,NULL));
    close(slave);
    close(master);
    puts("PASS real scanner/player/UART PTY: delayed ACK, FM/DAB switch, Stop, release");
}
