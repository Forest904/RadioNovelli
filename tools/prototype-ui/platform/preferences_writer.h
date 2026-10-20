#ifndef RADIO_PREFERENCES_WRITER_H
#define RADIO_PREFERENCES_WRITER_H
#include "platform/persistent_state.h"
#include <pthread.h>
#include <stdatomic.h>
typedef struct {
    pthread_t thread;
    atomic_bool done;
    bool running, blocked, success;
    radio_preferences_t snapshot;
} preferences_writer_t;
void preferences_writer_init(preferences_writer_t *writer);
bool preferences_writer_start(preferences_writer_t *writer,const radio_preferences_t *value);
bool preferences_writer_poll(preferences_writer_t *writer);
void preferences_writer_close(preferences_writer_t *writer);
#endif
