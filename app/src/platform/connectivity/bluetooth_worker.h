#ifndef RADIO_BLUETOOTH_WORKER_H
#define RADIO_BLUETOOTH_WORKER_H
#include "src/core/connectivity/bluetooth.h"
#include <pthread.h>

struct bluetooth {
    bt_state_t state, published;
    bt_io_t io;
    pthread_t thread;
    pthread_mutex_t mutex;
    atomic_bool cancel,stop;
    bool started,queued,active;
    bt_action_t action;
    char target[128];
};
#endif
