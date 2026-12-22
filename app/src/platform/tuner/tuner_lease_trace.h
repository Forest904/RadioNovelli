#ifndef RADIO_TUNER_LEASE_TRACE_H
#define RADIO_TUNER_LEASE_TRACE_H
#include "src/core/resources/resources.h"
#include <stdio.h>
#include <time.h>
typedef struct {
    resource_arbiter_t *arbiter;
    uint64_t generation[SERVICE_COUNT],blocker_token[SERVICE_COUNT];
    unsigned result[SERVICE_COUNT],blocker[SERVICE_COUNT],mask[SERVICE_COUNT];
    bool denied[SERVICE_COUNT];
} tuner_lease_trace_t;
static inline unsigned long long tuner_lease_ns(void)
{
    struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t);
    return (unsigned long long)t.tv_sec*1000000000+t.tv_nsec;
}
static inline void tuner_lease_event(void *context,resource_service_t service,
    resource_trace_kind_t event,uint64_t generation,uint64_t token)
{
    tuner_lease_trace_t *t=context;
    if(service!=SERVICE_PLAYER && service!=SERVICE_SCAN) return;
    t->denied[service]=false;
    fprintf(stderr,"TUNER_LEASE ns=%llu service=%u event=%u generation=%llu token=%llu mask=%u\n",
        tuner_lease_ns(),service,event,(unsigned long long)generation,(unsigned long long)token,
        t->arbiter->slots[service].mask);
}
static inline void tuner_lease_denied(void *context,resource_service_t service,
    uint64_t generation,resource_result_t result,resource_service_t blocker,
    resource_mask_t mask,uint64_t token)
{
    tuner_lease_trace_t *t=context;
    if(service!=SERVICE_PLAYER && service!=SERVICE_SCAN) return;
    /* Retries at every UI tick do not obscure the first denial. */
    if(t->denied[service] && t->generation[service]==generation && t->result[service]==(unsigned)result &&
       t->blocker[service]==(unsigned)blocker && t->mask[service]==mask && t->blocker_token[service]==token) return;
    t->denied[service]=true; t->generation[service]=generation; t->result[service]=result;
    t->blocker[service]=blocker; t->mask[service]=mask; t->blocker_token[service]=token;
    fprintf(stderr,"TUNER_LEASE_DENIED ns=%llu service=%u generation=%llu result=%u blocker=%u conflict=%u blocker_token=%llu\n",
        tuner_lease_ns(),service,(unsigned long long)generation,result,blocker,mask,(unsigned long long)token);
}
static inline void tuner_lease_trace_bind(tuner_lease_trace_t *t,resource_arbiter_t *a)
{
    *t=(tuner_lease_trace_t){.arbiter=a};
    resources_observe(a,tuner_lease_event,t);
    a->decision_observer=tuner_lease_denied; a->decision_context=t;
}
#endif
