#include "src/application/diagnostics/diagnostics.h"
#include <inttypes.h>
#include <time.h>

void radio_diag_record(radio_diagnostics_t *sink,uint32_t service,
                       radio_diag_phase_t phase,uint32_t outcome,
                       uint64_t operation,uint64_t generation)
{
    if(!sink) return;
    if(sink->count==RADIO_DIAGNOSTIC_CAPACITY) { ++sink->dropped; return; }
    struct timespec now={0};
    (void)clock_gettime(CLOCK_MONOTONIC,&now);
    sink->events[sink->count++]=(radio_diag_event_t){
        (uint64_t)now.tv_sec*1000u+(uint64_t)now.tv_nsec/1000000u,
        operation,generation,service,(uint32_t)phase,outcome};
}

int radio_diag_export(const radio_diagnostics_t *sink,FILE *out)
{
    if(!sink || !out) return -1;
    if(fprintf(out,"radio4g-diagnostics-v1 count=%u dropped=%" PRIu64 "\n",
               sink->count,sink->dropped)<0) return -1;
    for(unsigned i=0;i<sink->count;++i) {
        const radio_diag_event_t *e=&sink->events[i];
        if(fprintf(out,"ms=%" PRIu64 " service=%u phase=%u outcome=%u op=%" PRIu64
                   " generation=%" PRIu64 "\n",e->monotonic_ms,e->service,
                   e->phase,e->outcome,e->operation,e->generation)<0) return -1;
    }
    return ferror(out)?-1:0;
}

static void resource_event(void *context,resource_service_t service,
                           resource_trace_kind_t kind,uint64_t generation,uint64_t token)
{
    static const radio_diag_phase_t phase[]={RADIO_DIAG_LEASE_GRANTED,
        RADIO_DIAG_RELEASE_REQUESTED,RADIO_DIAG_RELEASED,RADIO_DIAG_UNCERTAIN};
    radio_diag_record(context,(uint32_t)service,phase[kind],0,token,generation);
}

void radio_diag_attach_resources(resource_arbiter_t *resources,radio_diagnostics_t *sink)
{
    if(resources) resources_observe(resources,sink?resource_event:NULL,sink);
}
