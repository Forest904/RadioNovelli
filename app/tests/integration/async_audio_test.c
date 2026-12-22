#define _POSIX_C_SOURCE 200809L
#include "src/platform/audio/async_audio.h"
#include <assert.h>
#include <stdatomic.h>
#include <string.h>
#include <time.h>

typedef struct { audio_port_t port; atomic_bool entered, unblock; atomic_uint stops, controls, volume; } held_t;
static bool held_start(void *context,radio_source_t source,unsigned item,uint32_t id,uint32_t now)
{
    (void)source; (void)item; (void)id; (void)now;
    held_t *held=context;
    atomic_store(&held->entered,true);
    while(!atomic_load(&held->unblock)) {
        struct timespec pause={0,1000000}; nanosleep(&pause,NULL);
    }
    return true;
}
static bool held_stop(void *context,uint32_t id)
{ (void)id; atomic_fetch_add(&((held_t *)context)->stops,1); return true; }
static bool held_poll(void *context,uint32_t now,audio_result_t *result)
{ (void)context; (void)now; (void)result; return false; }
static bool held_controls(void *context,unsigned volume,bool muted)
{
    held_t *held=context; (void)muted;
    atomic_store(&held->volume,volume);
    unsigned attempt=atomic_fetch_add(&held->controls,1);
    if(!attempt) {
        assert(!held->port.stop(held->port.context,3)); /* Stop arrives before retry. */
        return false;
    }
    assert(atomic_load(&held->stops)==2);
    return true;
}
int main(void)
{
    held_t held={0};
    async_audio_t audio;
    assert(async_audio_start(&audio,(audio_port_t){.context=&held,.start=held_start,
        .stop=held_stop,.poll=held_poll}));
    audio_port_t port=async_audio_port(&audio);
    held.port=port;
    async_audio_bind_controls(&audio,held_controls,&held);
    assert(port.start(port.context,RADIO_FM,87500,1,10));
    for(unsigned n=0;n<1000 && !atomic_load(&held.entered);++n) {
        struct timespec pause={0,1000000}; nanosleep(&pause,NULL);
    }
    assert(atomic_load(&held.entered));
    /* The UI can read a snapshot even while the tuner worker is busy. */
    fm_rds_t tuner={.frequency=87600,.pi=0x5201,.sample_generation=2,.name="Radio Uno",.valid=true};
    radio_reception_t signal={.identity=87600},received;
    fm_rds_t snapshot;
    async_audio_bind_tuner(&audio,&tuner,&signal);
    async_audio_tuner_snapshot(&audio,&snapshot,&received);
    assert(!snapshot.valid);
    assert(async_audio_controls(&audio,10,false));
    assert(async_audio_controls(&audio,30,true));
    assert(!port.stop(port.context,2));
    audio_result_t result;
    assert(!port.poll(port.context,11,&result));
    atomic_store(&held.unblock,true);
    bool released=false;
    for(unsigned n=0;n<1000 && !released;++n) {
        released=port.poll(port.context,12+n,&result);
        if(!released) { struct timespec pause={0,1000000}; nanosleep(&pause,NULL); }
    }
    assert(released && result.request==2 && result.event==AUDIO_RELEASED);
    for(unsigned n=0;n<1000 && atomic_load(&held.controls)<2;++n) {
        struct timespec pause={0,1000000}; nanosleep(&pause,NULL);
    }
    assert(port.poll(port.context,20,&result) && result.request==3 && result.event==AUDIO_RELEASED);
    assert(atomic_load(&held.controls)==2 && atomic_load(&held.volume)==30);
    async_audio_tuner_snapshot(&audio,&snapshot,&received);
    assert(snapshot.valid && snapshot.pi==tuner.pi && snapshot.sample_generation==2 &&
           !strcmp(snapshot.name,"Radio Uno") && snapshot.frequency==received.identity);
    assert(!async_audio_controls_failed(&audio));
    assert(async_audio_close(&audio));
    assert(life_safe(&audio.release) && life_error(&audio.release).category==RADIO_OK);
    return 0;
}
