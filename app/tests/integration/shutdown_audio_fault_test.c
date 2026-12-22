#define _POSIX_C_SOURCE 200809L
#include "src/platform/workers/shutdown_runner.h"
#include "src/platform/workers/shutdown_worker.h"
#include "src/core/resources/resources.h"
#include <assert.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

typedef struct {
    shutdown_worker_t worker;
    atomic_bool release;
    unsigned char *buffer;
    shutdown_phase_t held_phase;
    bool camera_cleaned,display_destroyed,storage_started;
} fixture_t;

static bool held_audio_adapter(void *context)
{
    fixture_t *f=context;
    while(!atomic_load(&f->release)) {
        const struct timespec delay={0,1000000}; nanosleep(&delay,NULL);
    }
    /* This read must remain valid even after the supervisor's deadline. */
    return f->buffer[0]==0x5a;
}

static shutdown_result_t phase(void *context,shutdown_phase_t step,bool first)
{
    fixture_t *f=context;
    switch(step) {
    case SHUTDOWN_CAMERA: f->camera_cleaned=true; return SHUTDOWN_CONFIRMED;
    case SHUTDOWN_STORAGE: f->storage_started=true; return SHUTDOWN_CONFIRMED;
    case SHUTDOWN_DISPLAY: f->display_destroyed=true; return SHUTDOWN_CONFIRMED;
    default:
        if(step!=f->held_phase) return SHUTDOWN_CONFIRMED;
        if(first) assert(shutdown_worker_start(&f->worker,held_audio_adapter,f));
        return shutdown_worker_poll(&f->worker,NULL)?SHUTDOWN_CONFIRMED:SHUTDOWN_WAITING;
    }
}

static void scenario(shutdown_phase_t held_phase)
{
    fixture_t f={0};
    f.held_phase=held_phase;
    f.buffer=malloc(16);
    assert(f.buffer);
    f.buffer[0]=0x5a;
    resource_arbiter_t resources; resources_init(&resources);
    resource_grant_t lease=resources_request(&resources,SERVICE_PLAYER,1,RESOURCE_AUDIO,true);
    assert(lease.result==RESOURCE_GRANTED);
    shutdown_runner_t runner={.context=&f,.poll=phase};
    const uint32_t budget[SHUTDOWN_PHASE_COUNT]={30,30,30,30,30,0};
    shutdown_runner_begin(&runner,100,budget);
    assert(!shutdown_runner_poll(&runner,100));
    assert(f.camera_cleaned && !f.storage_started && !f.display_destroyed);
    assert(shutdown_runner_poll(&runner,130));
    assert(runner.result[held_phase]==SHUTDOWN_UNCERTAIN);
    assert(runner.result[SHUTDOWN_AUDIO]==SHUTDOWN_UNCERTAIN);
    assert(runner.result[SHUTDOWN_NETWORK]==SHUTDOWN_UNCERTAIN);
    assert(runner.result[SHUTDOWN_STORAGE]==SHUTDOWN_UNCERTAIN);
    assert(runner.result[SHUTDOWN_DISPLAY]==SHUTDOWN_UNCERTAIN);
    assert(resources_release_request(&resources,SERVICE_PLAYER,lease.token));
    assert(resources_uncertain(&resources,SERVICE_PLAYER,lease.token));
    assert(resources_active(&resources,SERVICE_PLAYER));
    assert(resources_request(&resources,SERVICE_SCAN,2,RESOURCE_AUDIO,true).result==RESOURCE_PENDING);
    assert(!shutdown_runner_confirmed(&runner));
    atomic_store(&f.release,true);
    bool joined=false;
    for(unsigned i=0;i<1000 && !joined;++i) {
        joined=shutdown_worker_poll(&f.worker,NULL);
        if(!joined) { const struct timespec delay={0,1000000}; nanosleep(&delay,NULL); }
    }
    assert(joined && !f.display_destroyed && !shutdown_runner_confirmed(&runner));
    free(f.buffer);
}

int main(void)
{
    scenario(SHUTDOWN_AUDIO);
    scenario(SHUTDOWN_SERVICES);
    puts("PASS: held service/audio allows camera cleanup and retains buffer, lease and uncertainty");
    return 0;
}
