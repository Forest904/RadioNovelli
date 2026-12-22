#define _POSIX_C_SOURCE 200809L
#include "src/platform/storage/preferences_writer.h"
#include <assert.h>
#include <stdio.h>
#include <time.h>
#include <errno.h>
static atomic_bool entered,release_commit;
static unsigned begins,saves,ends;
static unsigned failure;
static bool fail_thread;
int __real_pthread_create(pthread_t *,const pthread_attr_t *,void *(*)(void *),void *);
int __wrap_pthread_create(pthread_t *thread,const pthread_attr_t *attr,void *(*fn)(void *),void *ctx)
{ return fail_thread?EAGAIN:__real_pthread_create(thread,attr,fn,ctx); }
static radio_preferences_t observed;
static void tick(void) { struct timespec t={0,1000000}; nanosleep(&t,NULL); }
bool radio_persist_begin(void)
{
    ++begins; atomic_store(&entered,true);
    while(!atomic_load(&release_commit)) tick();
    return failure!=1;
}
persist_record_result_t radio_preferences_save_main(const char *path,const radio_preferences_t *value)
{ (void)path; ++saves; observed=*value; return failure==2?PERSIST_RECORD_ABORTED:PERSIST_RECORD_SAVED; }
persist_record_result_t radio_preferences_save_eq(const char *path,const eq_preferences_t *value)
{ (void)path; observed.eq=*value; ++saves; return failure==4?PERSIST_RECORD_ABORTED:PERSIST_RECORD_SAVED; }
bool radio_persist_end(void) { ++ends; return failure!=3; }
void radio_persist_aborted(void) {}
void radio_persist_published(bool published) { (void)published; }
persist_result_t radio_persist_last_result(void)
{ return (persist_result_t){.phase=PERSIST_PHASE_READONLY,.commit_confirmed=failure!=2 && failure!=3 && !(failure==4 && ends==2),
    .release_confirmed=failure!=3}; }
int main(void)
{
    for(failure=0;failure<4;++failure) {
        preferences_writer_t w; preferences_writer_init(&w);
        radio_preferences_t input={.volume=37};
        begins=saves=ends=0;
        atomic_store(&entered,false); atomic_store(&release_commit,false);
        assert(preferences_writer_start(&w,&input,true,false));
        input.volume=99; /* UI changes while storage is blocked. */
        while(!atomic_load(&entered)) tick();
        for(unsigned i=0;i<10000;++i) {
            assert(!preferences_writer_poll(&w));
            assert(!preferences_writer_start(&w,&input,true,false));
        }
        atomic_store(&release_commit,true);
        preferences_writer_close(&w);
        assert(w.success==(failure==0) && w.blocked==(failure!=0));
        assert(begins==1 && saves==(failure!=1) && ends==(failure!=1));
        if(saves) assert(observed.volume==37);
        if(failure) {
            for(unsigned i=0;i<10000;++i) assert(!preferences_writer_start(&w,&input,true,false));
            assert(begins==1); /* No write storm, including uncertain commit. */
        } else {
            assert(preferences_writer_start(&w,&input,true,false));
            while(!preferences_writer_poll(&w)) tick();
            assert(observed.volume==99 && begins==2);
            fail_thread=true;
            input.volume=12;
            assert(!preferences_writer_start(&w,&input,true,false));
            assert(w.blocked && !w.success && !w.running && begins==2);
            fail_thread=false;
        }
        preferences_writer_close(&w); /* Idempotent shutdown. */
    }
    preferences_writer_t split;
    preferences_writer_init(&split);
    radio_preferences_t changed={.volume=40,.eq={.route=2}};
    begins=saves=ends=0;
    failure=4;
    assert(preferences_writer_start(&split,&changed,true,true));
    assert(!preferences_writer_close(&split));
    assert(begins==2 && saves==2 && ends==2);
    assert(split.main_committed && !split.eq_committed && split.blocked);
    preferences_writer_init(&split);
    failure=0;
    begins=saves=ends=0;
    assert(preferences_writer_start(&split,&changed,false,true));
    assert(preferences_writer_close(&split));
    assert(begins==1 && saves==1 && ends==1);
    assert(!split.main_committed && split.eq_committed && observed.eq.route==2);
    puts("PASS immutable snapshot, nonblocking polling, serialized commit, begin/save/end faults, no retry and join");
}
