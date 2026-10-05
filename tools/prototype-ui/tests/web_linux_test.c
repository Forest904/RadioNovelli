#define _POSIX_C_SOURCE 200809L
#include "platform/web_linux.h"
#include "platform/web_pcm.h"
#include "platform/board_port.h"
#include "services/web_decode.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
static unsigned levels[BOARD_CONTROL_COUNT]={0,1,0,0,0,0,0,1};
static bool opened,fail_write,fail_cleanup;
static unsigned writes,unmutes;
static uint32_t clock_ms(void)
{ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return (uint32_t)((uint64_t)t.tv_sec*1000+t.tv_nsec/1000000); }
bool board_request(board_control_t pin,unsigned value)
{
    if(pin==BOARD_AMP_UNMUTE && value) { assert(opened && levels[BOARD_AMP_POWER] && !levels[BOARD_AMP_FAULT]); ++unmutes; }
    if(fail_cleanup && writes && pin==BOARD_AMP_POWER && !value) return false;
    levels[pin]=value; return true;
}
bool board_read(board_control_t pin,unsigned *value) { *value=levels[pin]; return true; }
bool web_pcm_open(unsigned rate) { assert(rate==48000); assert(!levels[BOARD_AMP_POWER]); opened=true; return true; }
bool web_pcm_route(void) { assert(opened); return true; }
bool web_pcm_volume(unsigned v,bool muted) { (void)muted; assert(v<=100); return true; }
int web_pcm_write(const int16_t *p,unsigned frames)
{
    (void)p; assert(opened); assert(levels[BOARD_AMP_UNMUTE]);
    if(fail_write) return -1;
    static uint32_t last;
    if(clock_ms()-last<23) return 0;
    last=clock_ms(); ++writes; return (int)frames;
}
bool web_pcm_reset(void) { assert(!levels[BOARD_AMP_UNMUTE]); return true; }
bool web_pcm_close(void) { assert(!levels[BOARD_AMP_UNMUTE]); opened=false; return true; }
int main(int argc,char **argv)
{
    if(argc==3 && !strcmp(argv[1],"--web-decode")) return web_decode(argv[2]);
    assert(argc==3);
    const char *mode=argv[2];
    fail_write=!strcmp(mode,"pcm-error"); fail_cleanup=!strcmp(mode,"cleanup-error");
    web_linux_t w; web_linux_init(&w);
    assert(web_linux_start(&w,argv[1]));
    uint32_t start=clock_ms(),cancel_at=0;
    bool cancelled=false,heard=false,buffered=false;
    while(w.running && clock_ms()-start<16000) {
        int phase=atomic_load(&w.phase);
        if(phase==WEB_LISTENING) heard=true;
        if(phase==WEB_BUFFERING) buffered=true;
        bool stop=(!strcmp(mode,"stop-connect") && clock_ms()-start>100) ||
            (!strcmp(mode,"stop-buffer") && phase==WEB_BUFFERING) ||
            ((!strcmp(mode,"stop-play") || fail_cleanup) && phase==WEB_LISTENING);
        if(stop && !cancelled) { cancel_at=clock_ms(); cancelled=true; web_linux_stop(&w); }
        (void)web_linux_poll(&w);
        const struct timespec t={0,1000000}; nanosleep(&t,NULL);
    }
    assert(!w.running); assert(!opened);
    if(cancelled) { printf("WEB_STOP elapsed_ms=%u\n",clock_ms()-cancel_at); assert(clock_ms()-cancel_at<3500); }
    if(fail_cleanup) assert(!w.safe); else assert(w.safe && !levels[BOARD_AMP_POWER]);
    assert(!levels[BOARD_AMP_UNMUTE] && levels[BOARD_AMP_FAULT]);
    if(!strcmp(mode,"stop-connect") || !strcmp(mode,"stop-buffer")) assert(!unmutes && !writes);
    if(!strcmp(mode,"stop-buffer")) assert(buffered);
    if(!strcmp(mode,"stop-play")) assert(heard && writes);
    if(!strcmp(mode,"network-loss")) assert(heard && buffered && w.failed);
    if(!cancelled) assert(w.failed);
    puts("WEB_WORKER_TEST_OK"); return 0;
}
