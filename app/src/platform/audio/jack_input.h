#ifndef RADIO_JACK_INPUT_H
#define RADIO_JACK_INPUT_H
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
typedef struct {
    pthread_t thread;
    atomic_int state; /* -1 unavailable, 0 removed, 1 inserted */
    atomic_bool stop;
    bool started;
} jack_input_t;
void jack_input_open(jack_input_t *,bool enabled);
bool jack_input_close(jack_input_t *);
#endif
