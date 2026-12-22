#define _POSIX_C_SOURCE 200809L
#include "src/platform/workers/shutdown_runner.h"
#include "src/platform/workers/shutdown_worker.h"
#include "src/core/resources/resources.h"
#include <assert.h>
#include <stdatomic.h>
#include <stdio.h>
#include <time.h>

typedef struct {
    shutdown_worker_t worker;
    atomic_bool release;
    bool camera_cleaned,storage_started,display_destroyed;
} fixture_t;
static bool held_adapter(void *context)
{
    fixture_t *f=context;
    while(!atomic_load(&f->release)) {
        const struct timespec delay={0,1000000}; nanosleep(&delay,NULL);
    }
    return true;
}
static shutdown_result_t phase(void *context,shutdown_phase_t step,bool first)
{
    fixture_t *f=context;
    switch(step) {
    case SHUTDOWN_NETWORK:
        if(first) assert(shutdown_worker_start(&f->worker,held_adapter,f));
        return shutdown_worker_poll(&f->worker,NULL)?SHUTDOWN_CONFIRMED:SHUTDOWN_WAITING;
    case SHUTDOWN_CAMERA: f->camera_cleaned=true; return SHUTDOWN_CONFIRMED;
    case SHUTDOWN_STORAGE: f->storage_started=true; return SHUTDOWN_CONFIRMED;
    case SHUTDOWN_DISPLAY: f->display_destroyed=true; return SHUTDOWN_CONFIRMED;
    default: return SHUTDOWN_CONFIRMED;
    }
}
int main(void)
{
    resource_arbiter_t resources; resources_init(&resources);
    resource_grant_t lease=resources_request(&resources,SERVICE_NETWORK,1,
                                              RESOURCE_NETWORK_CONTROL,true);
    assert(lease.result==RESOURCE_GRANTED);
    fixture_t fixture={0};
    shutdown_runner_t runner={.context=&fixture,.poll=phase};
    const uint32_t budget[SHUTDOWN_PHASE_COUNT]={0,0,30,0,0,0};
    shutdown_runner_begin(&runner,100,budget);
    assert(!shutdown_runner_poll(&runner,100));
    assert(fixture.camera_cleaned && !fixture.storage_started && !fixture.display_destroyed);
    assert(shutdown_runner_poll(&runner,130));
    assert(runner.result[SHUTDOWN_NETWORK]==SHUTDOWN_UNCERTAIN);
    assert(runner.result[SHUTDOWN_STORAGE]==SHUTDOWN_UNCERTAIN);
    assert(runner.result[SHUTDOWN_DISPLAY]==SHUTDOWN_UNCERTAIN);
    assert(resources_release_request(&resources,SERVICE_NETWORK,lease.token));
    assert(resources_uncertain(&resources,SERVICE_NETWORK,lease.token));
    assert(resources_active(&resources,SERVICE_NETWORK));
    assert(!shutdown_runner_confirmed(&runner)); /* no success marker */
    atomic_store(&fixture.release,true);
    bool joined=false;
    for(unsigned i=0;i<1000 && !joined;++i) {
        joined=shutdown_worker_poll(&fixture.worker,NULL);
        if(!joined) { const struct timespec delay={0,1000000}; nanosleep(&delay,NULL); }
    }
    assert(joined);
    assert(!shutdown_runner_confirmed(&runner));
    puts("PASS: held Linux adapter preserves lease and prevents shutdown confirmation");
    return 0;
}
