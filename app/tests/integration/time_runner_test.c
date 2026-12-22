#define _POSIX_C_SOURCE 200809L
#include "src/platform/workers/time_runner.h"
#include <assert.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static atomic_uint calls;
static unsigned zone;
void time_status_read(time_status_t *status)
{
    memset(status,0,sizeof(*status));
    snprintf(status->source,sizeof(status->source),"zone-%u-call-%u",zone,
             atomic_fetch_add(&calls,1)+1);
}
bool time_set_local(const char *value,time_status_t *status)
{ time_status_read(status); return strcmp(value,"2026-10-20 12:00")==0; }
bool time_manual_ready(void) { return true; }
int web_attest_time_current(void) { return 0; }
int web_attest_network_time_current(void) { return 0; }
void time_manual_attested(bool okay) { assert(okay); }
bool time_network_start(void) { return true; }
void time_network_finished(bool okay) { assert(okay); }
void time_set_timezone(unsigned value) { zone=value; }

static time_runner_snapshot_t wait_revision(time_runner_t *runner,uint64_t previous)
{
    for(unsigned i=0;i<2000;++i) {
        time_runner_snapshot_t snapshot=time_runner_snapshot(runner);
        if(snapshot.revision>previous && snapshot.operation.observed==APP_IDLE)
            return snapshot;
        struct timespec pause={0,1000000}; nanosleep(&pause,NULL);
    }
    assert(!"time runner did not publish completion");
    return (time_runner_snapshot_t){0};
}

int main(void)
{
    time_status_t initial={.source="initial"};
    time_runner_t runner;
    assert(time_runner_start(&runner,&initial));
    assert(strcmp(time_runner_snapshot(&runner).status.source,"initial")==0);
    assert(time_runner_submit(&runner,APP_TIME_ZONE,2)==APP_INVALID);
    assert(time_runner_submit(&runner,APP_TIME_ZONE,1)==APP_ACCEPTED);
    time_runner_snapshot_t snapshot=wait_revision(&runner,0);
    assert(strncmp(snapshot.status.source,"zone-1",6)==0);
    assert(time_runner_set(&runner,"2026-10-20 12:00")==APP_ACCEPTED);
    snapshot=wait_revision(&runner,snapshot.revision);
    assert(snapshot.operation.observed==APP_IDLE);
    assert(time_runner_submit(&runner,APP_TIME_ATTEST,0)==APP_ACCEPTED);
    snapshot=wait_revision(&runner,snapshot.revision);
    assert(time_runner_submit(&runner,APP_TIME_NETWORK,0)==APP_ACCEPTED);
    snapshot=wait_revision(&runner,snapshot.revision);
    assert(time_runner_submit(&runner,APP_TIME_FINISH,0)==APP_ACCEPTED);
    snapshot=wait_revision(&runner,snapshot.revision);
    assert(snapshot.revision==5);
    assert(time_runner_close(&runner));
    puts("time runner contracts passed");
    return 0;
}
