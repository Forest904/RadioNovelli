#include "platform/shutdown_runner.h"

bool shutdown_runner_run(shutdown_runner_t *runner)
{
    if(!runner || !runner->action || runner->ran) return false;
    runner->ran=true;
    bool all=true;
    for(unsigned phase=0;phase<SHUTDOWN_PHASE_COUNT;++phase) {
        bool confirmed=runner->action(runner->context,(shutdown_phase_t)phase);
        runner->confirmed[phase]=confirmed;
        if(!confirmed) all=false;
    }
    return all;
}
