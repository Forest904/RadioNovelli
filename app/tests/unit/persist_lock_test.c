#include "src/platform/storage/persist_lock.h"
#include <assert.h>
#include <stdatomic.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

static atomic_bool held;
static void *hold_mutex(void *context)
{
    pthread_mutex_t *mutex=context;
    assert(!pthread_mutex_lock(mutex));
    atomic_store(&held,true);
    usleep(80000);
    assert(!pthread_mutex_unlock(mutex));
    return NULL;
}

int main(void)
{
    pthread_mutex_t mutex=PTHREAD_MUTEX_INITIALIZER;
    pthread_t owner;
    atomic_init(&held,false);
    assert(!pthread_create(&owner,NULL,hold_mutex,&mutex));
    while(!atomic_load(&held)) usleep(1000);
    assert(persist_lock_wait_mutex(&mutex));
    assert(!pthread_mutex_unlock(&mutex));
    assert(!pthread_join(owner,NULL));

    char name[]="/tmp/radio-persist-lock-XXXXXX";
    int fd=mkstemp(name);
    assert(fd>=0);
    int ready[2];
    assert(!pipe(ready));
    pid_t child=fork();
    assert(child>=0);
    if(!child) {
        close(ready[0]);
        int held=open(name,O_RDWR);
        assert(held>=0 && flock(held,LOCK_EX|LOCK_NB)==0);
        assert(write(ready[1],"1",1)==1);
        usleep(80000);
        close(held);
        _exit(0);
    }
    close(ready[1]);
    char marker;
    assert(read(ready[0],&marker,1)==1);
    assert(persist_lock_wait_file(fd));
    assert(flock(fd,LOCK_UN)==0);
    int status;
    assert(waitpid(child,&status,0)==child && WIFEXITED(status) && WEXITSTATUS(status)==0);
    assert(flock(fd,LOCK_EX|LOCK_NB)==0);
    int contender=open(name,O_RDWR);
    assert(contender>=0);
    assert(!persist_lock_wait_file(contender));
    close(contender);
    assert(flock(fd,LOCK_UN)==0);
    close(ready[0]); close(fd); unlink(name);
    puts("PASS transient contention and bounded refusal of a held file lock");
}
