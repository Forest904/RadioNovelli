#ifndef RADIO_WORKER_RELEASE_H
#define RADIO_WORKER_RELEASE_H
#include "src/platform/workers/thread_reap.h"
#include "src/application/lifecycle/lifecycle.h"

/* One close operation per runner instance. Retry observes the original
 * thread, without resetting its deadline or forgetting its first error. */
static inline bool worker_release(life_operation_t *op,pthread_t thread,uint32_t budget)
{
    if(op->phase==LIFE_IDLE) {
        struct timespec now;
        if(clock_gettime(CLOCK_MONOTONIC,&now)) return false;
        uint64_t began=(uint64_t)now.tv_sec*1000+(unsigned long)now.tv_nsec/1000000;
        if(!life_start(op,1,1,began,budget,false) || !life_stop(op,1,1)) return false;
    }
    if(life_safe(op)) return true;
    int error=radio_thread_reap_status(thread,budget);
    (void)life_observe(op,op->id,op->generation,!error,!error,false,error);
    return life_safe(op);
}
#endif
