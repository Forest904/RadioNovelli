#define _GNU_SOURCE
#include "src/platform/workers/thread_reap.h"
#include <assert.h>
#include <stdatomic.h>
#include <stdio.h>

typedef struct { atomic_bool release,exited; } worker_t;
static void *held(void *context)
{
    worker_t *w=context;
    while(!atomic_load(&w->release)) {
        const struct timespec delay={0,1000000}; nanosleep(&delay,NULL);
    }
    atomic_store(&w->exited,true);
    return NULL;
}
int main(void)
{
    worker_t worker={0};
    pthread_t thread;
    assert(!pthread_create(&thread,NULL,held,&worker));
    assert(!radio_thread_reap(thread,10));
    assert(!atomic_load(&worker.exited));
    atomic_store(&worker.release,true);
    assert(radio_thread_reap(thread,1000));
    assert(atomic_load(&worker.exited));
    puts("PASS: held worker remains owned until reaped");
    return 0;
}
