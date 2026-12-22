#include "src/platform/workers/shutdown_runner.h"
#include <assert.h>
#include <stdio.h>

typedef struct { unsigned order[SHUTDOWN_PHASE_COUNT],count; int fail; } fixture_t;
static bool phase(void *context,shutdown_phase_t step)
{
    fixture_t *f=context;
    assert(f->count<SHUTDOWN_PHASE_COUNT);
    f->order[f->count++]=(unsigned)step;
    return (int)step!=f->fail;
}
typedef struct { unsigned calls[SHUTDOWN_PHASE_COUNT]; } pending_t;
static shutdown_result_t delayed(void *context,shutdown_phase_t step,bool first)
{
    pending_t *p=context;
    ++p->calls[step];
    if(step==SHUTDOWN_AUDIO) return SHUTDOWN_WAITING;
    if(step==SHUTDOWN_CAMERA && first) return SHUTDOWN_FAILED;
    return SHUTDOWN_CONFIRMED;
}
static shutdown_result_t delayed_storage(void *context,shutdown_phase_t step,bool first)
{
    pending_t *p=context;
    ++p->calls[step];
    (void)first;
    return step==SHUTDOWN_STORAGE?SHUTDOWN_WAITING:SHUTDOWN_CONFIRMED;
}
static shutdown_result_t delayed_camera(void *context,shutdown_phase_t step,bool first)
{
    pending_t *p=context;
    ++p->calls[step];
    (void)first;
    return step==SHUTDOWN_CAMERA?SHUTDOWN_WAITING:SHUTDOWN_CONFIRMED;
}
int main(void)
{
    fixture_t f={.fail=SHUTDOWN_AUDIO};
    shutdown_runner_t runner={.context=&f,.action=phase};
    assert(!shutdown_runner_run(&runner));
    assert(f.count==3);
    assert(f.order[0]==SHUTDOWN_SERVICES && f.order[1]==SHUTDOWN_AUDIO);
    assert(f.order[2]==SHUTDOWN_CAMERA);
    assert(runner.result[SHUTDOWN_AUDIO]==SHUTDOWN_UNCERTAIN);
    assert(runner.result[SHUTDOWN_NETWORK]==SHUTDOWN_UNCERTAIN);
    assert(runner.result[SHUTDOWN_STORAGE]==SHUTDOWN_UNCERTAIN);
    assert(runner.result[SHUTDOWN_DISPLAY]==SHUTDOWN_UNCERTAIN);
    assert(!shutdown_runner_run(&runner) && f.count==3);
    f.count=0; f.fail=-1;
    shutdown_runner_t second={.context=&f,.action=phase};
    assert(shutdown_runner_run(&second));
    assert(f.count==SHUTDOWN_PHASE_COUNT);
    for(unsigned i=0;i<SHUTDOWN_PHASE_COUNT;i++) assert(second.confirmed[i]);
    pending_t p={0};
    shutdown_runner_t third={.context=&p,.poll=delayed};
    const uint32_t budgets[SHUTDOWN_PHASE_COUNT]={50,10,50,50,50,50};
    shutdown_runner_begin(&third,100,budgets);
    assert(!shutdown_runner_poll(&third,100));
    assert(p.calls[SHUTDOWN_NETWORK]==0 && p.calls[SHUTDOWN_CAMERA]==1);
    assert(p.calls[SHUTDOWN_STORAGE]==0);
    assert(!shutdown_runner_poll(&third,109));
    assert(shutdown_runner_poll(&third,110));
    assert(third.result[SHUTDOWN_AUDIO]==SHUTDOWN_UNCERTAIN);
    assert(third.started_at_ms[SHUTDOWN_AUDIO]==100 &&
           third.finished_at_ms[SHUTDOWN_AUDIO]==110);
    assert(third.result[SHUTDOWN_STORAGE]==SHUTDOWN_UNCERTAIN);
    assert(p.calls[SHUTDOWN_STORAGE]==0 && !shutdown_runner_confirmed(&third));
    pending_t storage_pending={0};
    shutdown_runner_t fourth={.context=&storage_pending,.poll=delayed_storage};
    shutdown_runner_begin(&fourth,200,budgets);
    assert(!shutdown_runner_poll(&fourth,200));
    assert(storage_pending.calls[SHUTDOWN_DISPLAY]==0);
    assert(shutdown_runner_poll(&fourth,250));
    assert(fourth.result[SHUTDOWN_STORAGE]==SHUTDOWN_UNCERTAIN);
    assert(fourth.result[SHUTDOWN_DISPLAY]==SHUTDOWN_UNCERTAIN);
    assert(storage_pending.calls[SHUTDOWN_DISPLAY]==0);
    pending_t camera_pending={0};
    shutdown_runner_t fifth={.context=&camera_pending,.poll=delayed_camera};
    shutdown_runner_begin(&fifth,300,budgets);
    assert(!shutdown_runner_poll(&fifth,300));
    assert(camera_pending.calls[SHUTDOWN_NETWORK]==1);
    assert(camera_pending.calls[SHUTDOWN_STORAGE]==0);
    assert(shutdown_runner_poll(&fifth,350));
    assert(fifth.result[SHUTDOWN_CAMERA]==SHUTDOWN_UNCERTAIN);
    assert(fifth.result[SHUTDOWN_STORAGE]==SHUTDOWN_UNCERTAIN);
    puts("PASS: independent cleanup continues; dependent phases retain uncertainty");
    return 0;
}
