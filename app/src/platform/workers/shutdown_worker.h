#ifndef RADIO_PLATFORM_SHUTDOWN_WORKER_H
#define RADIO_PLATFORM_SHUTDOWN_WORKER_H
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>

typedef bool (*shutdown_work_t)(void *);
typedef struct {
    pthread_t thread;
    atomic_bool done;
    shutdown_work_t work;
    void *context;
    bool started,joined,result;
} shutdown_worker_t;

bool shutdown_worker_start(shutdown_worker_t *,shutdown_work_t,void *);
/* A false result leaves the thread and its context owned by the caller. */
bool shutdown_worker_poll(shutdown_worker_t *,bool *result);
#endif
