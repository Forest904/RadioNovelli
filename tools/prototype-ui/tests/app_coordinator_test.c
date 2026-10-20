#include "application/coordinator.h"
#include <assert.h>
#include <stdio.h>

static void pressure(void)
{
    app_coordinator_t app;
    app_coordinator_init(&app);
    for(unsigned i=0;i<APP_COMMAND_CAPACITY;++i)
        assert(app_submit(&app,APP_PLAY,0,i,NULL)==APP_ACCEPTED);
    assert(app_submit(&app,APP_PLAY,0,999,NULL)==APP_BUSY);
    assert(app_snapshot(&app).command_high_water==APP_COMMAND_CAPACITY);
    uint64_t stop_id=0;
    assert(app_submit(&app,APP_STOP,0,0,&stop_id)==APP_ACCEPTED);
    assert(app_submit(&app,APP_STOP,0,0,NULL)==APP_ACCEPTED);
    assert(app_submit(&app,APP_PLAY,0,1000,NULL)==APP_STOPPING);
    app_command_t command;
    assert(app_take_command(&app,&command));
    assert(command.kind==APP_STOP && command.id==stop_id);
    assert(!app_take_command(&app,&command));
    assert(app_snapshot(&app).pending_commands==0);
    app_coordinator_init(&app);
    assert(app_submit(&app,APP_CANCEL,0,0,NULL)==APP_ACCEPTED);
    assert(app_submit(&app,APP_STOP,0,0,NULL)==APP_ACCEPTED);
    assert(app_take_command(&app,&command) && command.kind==APP_STOP);
    assert(!app_take_command(&app,&command));
    app_coordinator_init(&app);
    assert(app_submit(&app,APP_STOP,0,0,NULL)==APP_ACCEPTED);
    assert(app_submit(&app,APP_SHUTDOWN,0,0,NULL)==APP_ACCEPTED);
    assert(app_take_command(&app,&command) && command.kind==APP_SHUTDOWN);
    assert(!app_take_command(&app,&command));
}

static void stale_and_release(void)
{
    app_coordinator_t app;
    app_coordinator_init(&app);
    uint64_t first=0,second=0;
    assert(app_submit(&app,APP_PLAY,0,1,&first)==APP_ACCEPTED);
    app_command_t first_command,second_command;
    assert(app_take_command(&app,&first_command));
    assert(app_submit(&app,APP_PLAY,0,2,&second)==APP_ACCEPTED);
    assert(app_take_command(&app,&second_command));
    assert(first!=second);
    assert(app_post_event(&app,(app_event_t){APP_EVENT_OBSERVED,APP_PLAY,
        first,first_command.generation,0}));
    assert(app_post_event(&app,(app_event_t){APP_EVENT_RELEASED,APP_PLAY,
        first,first_command.generation,42}));
    app_step(&app,123);
    app_snapshot_t snapshot=app_snapshot(&app);
    assert(snapshot.observed==APP_PENDING && snapshot.released_token==42);
    assert(app_post_event(&app,(app_event_t){APP_EVENT_STARTED,APP_PLAY,
        second,second_command.generation,0}));
    app_step(&app,124);
    assert(app_snapshot(&app).observed==APP_RUNNING);
}

static void preferences_and_values(void)
{
    app_coordinator_t app;
    app_coordinator_init(&app);
    uint64_t saved=0,volume=0;
    assert(app_submit(&app,APP_PREFERENCES,0,0,&saved)==APP_ACCEPTED);
    app_command_t save;
    assert(app_take_command(&app,&save));
    assert(app_submit(&app,APP_VOLUME,10,0,&volume)==APP_ACCEPTED);
    assert(app_submit(&app,APP_VOLUME,20,0,NULL)==APP_ACCEPTED);
    app_command_t value;
    assert(app_take_command(&app,&value));
    assert(value.kind==APP_VOLUME && value.id==volume && value.value==20);
    assert(app_post_event(&app,(app_event_t){APP_EVENT_COMMITTED,APP_PREFERENCES,
        saved,save.generation,0}));
    app_step(&app,5);
    assert(app_snapshot(&app).preferences==APP_IDLE);
    assert(app_post_event(&app,(app_event_t){APP_EVENT_FAILED,APP_VOLUME,
        volume,value.generation,0}));
    app_step(&app,6);
    assert(app_snapshot(&app).observed==APP_FAILED);
}

static void event_capacity(void)
{
    app_coordinator_t app;
    app_coordinator_init(&app);
    uint64_t id=0;
    assert(app_submit(&app,APP_PLAY,0,0,&id)==APP_ACCEPTED);
    app_command_t command;
    assert(app_take_command(&app,&command));
    app_event_t event={APP_EVENT_STARTED,APP_PLAY,id,command.generation,0};
    for(unsigned i=0;i<APP_EVENT_CAPACITY;++i)
        assert(app_post_event(&app,event));
    assert(!app_post_event(&app,(app_event_t){APP_EVENT_FAILED,APP_PLAY,
        id,command.generation,0}));
    assert(app_snapshot(&app).event_high_water==APP_EVENT_CAPACITY);
    app_step(&app,10);
    assert(app_snapshot(&app).pending_events==0);
    assert(app_post_event(&app,(app_event_t){APP_EVENT_FAILED,APP_PLAY,
        id,command.generation,0}));
    app_step(&app,11);
    assert(app_snapshot(&app).observed==APP_FAILED);
}

int main(void)
{
    pressure();
    stale_and_release();
    preferences_and_values();
    event_capacity();
    puts("application coordinator contracts passed");
    return 0;
}
