/* Real survey worker, virtual clock/UART; no hardware or storage access. */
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
static unsigned levels[BOARD_CONTROL_COUNT],total,info_reads,scan_commands,plays,stops,status_reads;
static bool reorder,short_info,nak_name,cancel_scan,duplicate,changed_total;
static bool stuck_search,missing_search,query_timeout;
static unsigned ready_naks,sorting_queries;
static bool same_name;
static fm_scan_t *active;
bool board_read(board_control_t p,unsigned *v) { *v=levels[p]; return true; }
bool board_request(board_control_t p,unsigned v) { levels[p]=v; return true; }
bool t4b_uart_open(t4b_uart_t *u,const char *p) { (void)p; u->fd=1; return true; }
void t4b_uart_close(t4b_uart_t *u) { u->fd=-1; }
void t4b_uart_cancel(t4b_uart_t *u) { u->transaction.status=T4B_IDLE; }
bool t4b_uart_begin(t4b_uart_t *u,const t4b_frame_t *r,uint8_t type,uint8_t msg,
                    size_t min,size_t max,uint32_t now,uint32_t timeout)
{
    (void)now; (void)timeout;
    t4b_frame_t *out=&u->transaction.reply;
    *out=(t4b_frame_t){.type=type,.message=msg,.length=min};
    u->transaction.status=T4B_DONE;
    /* ClearDB is SYSTEM_Reset payload 01/02, not STREAM_StopSearch 01/05. */
    if(r->type==0 && r->message==1) assert(r->length==1 && r->payload[0]==0);
    if(r->type==0 && r->message==2) { out->payload[2]=8; out->payload[3]=10; }
    if(r->type==0 && r->message==0 && ready_naks) { --ready_naks; u->transaction.status=T4B_NAK; }
    if(r->type!=1) return true;
    assert(r->message!=0x05); /* No separate StopSearch in this worker. */
    if(r->message==0) ++plays;
    if(r->message==2) ++stops;
    if(r->message==4) { assert(active->mode==2 && r->length==2 && r->payload[1]==40); ++scan_commands; }
    if(r->message==0x10) {
        ++status_reads;
        out->payload[0]=scan_commands && status_reads==1?1:3;
        if(stuck_search) out->payload[0]=1;
        if(missing_search) out->payload[0]=3;
        if(query_timeout) u->transaction.status=T4B_TIMEOUT;
        if(sorting_queries) { --sorting_queries; out->payload[0]=4; }
        if(cancel_scan) atomic_store(&active->cancel,true);
    }
    if(r->message==0x13) out->payload[3]=(uint8_t)(total+(changed_total && info_reads>=total));
    if(r->message==0x49) {
        assert(r->length==4 && min==8 && max==8);
        unsigned index=duplicate?0:r->payload[3];
        if(reorder && info_reads>=total) index=1-index;
        ++info_reads;
        out->payload[1]=1; out->payload[4]=0x52; out->payload[5]=(uint8_t)(index+1);
        out->payload[6]=0x51; out->payload[7]=0x11;
        if(short_info) { out->length=7; u->transaction.status=T4B_NAK; }
    }
    if(r->message==0x2d || r->message==0x41) {
        assert(r->length==5 && r->payload[4]==0);
        out->length=6; out->payload[1]=r->message==0x2d?'R':'M';
        out->payload[3]=(uint8_t)('1'+(same_name?0:r->payload[3]));
        if(nak_name) u->transaction.status=T4B_NAK;
    }
    return true;
}
void t4b_uart_poll(t4b_uart_t *u,uint32_t now) { (void)u; (void)now; }
static void scenario(unsigned mode,bool complete)
{
    static fm_scan_t s;
    fm_scan_init(&s); s.mode=mode; active=&s;
    memset(levels,0,sizeof(levels)); levels[BOARD_AMP_FAULT]=1;
    info_reads=scan_commands=plays=stops=status_reads=0;
    (void)run(&s);
    assert(s.done && s.released && !levels[BOARD_TUNER_POWER] && !levels[BOARD_AMP_POWER]);
    assert(!plays && stops==1 && scan_commands==(mode==2));
    assert((bool)s.complete==complete);
    if(complete) assert(!s.failed && s.count==total && info_reads==2*total);
    else assert(s.failed || s.cancel);
}
int main(void)
{
    total=0; scenario(1,true);
    scenario(2,true);
    stuck_search=true; scenario(2,false); stuck_search=false;
    missing_search=true; scenario(2,false); missing_search=false;
    query_timeout=true; scenario(2,false); query_timeout=false;
    total=2; scenario(1,true); scenario(2,true);
    same_name=true; scenario(1,true); same_name=false;
    ready_naks=2; scenario(1,true); assert(!ready_naks);
    sorting_queries=3; scenario(1,true); assert(!sorting_queries);
    reorder=true; scenario(1,false); reorder=false;
    duplicate=true; scenario(1,false); duplicate=false;
    short_info=true; scenario(1,false); short_info=false;
    nak_name=true; scenario(1,false); nak_name=false;
    changed_total=true; scenario(1,false); changed_total=false;
    cancel_scan=true; scenario(2,false); cancel_scan=false;
    total=65; scenario(1,false);
    puts("PASS DAB enumeration: empty, stable, explicit RF, reorder, duplicate, short, NAK, changed total, cancel, capacity; no Play/ClearDB");
    return 0;
}
