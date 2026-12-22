#ifndef RADIO_APPLICATION_THREAD_REAP_H
#define RADIO_APPLICATION_THREAD_REAP_H
#define _GNU_SOURCE
#include <errno.h>
#include <stdbool.h>
#include <pthread.h>
#include <stdint.h>
#include <time.h>

/* Keep the owner and its storage alive on timeout; the caller may retry. */
static inline int radio_thread_reap_status(pthread_t thread,uint32_t budget_ms)
{
    struct timespec started,now;
    if(clock_gettime(CLOCK_MONOTONIC,&started)) return errno;
    for(;;) {
        int rc=pthread_tryjoin_np(thread,NULL);
        if(rc==0) return 0;
        if(rc!=EBUSY) return rc;
        if(clock_gettime(CLOCK_MONOTONIC,&now)) return errno;
        uint64_t elapsed=(uint64_t)(now.tv_sec-started.tv_sec)*1000;
        if(now.tv_nsec>=started.tv_nsec)
            elapsed+=(uint64_t)(now.tv_nsec-started.tv_nsec)/1000000;
        else elapsed-=(uint64_t)(started.tv_nsec-now.tv_nsec+999999)/1000000;
        if(elapsed>=budget_ms) return ETIMEDOUT;
        const struct timespec pause={0,5000000L};
        nanosleep(&pause,NULL);
    }
}
static inline bool radio_thread_reap(pthread_t thread,uint32_t budget_ms)
{ return radio_thread_reap_status(thread,budget_ms)==0; }
#endif
