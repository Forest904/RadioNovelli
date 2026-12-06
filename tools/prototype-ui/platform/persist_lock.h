#ifndef RADIO_PERSIST_LOCK_H
#define RADIO_PERSIST_LOCK_H

#include <errno.h>
#include <pthread.h>
#include <stdbool.h>
#include <sys/file.h>
#include <time.h>

/* A short wait is safe before any remount or publication. Never retry a
 * transaction after it has started: its commit state may be uncertain. */
static inline bool persist_lock_wait_mutex(pthread_mutex_t *mutex)
{
    for(unsigned attempt=0;attempt<50;++attempt) {
        int result=pthread_mutex_trylock(mutex);
        if(!result) return true;
        if(result!=EBUSY) return false;
        nanosleep(&(struct timespec){.tv_nsec=20000000},NULL);
    }
    return pthread_mutex_trylock(mutex)==0;
}

static inline bool persist_lock_wait_file(int fd)
{
    for(unsigned attempt=0;attempt<50;++attempt) {
        if(flock(fd,LOCK_EX|LOCK_NB)==0) return true;
        if(errno!=EWOULDBLOCK && errno!=EAGAIN && errno!=EINTR) return false;
        nanosleep(&(struct timespec){.tv_nsec=20000000},NULL);
    }
    return flock(fd,LOCK_EX|LOCK_NB)==0;
}

#endif
