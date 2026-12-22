#define _POSIX_C_SOURCE 200809L
#include "src/platform/workers/app_runner.h"
#include <assert.h>
#include <stdatomic.h>
#include <stdio.h>
#include <time.h>

typedef struct {
    atomic_bool entered, release;
    atomic_uint calls;
} fixture_t;

static app_event_kind_t dispatch(void *context,const app_command_t *command,
                                  uint64_t *token)
{
    fixture_t *fixture=context;
    atomic_fetch_add(&fixture->calls,1);
    if(command->kind==APP_PLAY) {
        atomic_store(&fixture->entered,true);
        while(!atomic_load(&fixture->release)) {
            struct timespec pause={0,1000000};
            nanosleep(&pause,NULL);
        }
        *token=42;
        return APP_EVENT_STARTED;
    }
    if(command->kind==APP_STOP || command->kind==APP_SHUTDOWN)
        return APP_EVENT_RELEASED;
    return APP_EVENT_FAILED;
}

int main(void)
{
    fixture_t fixture={0};
    app_runner_t runner;
    assert(app_runner_start(&runner,dispatch,&fixture));
    uint64_t id=0;
    assert(app_runner_submit(&runner,APP_PLAY,0,0,&id)==APP_ACCEPTED);
    for(unsigned i=0;i<2000 && !atomic_load(&fixture.entered);++i) {
        struct timespec pause={0,1000000}; nanosleep(&pause,NULL);
    }
    assert(atomic_load(&fixture.entered));
    app_snapshot_t snapshot=app_runner_snapshot(&runner);
    assert(snapshot.request_id==id && snapshot.observed==APP_RUNNING);
    for(unsigned i=0;i<APP_COMMAND_CAPACITY;++i)
        assert(app_runner_submit(&runner,APP_SCAN,0,i,NULL)==APP_ACCEPTED);
    assert(app_runner_submit(&runner,APP_SCAN,0,100,NULL)==APP_BUSY);
    assert(app_runner_submit(&runner,APP_STOP,0,0,NULL)==APP_ACCEPTED);
    assert(app_runner_submit(&runner,APP_PLAY,0,0,NULL)==APP_STOPPING);
    assert(app_runner_snapshot(&runner).pending_commands==0);
    atomic_store(&fixture.release,true);
    for(unsigned i=0;i<2000 && app_runner_snapshot(&runner).stopping;++i) {
        struct timespec pause={0,1000000}; nanosleep(&pause,NULL);
    }
    snapshot=app_runner_snapshot(&runner);
    assert(!snapshot.stopping);
    assert(app_runner_event(&runner,(app_event_t){APP_EVENT_RELEASED,APP_PLAY,
        id,1,42}));
    for(unsigned i=0;i<2000 && app_runner_snapshot(&runner).released_token!=42;++i) {
        struct timespec pause={0,1000000}; nanosleep(&pause,NULL);
    }
    assert(app_runner_snapshot(&runner).released_token==42);
    assert(atomic_load(&fixture.calls)==2); /* PLAY and priority STOP only. */
    assert(app_runner_close(&runner));
    assert(atomic_load(&fixture.calls)==3); /* Shutdown dispatched off the UI. */
    puts("asynchronous application runner passed");
    return 0;
}
