#include "src/platform/workers/shutdown_runner.h"
#include <stddef.h>

/* Storage and display must not outlive an active user of their buffers or
 * volume. Other independent cleanup proceeds after a failed phase. */
static unsigned dependencies(shutdown_phase_t phase)
{
    switch(phase) {
    case SHUTDOWN_AUDIO: return 1u<<SHUTDOWN_SERVICES;
    case SHUTDOWN_NETWORK: return (1u<<SHUTDOWN_SERVICES)|(1u<<SHUTDOWN_AUDIO);
    case SHUTDOWN_CAMERA: return 0; /* Linux starts the service Stop preamble first. */
    case SHUTDOWN_STORAGE: return (1u<<SHUTDOWN_SERVICES)|(1u<<SHUTDOWN_AUDIO)|
        (1u<<SHUTDOWN_NETWORK)|(1u<<SHUTDOWN_CAMERA);
    case SHUTDOWN_DISPLAY: return (1u<<SHUTDOWN_SERVICES)|(1u<<SHUTDOWN_AUDIO)|
        (1u<<SHUTDOWN_NETWORK)|(1u<<SHUTDOWN_CAMERA)|(1u<<SHUTDOWN_STORAGE);
    default: return 0;
    }
}

void shutdown_runner_begin(shutdown_runner_t *runner,uint64_t now_ms,
                           const uint32_t budget_ms[SHUTDOWN_PHASE_COUNT])
{
    if(!runner || runner->ran || (!runner->poll && !runner->action)) return;
    (void)now_ms; /* Each phase's budget begins when it first becomes runnable. */
    runner->ran=true;
    for(unsigned phase=0;phase<SHUTDOWN_PHASE_COUNT;++phase) {
        runner->result[phase]=SHUTDOWN_WAITING;
        runner->budget_ms[phase]=budget_ms?budget_ms[phase]:0;
        runner->deadline_ms[phase]=0;
        runner->started_at_ms[phase]=runner->finished_at_ms[phase]=0;
    }
}

bool shutdown_runner_poll(shutdown_runner_t *runner,uint64_t now_ms)
{
    if(!runner || !runner->ran) return false;
    for(unsigned phase=0;phase<SHUTDOWN_PHASE_COUNT;++phase) {
        if(runner->result[phase]!=SHUTDOWN_WAITING) continue;
        unsigned deps=dependencies((shutdown_phase_t)phase);
        bool pending=false,unsafe=false;
        for(unsigned p=0;p<SHUTDOWN_PHASE_COUNT;++p)
            if(deps&(1u<<p)) {
                if(runner->result[p]==SHUTDOWN_WAITING) pending=true;
                if(runner->result[p]==SHUTDOWN_UNCERTAIN) unsafe=true;
            }
        if(pending) continue;
        if(unsafe) {
            runner->result[phase]=SHUTDOWN_UNCERTAIN;
            runner->finished_at_ms[phase]=now_ms;
            (void)life_start(&runner->operation[phase],phase+1,1,now_ms,0,
                             phase==SHUTDOWN_STORAGE);
            (void)life_stop(&runner->operation[phase],phase+1,1);
            (void)life_observe(&runner->operation[phase],phase+1,1,
                               false,false,false,1);
            continue;
        }
        bool first=!(runner->started_mask&(1u<<phase));
        runner->started_mask|=1u<<phase;
        if(first) {
            uint64_t budget=runner->budget_ms[phase];
            uint64_t began=runner->clock_ms?runner->clock_ms(runner->context):now_ms;
            runner->started_at_ms[phase]=began;
            runner->deadline_ms[phase]=UINT64_MAX-began<budget?UINT64_MAX:began+budget;
            (void)life_start(&runner->operation[phase],phase+1,1,began,budget,
                             phase==SHUTDOWN_STORAGE);
            (void)life_stop(&runner->operation[phase],phase+1,1);
        }
        shutdown_result_t result=runner->poll?
            runner->poll(runner->context,(shutdown_phase_t)phase,first):
            runner->action(runner->context,(shutdown_phase_t)phase)?
                SHUTDOWN_CONFIRMED:SHUTDOWN_UNCERTAIN;
        uint64_t observed=runner->clock_ms?runner->clock_ms(runner->context):now_ms;
        bool expired=result==SHUTDOWN_WAITING && observed>=runner->deadline_ms[phase];
        if(expired)
            result=SHUTDOWN_UNCERTAIN;
        runner->result[phase]=result;
        if(result!=SHUTDOWN_WAITING) runner->finished_at_ms[phase]=observed;
        runner->confirmed[phase]=result==SHUTDOWN_CONFIRMED;
        if(expired) (void)life_deadline(&runner->operation[phase],observed);
        else if(result==SHUTDOWN_UNCERTAIN)
            (void)life_observe(&runner->operation[phase],phase+1,1,
                               false,false,false,1);
        else if(result!=SHUTDOWN_WAITING)
            (void)life_observe(&runner->operation[phase],phase+1,1,true,true,
                               result==SHUTDOWN_CONFIRMED,
                               result==SHUTDOWN_FAILED?1:0);
    }
    return shutdown_runner_finished(runner);
}

bool shutdown_runner_finished(const shutdown_runner_t *runner)
{
    if(!runner || !runner->ran) return false;
    for(unsigned p=0;p<SHUTDOWN_PHASE_COUNT;++p)
        if(runner->result[p]==SHUTDOWN_WAITING) return false;
    return true;
}

bool shutdown_runner_confirmed(const shutdown_runner_t *runner)
{
    if(!shutdown_runner_finished(runner)) return false;
    for(unsigned p=0;p<SHUTDOWN_PHASE_COUNT;++p)
        if(!runner->confirmed[p]) return false;
    return true;
}

bool shutdown_runner_run(shutdown_runner_t *runner)
{
    if(!runner || runner->ran || !runner->action) return false;
    shutdown_runner_begin(runner,0,NULL);
    (void)shutdown_runner_poll(runner,0);
    return shutdown_runner_confirmed(runner);
}
