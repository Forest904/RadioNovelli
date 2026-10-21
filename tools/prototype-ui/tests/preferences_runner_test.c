#include "platform/preferences_runner.h"
#include "services/mock_audio.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

void preferences_writer_init(preferences_writer_t *writer)
{ memset(writer,0,sizeof(*writer)); }
bool preferences_writer_start(preferences_writer_t *writer,const radio_preferences_t *value)
{ (void)value; writer->blocked=true; return false; }
bool preferences_writer_poll(preferences_writer_t *writer)
{ (void)writer; return false; }
bool preferences_writer_close(preferences_writer_t *writer)
{ return !writer->blocked; }

int main(void)
{
    resource_arbiter_t resources;
    mock_audio_t audio={0};
    player_t player;
    controls_t controls;
    app_runtime_t runtime;
    preferences_runner_t runner;
    resources_init(&resources);
    player_init(&player,mock_audio_port(&audio));
    player_bind_resources(&player,&resources);
    controls_init(&controls);
    app_runtime_init(&runtime,&player,&controls,&resources);
    radio_preferences_t initial={.volume=25}, changed={.volume=30};
    preferences_runner_init(&runner,initial);
    resources_suspend(&resources);
    preferences_runner_final(&runner,&runtime,changed,1);
    assert(resources.slots[SERVICE_PREFERENCES].state==LEASE_UNCERTAIN);
    assert(!app_runtime_storage_confirmed(&runtime,preferences_runner_blocked(&runner)));
    assert(app_runtime_save_feedback(&runtime,false,true,false,true,false)==APP_SAVE_UNCONFIRMED);
    preferences_runner_drain(&runner,&runtime);
    assert(resources.slots[SERVICE_PREFERENCES].state==LEASE_UNCERTAIN);
    puts("PASS: failed preference start leaves p10 commit unconfirmed");
    return 0;
}
