#ifndef RADIO_ASYNC_AUDIO_H
#define RADIO_ASYNC_AUDIO_H
#include "src/core/player/player.h"
#include "src/services/radio/fm_rds.h"
#include <pthread.h>
#include "src/application/lifecycle/lifecycle.h"

enum { ASYNC_AUDIO_CAPACITY=64 };
typedef struct {
    bool stop;
    radio_source_t source;
    unsigned item;
    uint32_t request, now;
} async_audio_command_t;
typedef struct {
    pthread_mutex_t mutex;
    pthread_cond_t wake;
    pthread_t thread;
    life_operation_t release;
    audio_port_t upstream;
    async_audio_command_t commands[ASYNC_AUDIO_CAPACITY];
    audio_result_t results[ASYNC_AUDIO_CAPACITY];
    unsigned command_head, command_count, result_head, result_count;
    unsigned fm_frequency;
    const fm_rds_t *tuner_rds;
    const radio_reception_t *tuner_reception;
    fm_rds_t published_rds;
    radio_reception_t published_reception;
    uint32_t clock_ms;
    bool started, closing, stop_pending;
    uint32_t stop_request;
    bool controls_pending, controls_set, controls_failed, muted;
    unsigned volume;
    bool (*set_controls)(void *,unsigned,bool);
    void *controls_context;
} async_audio_t;

bool async_audio_start(async_audio_t *audio,audio_port_t upstream);
audio_port_t async_audio_port(async_audio_t *audio);
void async_audio_bind_tuner(async_audio_t *audio,const fm_rds_t *rds,const radio_reception_t *reception);
void async_audio_tuner_snapshot(async_audio_t *audio,fm_rds_t *rds,radio_reception_t *reception);
void async_audio_bind_controls(async_audio_t *audio,bool (*set)(void *,unsigned,bool),
                               void *context);
bool async_audio_controls(async_audio_t *audio,unsigned volume,bool muted);
bool async_audio_controls_failed(async_audio_t *audio);
/* Only after the UI has stopped polling and before upstream teardown. */
bool async_audio_close(async_audio_t *audio);
#endif
