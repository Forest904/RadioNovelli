/* Synthetic fault injection, not a model of RF or MCU initialization.
 * Real worker, wall clock and UART on PTY. Only path/GPIO are replaced.
 * Every successful peer returns the SAME positive database regardless of
 * startup injection: an obsolete ACK must not manufacture a zero result. */
#define _GNU_SOURCE
#include "src/platform/tuner/fm_scan.h"
#include "src/platform/linux/board_port.h"
#include "src/platform/tuner/t4b_uart.h"
#include "src/core/resources/resources.h"
#include <assert.h>
#include <errno.h>
#include <poll.h>
#include <pty.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static char path[128];
static int master;
static unsigned levels[BOARD_CONTROL_COUNT],states,resets,ready_queries,searches,stops;
static const char *scenario;
static fm_scan_t scan;
static atomic_bool finished;
static uint64_t reset_time,ready_time;
static uint64_t now_ms(void) {
    struct timespec t; assert(!clock_gettime(CLOCK_MONOTONIC,&t));
    return (uint64_t)t.tv_sec*1000+t.tv_nsec/1000000;
}
static bool is(const char *name) { return !strcmp(scenario,name); }
static void send_frame(t4b_frame_t r) {
    uint8_t b[T4B_FRAME_MAX]; size_t n=t4b_encode(b,sizeof(b),&r);
    assert(n);
    if(is("fragment")) {
        for(size_t i=0;i<n;i++) { assert(write(master,b+i,1)==1); usleep(1000); }
    } else assert(write(master,b,n)==(ssize_t)n);
}
bool __real_t4b_uart_open(t4b_uart_t *,const char *);
#ifdef DAB_TRACE_TEST
bool dab_trace_uart_open(t4b_uart_t *,const char *);
#define OPEN_UART dab_trace_uart_open
#else
#define OPEN_UART __real_t4b_uart_open
#endif
bool __wrap_t4b_uart_open(t4b_uart_t *u,const char *p) {
    assert(!strcmp(p,"/dev/ttymxc4"));
    bool okay=OPEN_UART(u,path);
    assert(okay);
    if(is("stale") || is("stale-no-ready") || is("coalesced")) {
        send_frame((t4b_frame_t){.type=0,.message=1,.serial=0});
        if(is("coalesced")) {
            send_frame((t4b_frame_t){.type=0,.message=1,.serial=1});
            send_frame((t4b_frame_t){.type=0,.message=2,.serial=2,
                .length=4,.payload={0,0,8,10}});
        }
        usleep(20000);
    }
    return okay;
}
bool board_read(board_control_t p,unsigned *v) { *v=levels[p]; return true; }
bool board_request(board_control_t p,unsigned v) {
    levels[p]=v; /* POWER is an input request, never a simulated rail. */
    if(is("cancel-gpio") && p==BOARD_TUNER_POWER && v==1) fm_scan_cancel(&scan);
    return true;
}
static void respond(t4b_frame_t q) {
    t4b_frame_t r={.type=0,.message=1,.serial=q.serial};
    if(q.type==0 && q.message==1) {
        assert(q.length==1 && q.payload[0]==0); /* Never Reset with ClearDB. */
        resets++; reset_time=now_ms();
        if(is("stale-ready")) {
            send_frame(r); usleep(500000);
            /* Old serial-1 ACK arrives during mandatory Reset wait. */
            send_frame((t4b_frame_t){.type=0,.message=1,.serial=1}); return;
        }
        if(is("stale") || is("stale-no-ready") || is("coalesced")) return;
        if(is("cancel-reset")) { fm_scan_cancel(&scan); usleep(30000); }
    } else if(q.type==0 && q.message==0) {
        ready_queries++; ready_time=now_ms();
        assert(ready_time-reset_time>=990);
        if(is("stale-no-ready") || is("coalesced") || is("stale-ready")) return;
        if(is("nak") && ready_queries==1) {
            r.message=2; r.length=1; r.payload[0]=0xf8;
        }
        if(is("late-reset")) {
            /* A late serial-0 ACK cannot satisfy serial-1 Ready. */
            send_frame((t4b_frame_t){.type=0,.message=1,.serial=0});
            usleep(20000);
        }
        if(is("cancel-ready")) fm_scan_cancel(&scan);
    } else if(q.type==0 && q.message==2) {
        r.message=2; r.length=4; r.payload[2]=8; r.payload[3]=10;
        if(is("bad-version")) r.payload[3]=9;
        if(is("cancel-version")) fm_scan_cancel(&scan);
    } else if(q.type==1) {
        assert(q.message!=5 && q.message!=0); /* no separate StopSearch or Play */
        if(q.message==2) stops++;
        else if(q.message==4) {
            searches++; assert(q.length==2 && q.payload[0]==0 && q.payload[1]==40);
            if(is("cancel-search")) { fm_scan_cancel(&scan); usleep(30000); }
        } else if(q.message==0x10) {
            r.type=1; r.message=q.message; r.length=1; r.payload[0]=states++?3:1;
            if(is("timeout-state")) return;
            if(is("cancel-state")) fm_scan_cancel(&scan);
        } else if(q.message==0x14) {
            r.type=1; r.message=q.message; r.length=1; r.payload[0]=1;
        } else if(q.message==0x13) {
            r.type=1; r.message=q.message; r.length=4; r.payload[3]=1;
            if(is("cancel-total")) fm_scan_cancel(&scan);
        } else if(q.message==0x49) {
            r.type=1; r.message=q.message; r.length=8;
            r.payload[1]=1; r.payload[4]=0x52; r.payload[5]=1;
            r.payload[6]=0x51; r.payload[7]=0x11;
        } else if(q.message==0x2d || q.message==0x41) {
            r.type=1; r.message=q.message; r.length=4; r.payload[1]='R';
        } else assert(q.message==0x22);
    } else assert(0);
    send_frame(r);
}
static void *peer(void *unused) {
    (void)unused; t4b_parser_t parser={0};
    while(!atomic_load(&finished)) {
        struct pollfd p={.fd=master,.events=POLLIN};
        if(poll(&p,1,20)<=0) continue;
        uint8_t b[256]; ssize_t n=read(master,b,sizeof(b));
        if(n<0 && errno==EINTR) continue;
        assert(n>0);
        for(ssize_t i=0;i<n;i++) { t4b_frame_t q;
            if(t4b_feed(&parser,b[i],&q)) respond(q);
        }
    }
    return NULL;
}
int main(int argc,char **argv) {
    assert(argc==2); scenario=argv[1]; alarm(20);
    int slave; assert(!openpty(&master,&slave,path,NULL,NULL));
    levels[BOARD_AMP_FAULT]=1;
    fm_scan_init(&scan); scan.mode=2;
    resource_arbiter_t arbiter; resources_init(&arbiter);
    resource_grant_t grant=resources_request(&arbiter,SERVICE_SCAN,1,RESOURCE_TUNER,true);
    assert(grant.result==RESOURCE_GRANTED);
    pthread_t thread; assert(!pthread_create(&thread,NULL,peer,NULL));
    uint64_t began=now_ms(); assert(fm_scan_start(&scan));
    while(scan.running) { fm_scan_poll(&scan); usleep(1000); }
    atomic_store(&finished,true); assert(!pthread_join(thread,NULL));
    bool cancelled=!strncmp(scenario,"cancel-",7);
    bool timedout=is("stale-no-ready") || is("coalesced") || is("timeout-state");
    bool success=!cancelled && !timedout && !is("bad-version");
    assert(scan.done && scan.released && scan.complete==success);
    assert(scan.count==(success?1u:0u));
    assert(scan.failed==(timedout || is("bad-version")));
    assert(stops==(timedout?0u:1u));
    assert(!levels[BOARD_TUNER_POWER] && !levels[BOARD_TUNER_ENABLE] && levels[BOARD_TUNER_RESET]);
    assert(resources_release_request(&arbiter,SERVICE_SCAN,grant.token));
    assert(resources_release_confirm(&arbiter,SERVICE_SCAN,grant.token));
    if(is("stale-no-ready") || is("coalesced") || is("bad-version")) assert(!searches);
    if(success) assert(searches==1 && resets==1 && states>=4);
    printf("PASS case=%s complete=%u count=%u reset=%u ready=%u search=%u stop=%u elapsed_ms=%llu synthetic_only=1\n",
        scenario,(unsigned)scan.complete,(unsigned)scan.count,resets,ready_queries,searches,stops,
        (unsigned long long)(now_ms()-began));
    close(slave); close(master);
}
