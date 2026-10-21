#include "platform/shutdown_runner.h"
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
int main(void)
{
    fixture_t f={.fail=SHUTDOWN_AUDIO};
    shutdown_runner_t runner={.context=&f,.action=phase};
    assert(!shutdown_runner_run(&runner));
    assert(f.count==SHUTDOWN_PHASE_COUNT);
    for(unsigned i=0;i<SHUTDOWN_PHASE_COUNT;i++) {
        assert(f.order[i]==i);
        assert(runner.confirmed[i]==(i!=SHUTDOWN_AUDIO));
    }
    assert(!shutdown_runner_run(&runner) && f.count==SHUTDOWN_PHASE_COUNT);
    f.count=0; f.fail=-1;
    shutdown_runner_t second={.context=&f,.action=phase};
    assert(shutdown_runner_run(&second));
    assert(f.count==SHUTDOWN_PHASE_COUNT);
    for(unsigned i=0;i<SHUTDOWN_PHASE_COUNT;i++) assert(second.confirmed[i]);
    puts("PASS: ordered cleanup continues after fault and requires every phase");
    return 0;
}
