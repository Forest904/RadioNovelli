/* Run the real scanner with a virtual clock and UART. Repeated UI cancel
 * during cleanup must not cancel Stop; a genuine Stop NAK must still fail. */
#define _GNU_SOURCE
#include <time.h>
static unsigned virtual_ms;
static int fake_clock(clockid_t id,struct timespec *t)
{ (void)id; t->tv_sec=virtual_ms/1000; t->tv_nsec=(virtual_ms%1000)*1000000; return 0; }
static int fake_sleep(const struct timespec *t,struct timespec *left)
{ (void)t; (void)left; virtual_ms+=10; return 0; }
#define clock_gettime fake_clock
#define nanosleep fake_sleep
#include "src/platform/tuner/fm_scan.c"
#include <assert.h>
static fm_scan_t *active;
static unsigned levels[BOARD_CONTROL_COUNT], stop_polls;
static bool stopping,stop_nak,searching,io_failure;
static unsigned search_polls;
static int survey=-1;
bool board_read(board_control_t p,unsigned *v) { *v=levels[p]; return true; }
bool board_request(board_control_t p,unsigned v) { levels[p]=v; return true; }
bool t4b_uart_open(t4b_uart_t *u,const char *p) { (void)p; u->fd=1; return true; }
void t4b_uart_close(t4b_uart_t *u) { u->fd=-1; }
void t4b_uart_cancel(t4b_uart_t *u) {
    if(u->transaction.status==T4B_WAITING && u->sent) u->failed=true;
    u->transaction.status=T4B_IDLE;
}
bool t4b_uart_begin(t4b_uart_t *u,const t4b_frame_t *r,uint8_t type,uint8_t msg,
                    size_t min,size_t max,uint32_t now,uint32_t timeout)
{
    (void)min; (void)now; (void)timeout;
    if(u->failed) return false;
    u->sent=0;
    u->transaction.status=T4B_WAITING;
    u->transaction.reply=(t4b_frame_t){.type=type,.message=msg,.length=max};
    stopping=r->type==1 && r->message==2;
    searching=r->type==1 && r->message==3;
    return true;
}
void t4b_uart_poll(t4b_uart_t *u,uint32_t now)
{
    (void)now;
    if(u->failed) return;
    u->sent=7;
    if(searching) {
        ++search_polls;
        if(survey>=0) {
            if(survey==3 && search_polls==2) atomic_store(&active->cancel,true);
        } else {
        if(io_failure) { u->failed=true; return; }
        atomic_store(&active->cancel,true);
        if(search_polls<3) return; /* ACK arrives after cancellation. */
        }
    }
    if(stopping) {
        atomic_store(&active->cancel,true); /* Camera UI repeats cancellation. */
        if(++stop_polls<3) return;
        u->transaction.status=stop_nak?T4B_NAK:T4B_DONE;
    } else u->transaction.status=survey==4 &&
        (u->transaction.reply.message==0x68 || u->transaction.reply.message==0x2d)?
        T4B_NAK:T4B_DONE;
    if(u->transaction.reply.type==0 && u->transaction.reply.message==2) {
        u->transaction.reply.payload[2]=8; u->transaction.reply.payload[3]=10;
    }
    if(survey>=0 && u->transaction.reply.message==0x11)
        u->transaction.reply.payload[0]=survey==2 && search_polls==2?0:1;
    if(survey>=0 && u->transaction.reply.message==0x12) {
        unsigned khz=survey==1?FM_MIN_KHZ:search_polls==1?87900:search_polls==2?98700:FM_MIN_KHZ;
        for(unsigned i=0;i<4;++i) u->transaction.reply.payload[i]=(uint8_t)(khz>>(24-i*8));
    }
    if(survey>=0 && u->transaction.reply.message==0x68) {
        u->transaction.reply.length=2;
        u->transaction.reply.payload[0]=0x52;
        u->transaction.reply.payload[1]=0x01;
    }
    if(survey>=0 && u->transaction.reply.message==0x2d) {
        u->transaction.reply.length=6;
        const uint8_t name[]={0,'R',0,'1',0,0};
        memcpy(u->transaction.reply.payload,name,sizeof(name));
    }
}
int main(int argc,char **argv)
{
    (void)argv;
    for(unsigned failure=argc>1?2u:0u;failure<3;++failure) {
        fm_scan_t s; fm_scan_init(&s); active=&s;
        levels[BOARD_AMP_FAULT]=1; stop_polls=search_polls=0;
        stop_nak=failure==1; io_failure=failure==2;
        run(&s);
        assert(s.done && s.released && !s.complete && s.failed==(failure!=0));
        assert(stop_polls==(io_failure?0u:3u) && !levels[BOARD_TUNER_POWER]);
        assert(search_polls==(io_failure?1u:3u));
    }
    for(survey=0;survey<5;++survey) {
        fm_scan_t s; fm_scan_init(&s); active=&s;
        levels[BOARD_AMP_FAULT]=1; stop_polls=search_polls=0;
        stop_nak=io_failure=false;
        run(&s);
        assert(s.done && s.released && !levels[BOARD_TUNER_POWER]);
        assert(s.complete==(survey<2 || survey==4) && s.failed==(survey==2));
        assert(s.count==(survey==0 || survey==4?2u:survey==1?0u:1u));
        if(s.count) {
            assert(s.frequencies[0]==87900);
            if(survey==4) assert(!s.names[0][0] && !s.pi[0]);
            else assert(!strcmp(s.names[0],"R1") && s.pi[0]==0x5201);
        }
    }
    puts("PASS delayed ACK after cancel, repeated cancel during Stop, Stop NAK and UART I/O failure");
    puts("PASS complete/empty/partial-error/partial-cancel catalogs remain distinct");
}
