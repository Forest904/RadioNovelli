#include "src/services/radio/fm_sequence.h"
#include <stdio.h>
#include <string.h>
typedef struct { fm_operation_t operation; uint32_t timeout,settle; } step_t;
static const step_t startup[]={
    {FM_SAFE_AUDIO,800,0}, {FM_TUNER_OFF,800,0},
    {FM_RESET_LOW,500,100}, {FM_RESET_HIGH,500,100}, {FM_POWER_ON,500,5000},
    {FM_SYSTEM_RESET,4000,1000}, {FM_READY,5000,0}, {FM_VERSION,3000,0},
    {FM_DAB_STEREO,4500,0},
    {FM_TUNER_VOLUME,4500,0}, {FM_DAB_DATABASE,30000,0},
    {FM_TUNE,4500,0}, {FM_CHECK_TUNE,12000,0},
    {FM_SEARCH,4500,0}, {FM_CHECK_SEARCH,45000,0},
    {FM_ROUTE,800,0}, {FM_VOLUME,800,0}, {FM_AMP_POWER,500,2000},
    {FM_AMP_FAULT_RELEASE,500,1000}, {FM_UNMUTE,500,0}
};
static const step_t shutdown[]={
    {FM_SAFE_AUDIO,1000,0}, {FM_STOP_TUNER,1500,0}, {FM_TUNER_OFF,1000,0}
};
void fm_sequence_init(fm_sequence_t *s,fm_sequence_port_t port)
{ memset(s,0,sizeof(*s)); s->port=port; }
bool fm_sequence_start(fm_sequence_t *s)
{
    if(s->status!=FM_SEQUENCE_IDLE && s->status!=FM_SEQUENCE_STOPPED && s->status!=FM_SEQUENCE_ERROR)
        return false;
    s->step=0; s->entered=s->waiting=s->start_failed=s->cleanup_failed=false;
    s->status=FM_SEQUENCE_STARTING; return true;
}
void fm_sequence_restart_route(fm_sequence_t *s)
{
    if(s->status!=FM_SEQUENCE_PLAYING) return;
    for(unsigned i=0;i<sizeof(startup)/sizeof(*startup);++i) if(startup[i].operation==FM_ROUTE) {
        s->step=i; s->entered=s->waiting=false; s->status=FM_SEQUENCE_STARTING;
        return;
    }
}
void fm_sequence_stop(fm_sequence_t *s)
{
    if(s->status==FM_SEQUENCE_STOPPING || s->status==FM_SEQUENCE_FAULT) return;
    s->port.cancel(s->port.context);
    s->step=0; s->entered=s->waiting=false;
    s->status=FM_SEQUENCE_STOPPING;
}
void fm_sequence_poll(fm_sequence_t *s,uint32_t now)
{
    bool stopping=s->status==FM_SEQUENCE_STOPPING;
    if(!stopping && s->status!=FM_SEQUENCE_STARTING) return;
    const step_t *steps=stopping?shutdown:startup;
    unsigned count=stopping?sizeof(shutdown)/sizeof(*shutdown):sizeof(startup)/sizeof(*startup);
    if(s->step==count) {
        s->status=stopping?(s->cleanup_failed?FM_SEQUENCE_FAULT:
                  s->start_failed?FM_SEQUENCE_ERROR:FM_SEQUENCE_STOPPED):FM_SEQUENCE_PLAYING;
        fprintf(stderr,"TUNER_SEQUENCE phase=%s status=%u cleanup_failed=%u\n",
                stopping?"shutdown":"startup",s->status,s->cleanup_failed);
        return;
    }
    const step_t *step=&steps[s->step];
    if(s->waiting) {
        if(now-s->since<step->settle) return;
        ++s->step; s->entered=s->waiting=false; return;
    }
    bool first=!s->entered;
    if(first) { s->entered=true; s->since=now; }
    fm_operation_result_t result=now-s->since>=step->timeout?FM_OP_FAILED:
        s->port.operation(s->port.context,step->operation,first,now);
    if(result==FM_OP_PENDING) return;
    if(result==FM_OP_FAILED) {
        fprintf(stderr,"FM_STEP_FAILED phase=%s step=%u operation=%u elapsed_ms=%u\n",
                stopping?"shutdown":"startup",s->step,(unsigned)step->operation,
                (unsigned)(now-s->since));
        s->port.cancel(s->port.context);
        if(!stopping) { s->start_failed=true; fm_sequence_stop(s); return; }
        s->cleanup_failed=true; /* Attempt remaining shutdown steps despite failure. */
        ++s->step; s->entered=false; return;
    }
    s->waiting=true; s->since=now;
}
