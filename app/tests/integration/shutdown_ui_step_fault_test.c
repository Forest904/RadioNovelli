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
    shutdown_worker_t ui_step;
    atomic_bool release,entered;
    unsigned char *frame;
    shutdown_phase_t held;
    bool camera_done,storage_done,display_done;
} fixture_t;

static bool held_ui_call(void *context)
{
    fixture_t *f=context;
    atomic_store(&f->entered,true);
    while(!atomic_load(&f->release)) {
        const struct timespec pause={0,1000000}; nanosleep(&pause,NULL);
    }
    return f->frame[0]==0x7c;
}

static shutdown_result_t poll_phase(void *context,shutdown_phase_t phase,bool first)
{
    fixture_t *f=context;
    if(phase==SHUTDOWN_CAMERA) { f->camera_done=true; return SHUTDOWN_CONFIRMED; }
    if(phase==SHUTDOWN_STORAGE) { f->storage_done=true; return SHUTDOWN_CONFIRMED; }
    if(phase==SHUTDOWN_DISPLAY) { f->display_done=true; return SHUTDOWN_CONFIRMED; }
    if(phase!=f->held) return SHUTDOWN_CONFIRMED;
    if(first) assert(shutdown_worker_start(&f->ui_step,held_ui_call,f));
    return shutdown_worker_poll(&f->ui_step,NULL)?SHUTDOWN_CONFIRMED:SHUTDOWN_WAITING;
}

static void scenario(shutdown_phase_t held)
{
    fixture_t f={.held=held};
    f.frame=malloc(32); assert(f.frame); f.frame[0]=0x7c;
    resource_arbiter_t resources; resources_init(&resources);
    resource_grant_t lease=resources_request(&resources,SERVICE_PLAYER,1,RESOURCE_AUDIO,true);
    assert(lease.result==RESOURCE_GRANTED);
    shutdown_runner_t runner={.context=&f,.poll=poll_phase};
    const uint32_t budgets[SHUTDOWN_PHASE_COUNT]={20,20,20,20,20,0};
    shutdown_runner_begin(&runner,100,budgets);
    assert(!shutdown_runner_poll(&runner,100));
    for(unsigned i=0;i<1000 && !atomic_load(&f.entered);++i) {
        const struct timespec pause={0,1000000}; nanosleep(&pause,NULL);
    }
    assert(atomic_load(&f.entered));
    assert(f.camera_done && !f.storage_done && !f.display_done);
    assert(shutdown_runner_poll(&runner,120));
    assert(runner.result[held]==SHUTDOWN_UNCERTAIN);
    assert(runner.result[SHUTDOWN_STORAGE]==SHUTDOWN_UNCERTAIN);
    assert(runner.result[SHUTDOWN_DISPLAY]==SHUTDOWN_UNCERTAIN);
    assert(resources_release_request(&resources,SERVICE_PLAYER,lease.token));
    assert(resources_uncertain(&resources,SERVICE_PLAYER,lease.token));
    assert(resources_active(&resources,SERVICE_PLAYER));
    assert(!shutdown_runner_confirmed(&runner));
    /* Deadline does not cancel the held call or grant permission to free its frame. */
    assert(!f.ui_step.joined && f.frame[0]==0x7c);
    atomic_store(&f.release,true);
    bool joined=false;
    for(unsigned i=0;i<1000 && !joined;++i) {
        joined=shutdown_worker_poll(&f.ui_step,NULL);
        if(!joined) { const struct timespec pause={0,1000000}; nanosleep(&pause,NULL); }
    }
    assert(joined && !f.display_done && !shutdown_runner_confirmed(&runner));
    free(f.frame);
}

int main(void)
{
    scenario(SHUTDOWN_SERVICES); /* Browser Stop/snapshot step */
    scenario(SHUTDOWN_AUDIO);    /* player_poll step */
    puts("PASS: held UI step leaves Camera independent, lease uncertain, frame owned");
    return 0;
}
