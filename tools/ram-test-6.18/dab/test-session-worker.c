/* A standalone real scanner process for the concurrent-owners PTY test. */
#define _GNU_SOURCE
#include "src/platform/tuner/fm_scan.h"
#include "src/platform/linux/board_port.h"
#include "src/platform/tuner/t4b_uart.h"
#include <assert.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static unsigned levels[BOARD_CONTROL_COUNT],writes;
static volatile sig_atomic_t cancelled;
static void cancel_signal(int sig) { (void)sig; cancelled=1; }
bool board_read(board_control_t p,unsigned *v) { *v=levels[p]; return true; }
bool board_request(board_control_t p,unsigned v) { levels[p]=v; ++writes; return true; }
bool __real_t4b_uart_open(t4b_uart_t *,const char *);
bool __wrap_t4b_uart_open(t4b_uart_t *u,const char *p)
{
    assert(!strcmp(p,"/dev/ttymxc4"));
    const char *pty=getenv("DAB_SESSION_PTY"); assert(pty && !strncmp(pty,"/dev/pts/",9));
    bool okay=__real_t4b_uart_open(u,pty);
    fprintf(stderr,"SESSION_OPEN okay=%u\n",okay);
    return okay;
}
int main(void)
{
    alarm(20); signal(SIGUSR1,cancel_signal);
    levels[BOARD_AMP_FAULT]=1;
    fm_scan_t scan; fm_scan_init(&scan); scan.mode=2;
    assert(fm_scan_start(&scan));
    while(scan.running) {
        if(cancelled) fm_scan_cancel(&scan);
        fm_scan_poll(&scan); usleep(1000);
    }
    assert(scan.done && scan.released);
    printf("SESSION_RESULT complete=%u failed=%u count=%u cancelled=%u writes=%u\n",
           (unsigned)scan.complete,(unsigned)scan.failed,(unsigned)scan.count,
           (unsigned)scan.cancel,writes);
}
