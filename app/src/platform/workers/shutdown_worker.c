#define _GNU_SOURCE
#include "src/platform/workers/shutdown_worker.h"
#include <errno.h>

static void *run(void *context)
{
    shutdown_worker_t *worker=context;
    worker->result=worker->work(worker->context);
    atomic_store_explicit(&worker->done,true,memory_order_release);
    return NULL;
}
bool shutdown_worker_start(shutdown_worker_t *worker,shutdown_work_t work,void *context)
{
    if(!worker || !work || worker->started) return false;
    worker->work=work;
    worker->context=context;
    worker->result=false;
    atomic_store(&worker->done,false);
    if(pthread_create(&worker->thread,NULL,run,worker)) return false;
    worker->started=true;
    return true;
}
bool shutdown_worker_poll(shutdown_worker_t *worker,bool *result)
{
    if(!worker || !worker->started) return false;
    if(!worker->joined) {
        if(!atomic_load_explicit(&worker->done,memory_order_acquire)) return false;
        int rc=pthread_tryjoin_np(worker->thread,NULL);
        if(rc==EBUSY) return false;
        if(rc) return false;
        worker->joined=true;
    }
    if(result) *result=worker->result;
    return true;
}
