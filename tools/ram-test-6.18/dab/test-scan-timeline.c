/* PTY-only driver: real scanner/transport/clock, no RF or board access.
 * The independent Python peer owns the wire codec and device timeline. */
#define _GNU_SOURCE
#include "src/platform/tuner/fm_scan.h"
#include "src/platform/linux/board_port.h"
#include "src/platform/tuner/t4b_uart.h"
#include "src/core/resources/resources.h"
#include <assert.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static unsigned levels[BOARD_CONTROL_COUNT];
static volatile sig_atomic_t cancel_requested;
static void cancel_signal(int sig) { (void)sig; cancel_requested=1; }
bool board_read(board_control_t p,unsigned *v)
{ assert(p<BOARD_CONTROL_COUNT); *v=levels[p]; return true; }
bool board_request(board_control_t p,unsigned v)
{ assert(p<BOARD_CONTROL_COUNT && v<=1); levels[p]=v; return true; }
bool __real_t4b_uart_open(t4b_uart_t *,const char *);
bool __wrap_t4b_uart_open(t4b_uart_t *u,const char *p)
{
    const char *path=getenv("DAB_TIMELINE_PTY");
    assert(path && !strncmp(path,"/dev/pts/",9));
    assert(!strcmp(p,"/dev/ttymxc4"));
    return __real_t4b_uart_open(u,path);
}
bool __real_t4b_uart_begin(t4b_uart_t *,const t4b_frame_t *,uint8_t,uint8_t,
                          size_t,size_t,uint32_t,uint32_t);
bool __wrap_t4b_uart_begin(t4b_uart_t *u,const t4b_frame_t *q,uint8_t type,
                           uint8_t message,size_t min,size_t max,uint32_t now,uint32_t timeout)
{
    /* Experimental control ONLY, never a proposed product patch.
     * An old response injected after TX can survive even an idle flush
     * before EVERY request. Do not cancel a pending transaction. */
    if(getenv("DAB_TIMELINE_IDLE_FLUSH")) {
        assert(u->transaction.status!=T4B_WAITING);
        t4b_uart_cancel(u);
    }
    return __real_t4b_uart_begin(u,q,type,message,min,max,now,timeout);
}
int main(void)
{
    alarm(25);
    struct sigaction action={.sa_handler=cancel_signal};
    sigemptyset(&action.sa_mask); assert(!sigaction(SIGUSR1,&action,NULL));
    levels[BOARD_AMP_FAULT]=1;
    resource_arbiter_t arbiter; resources_init(&arbiter);
    resource_grant_t grant=resources_request(&arbiter,SERVICE_SCAN,1,RESOURCE_TUNER,true);
    assert(grant.result==RESOURCE_GRANTED);
    fm_scan_t scan; fm_scan_init(&scan); scan.mode=2;
    assert(fm_scan_start(&scan));
    while(scan.running) {
        if(cancel_requested) fm_scan_cancel(&scan);
        fm_scan_poll(&scan); usleep(1000);
    }
    assert(scan.done && scan.released);
    assert(!levels[BOARD_TUNER_POWER] && !levels[BOARD_TUNER_ENABLE] && levels[BOARD_TUNER_RESET]);
    assert(resources_release_request(&arbiter,SERVICE_SCAN,grant.token));
    assert(resources_release_confirm(&arbiter,SERVICE_SCAN,grant.token));
    printf("RESULT complete=%u failed=%u count=%u cancelled=%u released=%u\n",
           (unsigned)scan.complete,(unsigned)scan.failed,(unsigned)scan.count,
           (unsigned)scan.cancel,(unsigned)scan.released);
    return 0;
}
