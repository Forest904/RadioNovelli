#define _GNU_SOURCE
#include "src/platform/connected/connected_jobs.h"
#include "src/services/connected/web_directory_client.h"
#include "src/platform/storage/persist_file.h"
#include "src/platform/storage/persistent_state.h"
#include "src/platform/workers/thread_reap.h"
#include <cJSON.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <sys/random.h>
#include <sys/stat.h>
#include <spawn.h>
#include <unistd.h>

#define DIRECTORY "/persist/radio4g-data"
#define STAGED "/tmp/radio4g-connected-update.elf"
extern char **environ;

typedef struct { connected_runner_t *runner; size_t total; } update_progress_t;

static void update_progress(void *context,size_t bytes)
{
    update_progress_t *progress=context;
    pthread_mutex_lock(&progress->runner->lock);
    progress->runner->update.download_percent=(unsigned)((uint64_t)bytes*100/progress->total);
    pthread_mutex_unlock(&progress->runner->lock);
}

static bool download_release(const connected_config_t *cfg,const connected_release_t *release,connected_runner_t *runner)
{
    connected_artifact_t ref={.size=release->bytes};
    strcpy(ref.path,release->path); strcpy(ref.hash,release->sha256);
    if(!persist_has_space("/tmp",(uint64_t)ref.size+1048576)) return false;
    connected_reply_t reply={0};
    const atomic_bool *cancel=&runner->update_cancel;
    update_progress_t progress={runner,ref.size};
    bool ok=connected_artifact_progress(cfg,&ref,64u*1024*1024,cancel,&reply,update_progress,&progress) && reply.size>=52 &&
        !memcmp(reply.data,"\177ELF\1\1\1",7) && reply.data[18]==40 && reply.data[19]==0;
    char tmp[]=STAGED ".XXXXXX";
    int fd=ok?mkstemp(tmp):-1;
    ok=fd>=0 && persist_write_all(fd,reply.data,reply.size) && !fchmod(fd,0700) && !fsync(fd);
    if(fd>=0 && close(fd)) ok=false;
    if(ok) ok=!atomic_load(cancel) && !rename(tmp,STAGED);
    if(!ok && fd>=0) unlink(tmp);
    connected_reply_close(&reply); return ok;
}
static void publish(connected_runner_t *r,connected_catalog_t *c)
{
    pthread_mutex_lock(&r->lock);
    connected_catalog_t *old=r->ready;
    r->ready=c;
    pthread_mutex_unlock(&r->lock);
    connected_catalog_free(old);
}
static bool save(connected_catalog_t *c,const char *path)
{
    if(!radio_persist_begin()) return false;
    char tmp[256]; snprintf(tmp,sizeof(tmp),"%s.new",path);
    int fd=open(tmp,O_WRONLY|O_TRUNC|O_CREAT|O_NOFOLLOW|O_CLOEXEC,0600);
    bool ok=fd>=0 && connected_catalog_write(c,fd) && !fsync(fd);
    if(fd>=0 && close(fd)) ok=false;
    if(ok) {
        char previous[256],previous_new[256];
        snprintf(previous,sizeof(previous),"%s.previous",path);
        snprintf(previous_new,sizeof(previous_new),"%s.previous.new",path);
        unlink(previous_new);
        if(!link(path,previous_new)) ok=!rename(previous_new,previous);
        else if(errno!=ENOENT) ok=false;
    }
    bool published=ok && !rename(tmp,path);
    if(published) {
        ok=persist_sync_directory(DIRECTORY);
        radio_persist_published(ok);
    } else {
        unlink(tmp);
        radio_persist_aborted();
        ok=false;
    }
    bool ended=radio_persist_end();
    return ended && ok && persist_result_success(radio_persist_last_result());
}
static bool directory_same_page(const web_directory_query_t *a,const web_directory_query_t *b)
{
    if(a->popular!=b->popular || strcmp(a->cursor,b->cursor)) return false;
    for(unsigned i=0;i<WEB_FILTER_COUNT;++i)
        if(strcmp(a->filter[i],b->filter[i])) return false;
    return true;
}

static bool same_catalog_offer(const connected_offer_t *a,const connected_offer_t *b)
{
    return !strcmp(a->fm.hash,b->fm.hash) && !strcmp(a->web.hash,b->web.hash);
}

void connected_catalog_schedule_locked(connected_runner_t *r,const connected_offer_t *offer)
{
    if(!r->catalog_started || (!offer->fm.size && !offer->web.size)) return;
    if(r->catalog_generation && same_catalog_offer(&r->catalog_offer,offer) && !r->catalog_failed) return;
    ++r->catalog_generation;
    r->catalog_offer=*offer;
    r->catalog_pending=true;
    r->catalog_failed=false;
    atomic_store(&r->catalog_cancel,true);
    pthread_cond_signal(&r->catalog_changed);
}

static void *catalog_work(void *context)
{
    connected_runner_t *r=context;
    connected_config_t cfg;
    if(!connected_config_read(DIRECTORY "/connected.json",&cfg)) return NULL;
    const char *path=cfg.staging?DIRECTORY "/catalog-staging.v1":DIRECTORY "/catalog-production.v1";
    char previous[256]; snprintf(previous,sizeof(previous),"%s.previous",path);
    const char *copies[]={path,previous};
    for(unsigned i=0;i<2;++i) {
        int fd=open(copies[i],O_RDONLY|O_CLOEXEC|O_NOFOLLOW);
        if(fd>=0) {
            connected_catalog_t *c=connected_catalog_read(fd);
            close(fd);
            if(c) { publish(r,c); break; }
        }
    }
    unsigned failures=0;
    uint64_t previous_generation=0;
    time_t due=0;
    pthread_mutex_lock(&r->lock);
    while(!atomic_load(&r->closing)) {
        if(!r->online || !r->catalog_pending) {
            pthread_cond_wait(&r->catalog_changed,&r->lock); continue;
        }
        uint64_t generation=r->catalog_generation;
        if(generation!=previous_generation) { failures=0; due=0; previous_generation=generation; }
        struct timespec now; clock_gettime(CLOCK_MONOTONIC,&now);
        if(due>now.tv_sec) {
            pthread_cond_timedwait(&r->catalog_changed,&r->lock,&(struct timespec){.tv_sec=due});
            continue;
        }
        connected_offer_t offer=r->catalog_offer;
        r->catalog_pending=false;
        r->catalog_busy=true;
        atomic_store(&r->catalog_cancel,false);
        pthread_mutex_unlock(&r->lock);
        connected_catalog_t *catalog=connected_catalog_fetch(&cfg,&offer,&r->catalog_cancel);
        bool cancelled=atomic_load(&r->catalog_cancel);
        bool fetched=catalog!=NULL;
        bool saved=fetched && !cancelled && save(catalog,path);
        bool retry_storage=fetched && !cancelled && !saved &&
            radio_persist_last_result().error==PERSIST_ERROR_LOCK;
        if(!saved) connected_catalog_free(catalog);
        pthread_mutex_lock(&r->lock);
        r->catalog_busy=false;
        if(generation==r->catalog_generation) {
            if(saved) {
                connected_catalog_t *old=r->ready;
                r->ready=catalog;
                connected_catalog_free(old);
                r->catalog_failed=false;
            } else if(!atomic_load(&r->closing)) {
                if(!r->online || cancelled) r->catalog_pending=true;
                else {
                    r->catalog_failed=true;
                    if(cfg.diagnostics && r->catalog_failures<100) ++r->catalog_failures;
                    /* Only a failed fetch or pre-transaction contention is
                     * eligible for automatic retry. A commit fault waits for
                     * a new offer or an explicit synchronization. */
                    if(!fetched || retry_storage) {
                        r->catalog_pending=true;
                        clock_gettime(CLOCK_MONOTONIC,&now);
                        due=now.tv_sec+(15u<<failures);
                        if(failures<6) ++failures;
                    }
                }
            }
        } else if(saved) {
            connected_catalog_free(catalog);
        }
    }
    pthread_mutex_unlock(&r->lock);
    explicit_bzero(&cfg,sizeof(cfg));
    return NULL;
}

static void *directory_work(void *context)
{
    connected_runner_t *r=context;
    connected_config_t cfg;
    if(!connected_config_read(DIRECTORY "/connected.json",&cfg)) return NULL;
    web_directory_page_t *directory_cache=calloc(4,sizeof(*directory_cache));
    unsigned directory_cache_next=0;
    pthread_mutex_lock(&r->lock);
    while(!atomic_load(&r->closing)) {
        if(r->directory_pending) {
            web_directory_page_t page={.query=r->directory_query};
            unsigned generation=r->directory_generation;
            bool online=r->online;
            r->directory_pending=false;
            atomic_store(&r->directory_cancel,!online);
            pthread_mutex_unlock(&r->lock);
            bool fetched=online && web_directory_fetch(&cfg,&r->directory_cancel,&page);
            if(fetched && page.status==WEB_DIRECTORY_READY && directory_cache) {
                unsigned index=directory_cache_next++%4;
                for(unsigned i=0;i<4;++i)
                    if(directory_cache[i].status==WEB_DIRECTORY_READY &&
                       directory_same_page(&directory_cache[i].query,&page.query)) { index=i; break; }
                directory_cache[index]=page;
            }
            if(!fetched) {
                web_directory_query_t query=page.query;
                page=(web_directory_page_t){.query=query,.status=WEB_DIRECTORY_UNAVAILABLE};
                for(unsigned i=0;directory_cache && i<4;++i)
                    if(directory_cache[i].status==WEB_DIRECTORY_READY &&
                       directory_same_page(&directory_cache[i].query,&query)) {
                        page=directory_cache[i]; page.query=query; page.status=WEB_DIRECTORY_UNAVAILABLE; break;
                    }
            }
            pthread_mutex_lock(&r->lock);
            if(generation==r->directory_generation) {
                r->directory_page=page;
                r->directory_ready=true;
            }
            continue;
        }
        pthread_cond_wait(&r->directory_changed,&r->lock);
    }
    pthread_mutex_unlock(&r->lock);
    free(directory_cache);
    explicit_bzero(&cfg,sizeof(cfg)); return NULL;
}

static void *music_work(void *context)
{
    connected_runner_t *r=context;
    connected_config_t cfg;
    if(!connected_config_read(DIRECTORY "/connected.json",&cfg)) return NULL;
    unsigned observed_generation=0;
    time_t clip_deadline=0;
    pthread_mutex_lock(&r->lock);
    while(!atomic_load(&r->closing)) {
        struct timespec now; clock_gettime(CLOCK_MONOTONIC,&now);
        if(r->recognizing) {
            if(observed_generation!=r->music_generation) {
                observed_generation=r->music_generation; clip_deadline=now.tv_sec+25;
            }
            unsigned char *wav=malloc(MUSIC_WAV_BYTES);
            if(!wav || now.tv_sec>=clip_deadline || !r->online) {
                free(wav); r->recognizing=false; music_clip_cancel();
                strcpy(r->music_result,r->online?"Audio non disponibile":"Rete assente"); continue;
            }
            if(music_clip_take(wav)) {
                unsigned generation=r->music_generation;
                pthread_mutex_unlock(&r->lock);
                connected_reply_t reply={0};
                bool ok=connected_post(&cfg,"/api/v1/music/recognize","audio/wav",wav,MUSIC_WAV_BYTES,
                                       &r->cancel_music,&reply);
                explicit_bzero(wav,MUSIC_WAV_BYTES); free(wav);
                fprintf(stderr,"MUSIC_RECOGNIZE_RESULT generation=%u transport_ok=%u http=%ld\n",
                        generation,ok,(long)reply.status);
                char result[512]="Servizio non disponibile",query[256]="";
                if(ok && reply.status==204) result[0]=0;
                else if(ok && reply.status==200) {
                    cJSON *song=cJSON_Parse((const char *)reply.data);
                    const char *title=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(song,"title"));
                    const char *artist=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(song,"artist"));
                    const char *album=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(song,"album"));
                    if(title && !*title) title=NULL;
                    if(artist && !*artist) artist=NULL;
                    if(title || artist) {
                        snprintf(result,sizeof(result),"%s%s%s%s%s",title?title:"",
                            title && artist?" · ":"",artist?artist:"",album?" · ":"",album?album:"");
                        music_search_query(query,sizeof(query),title,artist);
                    }
                    cJSON_Delete(song);
                } else if(reply.status==429) strcpy(result,"Servizio occupato");
                else if(reply.status==401) strcpy(result,"Credenziale non valida");
                else if(reply.status==400 || reply.status==413 || reply.status==415) strcpy(result,"Formato audio non valido");
                connected_reply_close(&reply); pthread_mutex_lock(&r->lock);
                if(r->music_generation==generation) {
                    r->recognizing=false; strcpy(r->music_result,result); strcpy(r->music_query,query);
                }
                continue;
            }
            free(wav);
            pthread_cond_timedwait(&r->music_changed,&r->lock,&(struct timespec){.tv_sec=now.tv_sec+1});
            continue;
        }
        pthread_cond_wait(&r->music_changed,&r->lock);
    }
    pthread_mutex_unlock(&r->lock);
    explicit_bzero(&cfg,sizeof(cfg)); return NULL;
}

static void *update_work(void *context)
{
    connected_runner_t *r=context;
    connected_config_t cfg;
    if(!connected_config_read(DIRECTORY "/connected.json",&cfg)) return NULL;
    pthread_mutex_lock(&r->lock);
    while(!atomic_load(&r->closing)) {
        struct timespec now; clock_gettime(CLOCK_MONOTONIC,&now);
        if(r->installer>0) {
            pid_t done=waitpid(r->installer,NULL,WNOHANG);
            if(!done || (done<0 && errno==EINTR)) {
                pthread_cond_timedwait(&r->update_changed,&r->lock,&(struct timespec){.tv_sec=now.tv_sec+1});
                continue;
            }
            r->installer=0;
            r->update.busy=false;
            r->update.installing=false;
            strcpy(r->update.notice,"Installazione non riuscita");
        }
        if(r->update_queued && (!r->update.installing || r->install_screen_ready)) {
            update_action_t action=r->update_action;
            r->update_queued=false;
            connected_release_t offered=r->update_offer;
            bool online=r->online;
            char attempt[33];
            strcpy(attempt,r->update_attempt);
            atomic_store(&r->update_cancel,!online);
            pthread_mutex_unlock(&r->lock);
            bool ok=false;
            pid_t installer=0;
            if(action==UPDATE_DOWNLOAD) {
                ok=online && download_release(&cfg,&offered,r);
                attempt[0]=0;
                unsigned char random[16];
                if(ok && getrandom(random,sizeof(random),0)==sizeof(random)) {
                    for(unsigned i=0;i<sizeof(random);++i)
                        snprintf(attempt+2*i,3,"%02x",(unsigned)random[i]);
                    if(!connected_ota_record(attempt,offered.version))
                        fprintf(stderr,"OTA_EVENT downloaded journal=failed\n");
                }
            } else {
                char *args[]={"radio4g-ui","--install-release",offered.sha256,
                    attempt[0]?attempt:NULL,offered.version,NULL};
                ok=posix_spawn(&installer,"/proc/self/exe",NULL,NULL,args,environ)==0;
            }
            pthread_mutex_lock(&r->lock);
            if(action==UPDATE_DOWNLOAD && ok) {
                strcpy(r->staged_hash,offered.sha256);
                strcpy(r->update_attempt,attempt);
                strcpy(r->downloaded_version,offered.version);
                ++r->downloaded_generation;
                pthread_cond_signal(&r->changed);
            }
            if(action==UPDATE_INSTALL && ok) r->installer=installer;
            else { r->update.busy=false; r->update.installing=false; }
            strcpy(r->update.notice,ok?(action==UPDATE_DOWNLOAD?"Scaricato e verificato":"Installazione in corso"):
                (action==UPDATE_DOWNLOAD?"Download non riuscito":"Installazione non riuscita"));
            continue;
        }
        pthread_cond_wait(&r->update_changed,&r->lock);
    }
    pthread_mutex_unlock(&r->lock);
    explicit_bzero(&cfg,sizeof(cfg)); return NULL;
}

static bool start_job(pthread_t *thread,pthread_cond_t *cond,void *(*work)(void *),
                      connected_runner_t *r)
{
    pthread_condattr_t attr;
    if(pthread_condattr_init(&attr)) return false;
    int rc=pthread_condattr_setclock(&attr,CLOCK_MONOTONIC);
    if(!rc) rc=pthread_cond_init(cond,&attr);
    pthread_condattr_destroy(&attr);
    if(rc) return false;
    if(!pthread_create(thread,NULL,work,r)) return true;
    pthread_cond_destroy(cond); return false;
}
void connected_jobs_start(connected_runner_t *r)
{
    atomic_init(&r->catalog_cancel,true);
    atomic_init(&r->directory_cancel,true);
    atomic_init(&r->update_cancel,true);
    r->catalog_started=start_job(&r->catalog_thread,&r->catalog_changed,catalog_work,r);
    r->directory_started=start_job(&r->directory_thread,&r->directory_changed,directory_work,r);
    r->music_started=start_job(&r->music_thread,&r->music_changed,music_work,r);
    r->update_started=start_job(&r->update_thread,&r->update_changed,update_work,r);
}
void connected_jobs_network_locked(connected_runner_t *r,bool online)
{
    if(!online) {
        atomic_store(&r->catalog_cancel,true);
        atomic_store(&r->directory_cancel,true);
        atomic_store(&r->update_cancel,true);
        atomic_store(&r->cancel_music,true);
        if(r->recognizing) {
            ++r->music_generation;
            music_clip_cancel(); r->recognizing=false;
            strcpy(r->music_result,"Rete assente"); r->music_query[0]=0;
        }
    }
    if(r->catalog_started) pthread_cond_signal(&r->catalog_changed);
    if(r->directory_started) pthread_cond_signal(&r->directory_changed);
    if(r->music_started) pthread_cond_signal(&r->music_changed);
    if(r->update_started) pthread_cond_signal(&r->update_changed);
}
static bool close_job(bool *started,pthread_t thread,pthread_cond_t *condition)
{
    if(!*started) return true;
    if(!radio_thread_reap(thread,35000)) return false;
    pthread_cond_destroy(condition);
    *started=false; return true;
}
bool connected_jobs_close(connected_runner_t *r)
{
    bool catalog=close_job(&r->catalog_started,r->catalog_thread,&r->catalog_changed);
    bool directory=close_job(&r->directory_started,r->directory_thread,&r->directory_changed);
    bool music=close_job(&r->music_started,r->music_thread,&r->music_changed);
    bool update=close_job(&r->update_started,r->update_thread,&r->update_changed);
    return catalog && directory && music && update;
}
