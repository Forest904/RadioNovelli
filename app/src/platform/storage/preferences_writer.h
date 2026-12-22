#ifndef RADIO_PREFERENCES_WRITER_H
#define RADIO_PREFERENCES_WRITER_H
#include "src/platform/storage/persistent_state.h"
#include <pthread.h>
#include <stdatomic.h>
typedef struct {
    pthread_t thread;
    atomic_bool done;
    bool running, blocked, success;
    bool save_main,save_eq,main_committed,eq_committed;
    radio_preferences_t snapshot;
    bool (*save)(const char *directory,const void *context);
    const void *context;
} preferences_writer_t;
void preferences_writer_init(preferences_writer_t *writer);
bool preferences_writer_start(preferences_writer_t *writer,const radio_preferences_t *value,
                              bool save_main,bool save_eq);
bool preferences_writer_start_job(preferences_writer_t *writer,
    bool (*save)(const char *directory,const void *context),const void *context);
bool preferences_writer_poll(preferences_writer_t *writer);
bool preferences_writer_close(preferences_writer_t *writer);
#endif
