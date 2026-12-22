#include "src/platform/storage/preferences_runner.h"
#include "src/platform/storage/personal_runner.h"
#include "src/platform/storage/personal_store.h"
#include "src/services/simulation/mock_audio.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned preference_jobs;
static bool preference_start_ok;
void preferences_writer_init(preferences_writer_t *writer)
{ memset(writer,0,sizeof(*writer)); }
bool preferences_writer_start(preferences_writer_t *writer,const radio_preferences_t *value,
    bool save_main,bool save_eq)
{
    assert(save_main && !save_eq);
    preference_jobs++;
    if(!preference_start_ok) { writer->blocked=true; return false; }
    writer->snapshot=*value;
    writer->main_committed=true;
    writer->success=true;
    writer->running=true;
    return true;
}
static bool job_success=true;
static unsigned jobs;
bool preferences_writer_start_job(preferences_writer_t *writer,
    bool (*save)(const char *,const void *),const void *context)
{
    assert(!writer->running);
    writer->success=save("/fixture",context);
    writer->running=true;
    return true;
}
bool preferences_writer_poll(preferences_writer_t *writer)
{
    if(!writer->running) return false;
    writer->running=false;
    writer->blocked=!writer->success;
    return true;
}
persist_read_status_t personal_store_load(const char *directory,personal_record_t kind,
                                          personal_t *value)
{ (void)directory; (void)kind; (void)value; return PERSIST_READ_MISSING; }
bool personal_store_save(const char *directory,personal_record_t kind,const personal_t *value)
{
    assert(!strcmp(directory,"/fixture") && kind==PERSONAL_FAVORITES);
    assert(value->favorites[RADIO_FM].count==jobs+1);
    ++jobs;
    return job_success;
}
bool preferences_writer_close(preferences_writer_t *writer)
{ return !writer->blocked; }

static void personal_transactions(void)
{
    resource_arbiter_t resources;
    mock_audio_t audio={0};
    player_t player;
    controls_t controls;
    app_runtime_t runtime;
    personal_runner_t runner={0};
    personal_t value={0};
    resources_init(&resources);
    player_init(&player,mock_audio_port(&audio));
    controls_init(&controls);
    app_runtime_init(&runtime,&player,&controls,&resources);
    personal_runner_init(&runner,&value,true);

    assert(app_runtime_writer_request(&runtime,SERVICE_CACHE,1));
    assert(!app_runtime_writer_request(&runtime,SERVICE_PREFERENCES,900));
    favorite_t entry={.khz=87500,.label="FM"};
    assert(favorite_add(&value.favorites[RADIO_FM],RADIO_FM,&entry)==PERSONAL_ADDED);
    value.busy=true; value.status[PERSONAL_FAVORITES]=PERSONAL_PENDING;
    assert(!personal_runner_step(&runner,&runtime) && jobs==0);
    app_runtime_writer_finished(&runtime,SERVICE_CACHE,true);
    assert(!personal_runner_step(&runner,&runtime) && jobs==1);
    assert(value.busy && personal_runner_step(&runner,&runtime));
    assert(!value.busy && value.status[PERSONAL_FAVORITES]==PERSONAL_SAVED);
    assert(app_runtime_storage_confirmed(&runtime,false));

    entry.khz=87550;
    assert(favorite_add(&value.favorites[RADIO_FM],RADIO_FM,&entry)==PERSONAL_ADDED);
    value.busy=true; value.status[PERSONAL_FAVORITES]=PERSONAL_PENDING;
    job_success=false;
    assert(!personal_runner_step(&runner,&runtime) && jobs==2);
    assert(personal_runner_step(&runner,&runtime));
    assert(!value.busy && value.status[PERSONAL_FAVORITES]==PERSONAL_FAILED);
    assert(value.favorites[RADIO_FM].count==1 && !app_runtime_storage_confirmed(&runtime,false));
}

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
    preferences_runner_init(&runner,initial,true);
    preference_start_ok=true;
    assert(preferences_runner_step(&runner,&runtime,initial,false,100)==APP_SAVE_UNCHANGED);
    (void)preferences_runner_step(&runner,&runtime,changed,false,200);
    changed.volume=31;
    (void)preferences_runner_step(&runner,&runtime,changed,false,500);
    (void)preferences_runner_step(&runner,&runtime,changed,false,2499);
    assert(preference_jobs==0);
    (void)preferences_runner_step(&runner,&runtime,changed,false,2500);
    assert(preference_jobs==1);
    (void)preferences_runner_step(&runner,&runtime,changed,false,2501);
    (void)preferences_runner_step(&runner,&runtime,changed,false,10000);
    assert(preference_jobs==1);
    preference_start_ok=false;
    changed.volume=32;
    resources_suspend(&resources);
    preferences_runner_final(&runner,&runtime,changed,1);
    assert(resources.slots[SERVICE_PREFERENCES].state==LEASE_UNCERTAIN);
    assert(!app_runtime_storage_confirmed(&runtime,preferences_runner_blocked(&runner)));
    assert(app_runtime_save_feedback(&runtime,false,true,false,true,false)==APP_SAVE_UNCONFIRMED);
    preferences_runner_drain(&runner,&runtime);
    assert(resources.slots[SERVICE_PREFERENCES].state==LEASE_UNCERTAIN);
    personal_transactions();
    puts("PASS: shared p10 lease, deferred edits and unconfirmed commits");
    return 0;
}
