/* Run the real scanner with a virtual clock and UART. Repeated UI cancel
 * during cleanup must not cancel Stop; a genuine Stop NAK must still fail. */
#define _POSIX_C_SOURCE 200809L
#include <time.h>
static unsigned virtual_ms;
static int fake_clock(clockid_t id,struct timespec *t)
{ (void)id; t->tv_sec=virtual_ms/1000; t->tv_nsec=(virtual_ms%1000)*1000000; return 0; }
static int fake_sleep(const struct timespec *t,struct timespec *left)
{ (void)t; (void)left; virtual_ms+=10; return 0; }
#define clock_gettime fake_clock
#define nanosleep fake_sleep
#include "platform/fm_scan.c"
#include <assert.h>
static fm_scan_t *active;
static unsigned levels[BOARD_CONTROL_COUNT], stop_polls;
static bool stopping,stop_nak;
bool board_read(board_control_t p,unsigned *v) { *v=levels[p]; return true; }
bool board_request(board_control_t p,unsigned v) { levels[p]=v; return true; }
bool t4b_uart_open(t4b_uart_t *u,const char *p) { (void)p; u->fd=1; return true; }
void t4b_uart_close(t4b_uart_t *u) { u->fd=-1; }
void t4b_uart_cancel(t4b_uart_t *u) { u->transaction.status=T4B_IDLE; }
bool t4b_uart_begin(t4b_uart_t *u,const t4b_frame_t *r,uint8_t type,uint8_t msg,
                    size_t min,size_t max,uint32_t now,uint32_t timeout)
{
    (void)min; (void)now; (void)timeout;
    u->transaction.status=T4B_WAITING;
    u->transaction.reply=(t4b_frame_t){.type=type,.message=msg,.length=max};
    stopping=r->type==1 && r->message==2;
    if(r->type==1 && r->message==3) atomic_store(&active->cancel,true);
    return true;
}
void t4b_uart_poll(t4b_uart_t *u,uint32_t now)
{
    (void)now;
    if(stopping) {
        atomic_store(&active->cancel,true); /* Camera UI repeats cancellation. */
        if(++stop_polls<3) return;
        u->transaction.status=stop_nak?T4B_NAK:T4B_DONE;
    } else u->transaction.status=T4B_DONE;
    if(u->transaction.reply.type==0 && u->transaction.reply.message==2) {
        u->transaction.reply.payload[2]=8; u->transaction.reply.payload[3]=10;
    }
}
int main(void)
{
    for(unsigned failure=0;failure<2;++failure) {
        fm_scan_t s; fm_scan_init(&s); active=&s;
        levels[BOARD_AMP_FAULT]=1; stop_polls=0; stop_nak=failure;
        run(&s);
        assert(s.done && s.released && !s.complete && s.failed==(bool)failure);
        assert(stop_polls==3 && !levels[BOARD_TUNER_POWER]);
    }
    puts("PASS repeated cancellation preserves Stop ACK; Stop NAK remains failure");
}
