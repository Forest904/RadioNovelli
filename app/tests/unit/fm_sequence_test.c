#include "src/services/radio/fm_sequence.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if(!(x)) { fprintf(stderr,"sequence failure line %d\n",__LINE__); exit(1); } } while(0)
typedef struct {
    unsigned calls[FM_STOP_TUNER+1],cancels;
    uint32_t times[FM_STOP_TUNER+1];
    int fail,hang;
} fake_t;
static fm_operation_result_t operation(void *context,fm_operation_t op,bool first,uint32_t now)
{
    fake_t *f=context;
    if(first) { ++f->calls[op]; f->times[op]=now; }
    if(f->fail==(int)op) { f->fail=-1; return FM_OP_FAILED; }
    return f->hang==(int)op?FM_OP_PENDING:FM_OP_DONE;
}
static void cancel(void *context) { ++((fake_t *)context)->cancels; }
static void init(fm_sequence_t *s,fake_t *f)
{
    memset(f,0,sizeof(*f)); f->fail=f->hang=-1;
    fm_sequence_init(s,(fm_sequence_port_t){f,operation,cancel});
    CHECK(fm_sequence_start(s));
}
static void run(fm_sequence_t *s,uint32_t *now,unsigned limit)
{
    for(unsigned i=0;i<limit && (s->status==FM_SEQUENCE_STARTING || s->status==FM_SEQUENCE_STOPPING);++i)
        fm_sequence_poll(s,(*now)++);
}
int main(void)
{
    fm_sequence_t s; fake_t f; uint32_t now=UINT32_MAX-4000;
    init(&s,&f); run(&s,&now,20000);
    CHECK(s.status==FM_SEQUENCE_PLAYING);
    CHECK(f.times[FM_RESET_HIGH]-f.times[FM_RESET_LOW]>=100);
    CHECK(f.times[FM_POWER_ON]-f.times[FM_RESET_HIGH]>=100);
    CHECK(f.times[FM_SYSTEM_RESET]-f.times[FM_POWER_ON]>=5000);
    CHECK(f.times[FM_READY]-f.times[FM_SYSTEM_RESET]>=1000);
    CHECK(f.times[FM_AMP_FAULT_RELEASE]-f.times[FM_AMP_POWER]>=2000);
    CHECK(f.times[FM_UNMUTE]-f.times[FM_AMP_FAULT_RELEASE]>=1000);
    fm_sequence_stop(&s); run(&s,&now,5000); CHECK(s.status==FM_SEQUENCE_STOPPED);
    for(int failed=FM_SAFE_AUDIO;failed<=FM_UNMUTE;++failed) {
        init(&s,&f); f.fail=failed; now=0; run(&s,&now,30000);
        CHECK(s.status==FM_SEQUENCE_ERROR);
        CHECK(f.calls[FM_STOP_TUNER]==1 && f.calls[FM_TUNER_OFF]>=1);
        if(failed<FM_UNMUTE) CHECK(!f.calls[FM_UNMUTE]);
    }
    /* Stop at every millisecond around all startup delays. */
    for(unsigned stop=0;stop<9400;stop+=97) {
        init(&s,&f); now=0; run(&s,&now,stop);
        unsigned unmute=f.calls[FM_UNMUTE];
        fm_sequence_stop(&s); run(&s,&now,5000);
        CHECK(s.status==FM_SEQUENCE_STOPPED && f.calls[FM_UNMUTE]==unmute);
    }
    init(&s,&f); f.hang=FM_READY; now=0; run(&s,&now,30000);
    CHECK(s.status==FM_SEQUENCE_ERROR && !f.calls[FM_UNMUTE]);
    init(&s,&f); f.hang=FM_CHECK_SEARCH; now=UINT32_MAX-10000; run(&s,&now,70000);
    CHECK(s.status==FM_SEQUENCE_ERROR && !f.calls[FM_UNMUTE] && f.calls[FM_STOP_TUNER]==1);
    init(&s,&f); fm_sequence_stop(&s); f.fail=FM_SAFE_AUDIO; now=0;
    run(&s,&now,5000);
    CHECK(s.status==FM_SEQUENCE_FAULT && f.calls[FM_STOP_TUNER]==1 && f.calls[FM_TUNER_OFF]==1);
    CHECK(!fm_sequence_start(&s));
    puts("PASS FM sequence: real delays, wrap, each startup failure, cancellation and cleanup fault");
    return 0;
}
