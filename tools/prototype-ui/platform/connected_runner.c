#define _GNU_SOURCE
#include "platform/connected_runner.h"
#include "services/web_directory_client.h"
#include "services/support_report.h"
#include "platform/persist_file.h"
#include "platform/persistent_state.h"
#include "platform/thread_reap.h"
#include "platform/child_reap.h"
#include <fcntl.h>
#include <cJSON.h>
#include <openssl/sha.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/random.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <spawn.h>
#include <errno.h>
#include <time.h>
#include <unistd.h>

#define DIRECTORY "/persist/radio4g-data"
#define STAGED "/tmp/radio4g-connected-update.elf"
extern char **environ;
static void read_previous_version(char version[80])
{
    char root[192]="/persist/app";
    FILE *marker=fopen("/run/radio4g-app-root","r");
    if(marker) {
        bool read_ok=fgets(root,sizeof(root),marker)!=NULL;
        fclose(marker);
        if(!read_ok) return;
        root[strcspn(root,"\r\n")]=0;
        const char *leaf=strchr(root+17,'/');
        if((strncmp(root,"/persist/bundles/p4-",20) && strncmp(root,"/persist/bundles/camera-",24)) ||
           !leaf || strcmp(leaf,"/app")) return;
    }
    char link[256],target[74],exe[320];
    snprintf(link,sizeof(link),"%s/previous",root);
    ssize_t n=readlink(link,target,sizeof(target));
    if(n!=73 || memcmp(target,"releases/",9)) return;
    target[n]=0;
    if(strspn(target+9,"0123456789abcdef")!=64) return;
    snprintf(exe,sizeof(exe),"%s/%s/radio4g-ui",root,target);
    struct stat old,current;
    if(stat(exe,&old) || stat("/proc/self/exe",&current) || !S_ISREG(old.st_mode) ||
       (old.st_dev==current.st_dev && old.st_ino==current.st_ino)) return;
    int fd[2];
    if(pipe2(fd,O_CLOEXEC|O_NONBLOCK)) return;
    posix_spawn_file_actions_t actions;
    int error=posix_spawn_file_actions_init(&actions);
    pid_t child=0;
    if(!error) {
        error=posix_spawn_file_actions_adddup2(&actions,fd[1],STDOUT_FILENO);
        char *args[]={exe,"--version",NULL};
        if(!error) error=posix_spawn(&child,exe,&actions,NULL,args,environ);
        posix_spawn_file_actions_destroy(&actions);
    }
    close(fd[1]);
    if(!error) {
        int status;
        pid_t result=0;
        for(unsigned i=0;i<100 && !result;++i) {
            do { result=waitpid(child,&status,WNOHANG); } while(result<0 && errno==EINTR);
            if(!result) nanosleep(&(struct timespec){.tv_nsec=10000000},NULL);
        }
        if(!result) {
            (void)child_reap(&child,false,100,200);
        } else if(result==child && WIFEXITED(status) && !WEXITSTATUS(status)) {
            char value[81];
            n=read(fd[0],value,sizeof(value));
            if(n>1 && n<=80 && value[n-1]=='\n') {
                value[n-1]=0;
                if(strspn(value,"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.-")==(size_t)n-1)
                    strcpy(version,value);
            }
        }
    }
    close(fd[0]);
}
static bool download_release(const connected_config_t *cfg,const connected_release_t *release,atomic_bool *cancel)
{
    connected_artifact_t ref={.size=release->bytes};
    strcpy(ref.path,release->path); strcpy(ref.hash,release->sha256);
    if(!persist_has_space("/tmp",(uint64_t)ref.size+1048576)) return false;
    connected_reply_t reply={0};
    bool ok=connected_artifact(cfg,&ref,64u*1024*1024,cancel,&reply) && reply.size>=52 &&
        !memcmp(reply.data,"\177ELF\1\1\1",7) && reply.data[18]==40 && reply.data[19]==0;
    char tmp[]=STAGED ".XXXXXX";
    int fd=ok?mkstemp(tmp):-1;
    ok=fd>=0 && persist_write_all(fd,reply.data,reply.size) && !fchmod(fd,0700) && !fsync(fd);
    if(fd>=0 && close(fd)) ok=false;
    if(ok) ok=!atomic_load(cancel) && !rename(tmp,STAGED);
    if(!ok && fd>=0) unlink(tmp);
    connected_reply_close(&reply); return ok;
}
int connected_install_staged(const char *hash)
{
    if(strlen(hash)!=64 || strspn(hash,"0123456789abcdef")!=64) return 2;
    pid_t manager;
    char *args[]={"radio4g-app","update",STAGED,(char *)hash,NULL};
    if(posix_spawn(&manager,"/usr/bin/radio4g-app",NULL,NULL,args,environ)) return 1;
    int status; pid_t waited;
    do { waited=waitpid(manager,&status,0); } while(waited<0 && errno==EINTR);
    if(waited!=manager || !WIFEXITED(status) || WEXITSTATUS(status)) return 1;
    execl("/usr/bin/radio4g-app","radio4g-app","start",(char *)NULL); return 1;
}
static unsigned jitter(void)
{
    unsigned n=0;
    if(getrandom(&n,sizeof(n),GRND_NONBLOCK)!=(ssize_t)sizeof(n)) n=(unsigned)time(NULL);
    return n%16;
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
    if(ok) ok=!rename(tmp,path);
    if(ok) {
        ok=persist_sync_directory(DIRECTORY);
        radio_persist_published(ok);
    } else unlink(tmp);
    return radio_persist_end() && ok;
}
static bool directory_same_page(const web_directory_query_t *a,const web_directory_query_t *b)
{
    if(a->popular!=b->popular || strcmp(a->cursor,b->cursor)) return false;
    for(unsigned i=0;i<WEB_FILTER_COUNT;++i)
        if(strcmp(a->filter[i],b->filter[i])) return false;
    return true;
}
static void *work(void *context)
{
    connected_runner_t *r=context;
    char previous_app[80]="";
    read_previous_version(previous_app);
    pthread_mutex_lock(&r->lock);
    strcpy(r->update.previous,previous_app);
    pthread_mutex_unlock(&r->lock);
    connected_config_t cfg;
    if(!connected_config_read(DIRECTORY "/connected.json",&cfg)) return NULL;
    pthread_mutex_lock(&r->lock); r->configured=true; pthread_mutex_unlock(&r->lock);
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
    char etag[80]="", pending_download[sizeof(r->release.version)]="";
    unsigned failures=0;
    time_t next=0,retry_floor=0,diagnostic_due=0,download_report_due=0;
    unsigned observed_generation=0;
    time_t clip_deadline=0;
    web_directory_page_t *directory_cache=calloc(4,sizeof(*directory_cache));
    unsigned directory_cache_next=0;
    pthread_mutex_lock(&r->lock);
    while(!atomic_load(&r->closing)) {
        struct timespec now; clock_gettime(CLOCK_MONOTONIC,&now);
        time_t due=r->pending?retry_floor:next;
        bool diagnostics=cfg.diagnostics && (r->errors || r->catalog_failures);
        if(r->directory_pending && !r->update_queued && !r->recognizing) {
            web_directory_page_t page={.query=r->directory_query};
            unsigned generation=r->directory_generation;
            bool online=r->online;
            r->directory_pending=false;
            pthread_mutex_unlock(&r->lock);
            bool fetched=online && web_directory_fetch(&cfg,&r->closing,&page);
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
                char result[512]="Servizio non disponibile",query[256]="";
                if(ok && reply.status==204) result[0]=0;
                else if(ok && reply.status==200) {
                    cJSON *song=cJSON_Parse((const char *)reply.data);
                    const char *title=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(song,"title"));
                    const char *artist=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(song,"artist"));
                    const char *album=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(song,"album"));
                    const cJSON *action=cJSON_GetObjectItemCaseSensitive(song,"action");
                    const char *type=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(action,"type"));
                    const char *q=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(action,"query"));
                    if(title && artist) {
                        snprintf(result,sizeof(result),"%s · %s%s%s",title,artist,album?" · ":"",album?album:"");
                        if(q && type && !strcmp(type,"youtube_search") && strlen(q)<sizeof(query)) strcpy(query,q);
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
            pthread_cond_timedwait(&r->changed,&r->lock,&(struct timespec){.tv_sec=now.tv_sec+1});
            continue;
        }
        if(diagnostics && diagnostic_due<due) due=diagnostic_due;
        if(pending_download[0] && download_report_due<due) due=download_report_due;
        if(r->installer>0) {
            pid_t done=waitpid(r->installer,NULL,WNOHANG);
            if(!done || (done<0 && errno==EINTR)) {
                pthread_cond_timedwait(&r->changed,&r->lock,&(struct timespec){.tv_sec=now.tv_sec+1});
                continue;
            }
            r->installer=0;
            r->update.busy=false;
            strcpy(r->update.notice,"Installazione non riuscita");
        }
        if(r->update_queued) {
            update_action_t action=r->update_action;
            r->update_queued=false;
            connected_release_t offered=r->release;
            pthread_mutex_unlock(&r->lock);
            bool ok=false;
            pid_t installer=0;
            if(action==UPDATE_DOWNLOAD) {
                ok=download_release(&cfg,&offered,&r->closing);
                if(ok) {
                    strcpy(pending_download,offered.version);
                    download_report_due=0;
                    if(connected_device_status(&cfg,pending_download,&r->closing)) pending_download[0]=0;
                    else {
                        clock_gettime(CLOCK_MONOTONIC,&now);
                        download_report_due=now.tv_sec+60;
                    }
                }
            } else {
                char *args[]={"radio4g-ui","--install-release",offered.sha256,NULL};
                ok=posix_spawn(&installer,"/proc/self/exe",NULL,NULL,args,environ)==0;
            }
            pthread_mutex_lock(&r->lock);
            if(action==UPDATE_DOWNLOAD && ok) strcpy(r->staged_hash,offered.sha256);
            if(action==UPDATE_INSTALL && ok) r->installer=installer;
            else r->update.busy=false;
            strcpy(r->update.notice,ok?(action==UPDATE_DOWNLOAD?"Scaricato e verificato":"Installazione in corso"):
                (action==UPDATE_DOWNLOAD?"Download non riuscito":"Installazione non riuscita"));
            continue;
        }
        if(!r->online || now.tv_sec<due) {
            if(!r->online) pthread_cond_wait(&r->changed,&r->lock);
            else pthread_cond_timedwait(&r->changed,&r->lock,&(struct timespec){.tv_sec=due});
            continue;
        }
        if(diagnostics && now.tv_sec>=diagnostic_due) {
            unsigned errors=r->errors,failed=r->catalog_failures;
            pthread_mutex_unlock(&r->lock);
            char body[80];
            if(errors && failed) snprintf(body,sizeof(body),"{\"error\":%u,\"catalog_failed\":%u}",errors,failed);
            else snprintf(body,sizeof(body),"{\"%s\":%u}",errors?"error":"catalog_failed",errors?errors:failed);
            connected_reply_t receipt={0};
            bool sent=connected_post(&cfg,"/api/v1/diagnostics","application/json",body,strlen(body),
                                     &r->closing,&receipt) && receipt.status==204;
            diagnostic_due=now.tv_sec+(receipt.retry_after>900?receipt.retry_after:900);
            connected_reply_close(&receipt);
            pthread_mutex_lock(&r->lock);
            if(sent) { r->errors-=errors; r->catalog_failures-=failed; }
            continue;
        }
        if(pending_download[0] && now.tv_sec>=download_report_due) {
            pthread_mutex_unlock(&r->lock);
            if(connected_device_status(&cfg,pending_download,&r->closing)) pending_download[0]=0;
            clock_gettime(CLOCK_MONOTONIC,&now);
            download_report_due=now.tv_sec+60;
            pthread_mutex_lock(&r->lock);
            continue;
        }
        r->pending=false;
        r->update.checking=true;
        pthread_mutex_unlock(&r->lock);
        connected_offer_t offer;
        connected_reply_t response={0};
        bool ok=connected_sync(&cfg,etag,&r->closing,&offer,&response);
        if(ok && !atomic_load(&r->closing) &&
           connected_device_status(&cfg,pending_download,&r->closing)) pending_download[0]=0;
        if(ok && response.status==200) {
            connected_release_t release={0};
            if(offer.release.size) ok=connected_release_offer(&cfg,&offer,&r->closing,&release);
            if(offer.fm.size || offer.web.size) {
                connected_catalog_t *catalog=connected_catalog_fetch(&cfg,&offer,&r->closing);
                if(catalog && !atomic_load(&r->closing) && save(catalog,path)) publish(r,catalog);
                else {
                    connected_catalog_free(catalog); ok=false;
                    pthread_mutex_lock(&r->lock);
                    if(cfg.diagnostics && r->catalog_failures<100) ++r->catalog_failures;
                    pthread_mutex_unlock(&r->lock);
                }
            }
            if(ok) {
                strcpy(etag,response.etag);
                pthread_mutex_lock(&r->lock);
                if(strcmp(r->release.sha256,release.sha256))
                    r->update.notice[0]=0;
                r->release=release;
                pthread_mutex_unlock(&r->lock);
            }
        }
        clock_gettime(CLOCK_MONOTONIC,&now);
        if(ok) { failures=0; retry_floor=0; next=now.tv_sec+21600; }
        else {
            unsigned delay=(15u<<failures)+jitter();
            if(failures<6) ++failures;
            if(delay<response.retry_after) delay=response.retry_after;
            retry_floor=next=now.tv_sec+delay;
        }
        connected_reply_close(&response);
        pthread_mutex_lock(&r->lock);
        r->update.checking=false;
        r->update.checked=ok;
        r->update.check_failed=!ok;
    }
    pthread_mutex_unlock(&r->lock);
    free(directory_cache);
    explicit_bzero(&cfg,sizeof(cfg)); return NULL;
}
void connected_runner_error(connected_runner_t *r)
{
    if(!r->started) return;
    pthread_mutex_lock(&r->lock);
    if(r->errors<100) ++r->errors;
    pthread_cond_signal(&r->changed);
    pthread_mutex_unlock(&r->lock);
}
bool connected_update_request(void *context,update_action_t action,const char *version)
{
    connected_runner_t *r=context;
    if(!r->started) return false;
    pthread_mutex_lock(&r->lock);
    bool ok=r->configured && !atomic_load(&r->closing) && !r->update.busy && !r->update.checking;
    if(action==UPDATE_CHECK) {
        ok=ok && r->online;
        if(ok) {
            r->pending=true;
            r->update.notice[0]=0;
        }
    } else {
        bool staged=r->release.sha256[0] && !strcmp(r->staged_hash,r->release.sha256);
        ok=ok && !r->pending && !r->update.check_failed && r->release.version[0] &&
            !strcmp(r->release.version,version) &&
            ((action==UPDATE_DOWNLOAD && r->online && !staged) || (action==UPDATE_INSTALL && staged));
        if(ok) {
            r->update_action=action;
            r->update_queued=true;
            r->update.busy=true;
            strcpy(r->update.notice,action==UPDATE_DOWNLOAD?"Download in corso":"Installazione in corso");
        }
    }
    if(ok) pthread_cond_signal(&r->changed);
    pthread_mutex_unlock(&r->lock);
    return ok;
}
void connected_update_snapshot(connected_runner_t *r,update_status_t *out)
{
    pthread_mutex_lock(&r->lock);
    *out=r->update;
    out->configured=r->configured;
    out->online=r->online;
    out->checking=r->update.checking || (r->online && r->pending && !r->update.check_failed);
    strcpy(out->available,r->release.version);
    out->staged=r->release.sha256[0] && !strcmp(r->staged_hash,r->release.sha256);
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC,&now);
    out->support_available=r->configured && r->support_started && r->support_id[0];
    strcpy(out->support_id,r->support_id);
    out->support_enabled=r->support_until>now.tv_sec;
    out->support_sent=r->support_sent;
    pthread_mutex_unlock(&r->lock);
}
void connected_support_enable(void *context,bool enabled)
{
    connected_runner_t *r=context;
    if(!r->support_started) return;
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC,&now);
    pthread_mutex_lock(&r->lock);
    if(!atomic_load(&r->closing)) {
        r->support_until=enabled?now.tv_sec+1800:0;
        if(enabled) r->support_sent=false;
        ++r->support_generation;
        atomic_store(&r->support_cancel,true);
        pthread_cond_signal(&r->support_changed);
    }
    pthread_mutex_unlock(&r->lock);
}

static char *pending_support(const connected_config_t *cfg,const atomic_bool *cancel,unsigned *delay)
{
    connected_reply_t reply={0};
    char *body=NULL;
    if(connected_support_exchange(cfg,NULL,cancel,&reply) && reply.status==200 && reply.data) {
        cJSON *offer=cJSON_ParseWithLengthOpts((const char *)reply.data,reply.size+1,NULL,true);
        const char *id=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(offer,"request"));
        if(id && strlen(id)==32 && strspn(id,"0123456789abcdef")==32 &&
           cJSON_GetArraySize(offer)==1 && !atomic_load(cancel))
            body=support_report_collect(id);
        cJSON_Delete(offer);
    }
    if(reply.retry_after>*delay) *delay=reply.retry_after;
    connected_reply_close(&reply);
    return body;
}

static void *support_work(void *context)
{
    connected_runner_t *r=context;
    connected_config_t cfg;
    if(!connected_config_read(DIRECTORY "/connected.json",&cfg)) return NULL;
    unsigned char hash[SHA256_DIGEST_LENGTH];
    if(!SHA256((const unsigned char *)cfg.token,strlen(cfg.token),hash)) {
        explicit_bzero(&cfg,sizeof(cfg));
        return NULL;
    }
    char *body=NULL;
    uint64_t generation=0;
    time_t next=0;
    pthread_mutex_lock(&r->lock);
    snprintf(r->support_id,sizeof(r->support_id),"%02x%02x%02x%02x",hash[0],hash[1],hash[2],hash[3]);
    explicit_bzero(hash,sizeof(hash));
    while(!atomic_load(&r->closing)) {
        struct timespec now;
        clock_gettime(CLOCK_MONOTONIC,&now);
        if(generation!=r->support_generation || r->support_until-now.tv_sec<=12) {
            free(body);
            body=NULL;
            generation=r->support_generation;
            next=0;
        }
        if(!r->online || r->support_until-now.tv_sec<=12) {
            pthread_cond_wait(&r->support_changed,&r->lock);
            continue;
        }
        if(now.tv_sec<next) {
            struct timespec due={.tv_sec=next<r->support_until?next:r->support_until};
            pthread_cond_timedwait(&r->support_changed,&r->lock,&due);
            continue;
        }
        atomic_store(&r->support_cancel,false);
        pthread_mutex_unlock(&r->lock);
        unsigned delay=20;
        if(!body) body=pending_support(&cfg,&r->support_cancel,&delay);
        bool uploaded=false;
        if(body && !atomic_load(&r->support_cancel)) {
            connected_reply_t reply={0};
            bool done=connected_support_exchange(&cfg,body,&r->support_cancel,&reply);
            uploaded=done && reply.status==204;
            if(uploaded || (done && (reply.status==400 || reply.status==404 || reply.status==409 || reply.status==413))) {
                free(body);
                body=NULL;
            }
            if(reply.retry_after>delay) delay=reply.retry_after;
            connected_reply_close(&reply);
        }
        pthread_mutex_lock(&r->lock);
        if(generation==r->support_generation && uploaded) r->support_sent=true;
        clock_gettime(CLOCK_MONOTONIC,&now);
        next=now.tv_sec+delay;
    }
    pthread_mutex_unlock(&r->lock);
    free(body);
    explicit_bzero(&cfg,sizeof(cfg));
    return NULL;
}
static void cancel_youtube_locked(connected_runner_t *r,youtube_search_state_t state)
{
    ++r->youtube_generation;
    atomic_store(&r->cancel_youtube,true);
    r->youtube_pending=false;
    r->youtube_query[0]=0;
    r->youtube_result=(youtube_search_result_t){.state=state};
}

static void *youtube_work(void *context)
{
    connected_runner_t *r=context;
    connected_config_t cfg;
    bool configured=connected_config_read(DIRECTORY "/connected.json",&cfg) &&
        !strncmp(cfg.origin,"https://",8);
    pthread_mutex_lock(&r->lock);
    r->youtube_configured=configured;
    while(configured && !atomic_load(&r->closing)) {
        if(!r->youtube_pending) { pthread_cond_wait(&r->youtube_changed,&r->lock); continue; }
        uint64_t generation=r->youtube_generation;
        char query[YOUTUBE_QUERY_BYTES];
        strcpy(query,r->youtube_query);
        r->youtube_query[0]=0;
        r->youtube_pending=false;
        atomic_store(&r->cancel_youtube,false);
        pthread_mutex_unlock(&r->lock);
        youtube_search_result_t result=connected_youtube_search(&cfg,query,&r->cancel_youtube);
        explicit_bzero(query,sizeof(query));
        pthread_mutex_lock(&r->lock);
        if(r->youtube_generation==generation) r->youtube_result=result;
    }
    pthread_mutex_unlock(&r->lock);
    explicit_bzero(&cfg,sizeof(cfg));
    return NULL;
}

static bool youtube_submit(void *context,const char *query)
{
    connected_runner_t *r=context;
    if(!query || !*query || strlen(query)>=sizeof(r->youtube_query)) return false;
    pthread_mutex_lock(&r->lock);
    bool accepted=r->online && !atomic_load(&r->closing);
    cancel_youtube_locked(r,accepted?YOUTUBE_SEARCHING:YOUTUBE_OFFLINE);
    if(accepted) {
        strcpy(r->youtube_query,query);
        r->youtube_pending=true;
        pthread_cond_signal(&r->youtube_changed);
    }
    pthread_mutex_unlock(&r->lock);
    return accepted;
}

static void youtube_cancel(void *context)
{
    connected_runner_t *r=context;
    pthread_mutex_lock(&r->lock);
    cancel_youtube_locked(r,YOUTUBE_IDLE);
    pthread_mutex_unlock(&r->lock);
}

static youtube_search_result_t youtube_snapshot(void *context)
{
    connected_runner_t *r=context;
    pthread_mutex_lock(&r->lock);
    youtube_search_result_t result=r->youtube_result;
    pthread_mutex_unlock(&r->lock);
    return result;
}

youtube_search_port_t connected_youtube_port(connected_runner_t *r)
{
    if(!r->youtube_started) return (youtube_search_port_t){0};
    pthread_mutex_lock(&r->lock);
    bool configured=r->youtube_configured;
    pthread_mutex_unlock(&r->lock);
    return configured?(youtube_search_port_t){r,youtube_submit,youtube_cancel,youtube_snapshot}:
        (youtube_search_port_t){0};
}

bool connected_runner_start(connected_runner_t *r)
{
    memset(r,0,sizeof(*r)); atomic_init(&r->closing,false);
    atomic_init(&r->cancel_music,false);
    atomic_init(&r->cancel_youtube,false);
    atomic_init(&r->support_cancel,true);
    if(pthread_mutex_init(&r->lock,NULL)) return false;
    pthread_condattr_t attr;
    if(pthread_condattr_init(&attr)) goto fail_mutex;
    int rc=pthread_condattr_setclock(&attr,CLOCK_MONOTONIC);
    if(!rc) rc=pthread_cond_init(&r->changed,&attr);
    pthread_condattr_destroy(&attr);
    if(rc) goto fail_mutex;
    if(pthread_create(&r->thread,NULL,work,r)) { pthread_cond_destroy(&r->changed); goto fail_mutex; }
    r->started=true;
    if(!pthread_cond_init(&r->youtube_changed,NULL)) {
        if(!pthread_create(&r->youtube_thread,NULL,youtube_work,r)) r->youtube_started=true;
        else pthread_cond_destroy(&r->youtube_changed);
    }
    if(!pthread_condattr_init(&attr)) {
        rc=pthread_condattr_setclock(&attr,CLOCK_MONOTONIC);
        if(!rc && !pthread_cond_init(&r->support_changed,&attr)) {
            if(!pthread_create(&r->support_thread,NULL,support_work,r)) r->support_started=true;
            else pthread_cond_destroy(&r->support_changed);
        }
        pthread_condattr_destroy(&attr);
    }
    return true;
fail_mutex:
    pthread_mutex_destroy(&r->lock); return false;
}
void connected_runner_network(connected_runner_t *r,bool online)
{
    if(!r->started) return;
    pthread_mutex_lock(&r->lock);
    if(r->online!=online) {
        r->online=online; if(online) r->pending=true;
        if(!online && r->youtube_started) cancel_youtube_locked(r,YOUTUBE_OFFLINE);
        if(r->support_started) {
            if(!online) atomic_store(&r->support_cancel,true);
            pthread_cond_signal(&r->support_changed);
        }
        pthread_cond_signal(&r->changed);
    }
    pthread_mutex_unlock(&r->lock);
}
connected_catalog_t *connected_runner_take(connected_runner_t *r)
{
    if(!r->started) return NULL;
    pthread_mutex_lock(&r->lock);
    connected_catalog_t *c=r->ready; r->ready=NULL;
    pthread_mutex_unlock(&r->lock); return c;
}
bool connected_runner_close(connected_runner_t *r)
{
    if(!r->started) return true;
    connected_music_cancel(r);
    pthread_mutex_lock(&r->lock); atomic_store(&r->closing,true);
    if(r->support_started) {
        atomic_store(&r->support_cancel,true);
        pthread_cond_signal(&r->support_changed);
    }
    if(r->youtube_started) {
        cancel_youtube_locked(r,YOUTUBE_IDLE);
        pthread_cond_signal(&r->youtube_changed);
    }
    pthread_cond_signal(&r->changed); pthread_mutex_unlock(&r->lock);
    if(r->support_started) {
        if(!radio_thread_reap(r->support_thread,7000)) return false;
        pthread_cond_destroy(&r->support_changed);
        r->support_started=false;
    }
    if(r->youtube_started) {
        if(!radio_thread_reap(r->youtube_thread,7000)) return false;
        pthread_cond_destroy(&r->youtube_changed);
        r->youtube_started=false;
    }
    if(!radio_thread_reap(r->thread,35000)) return false;
    connected_catalog_free(r->ready); pthread_cond_destroy(&r->changed);
    pthread_mutex_destroy(&r->lock); r->started=false; return true;
}
bool connected_music_request(void *context,radio_source_t source)
{
    connected_runner_t *r=context;
    pthread_mutex_lock(&r->lock);
    bool accepted=r->configured && r->online && !r->recognizing && music_clip_begin(source);
    if(accepted) {
        ++r->music_generation; atomic_store(&r->cancel_music,false); r->recognizing=true;
        strcpy(r->music_result,"Riconoscimento in corso"); r->music_query[0]=0;
        pthread_cond_signal(&r->changed);
    } else if(!r->online) strcpy(r->music_result,"Rete assente");
    pthread_mutex_unlock(&r->lock); return accepted;
}
void connected_music_cancel(connected_runner_t *r)
{
    if(!r->started) return;
    pthread_mutex_lock(&r->lock); ++r->music_generation;
    atomic_store(&r->cancel_music,true); music_clip_cancel(); r->recognizing=false;
    r->music_result[0]=r->music_query[0]=0;
    pthread_cond_signal(&r->changed); pthread_mutex_unlock(&r->lock);
}
bool connected_music_snapshot(connected_runner_t *r,char result[512],char query[256])
{
    if(!r->started) return false;
    pthread_mutex_lock(&r->lock); bool available=r->configured;
    strcpy(result,r->music_result); strcpy(query,r->music_query);
    pthread_mutex_unlock(&r->lock); return available;
}
bool connected_directory_request(void *context,const web_directory_query_t *query)
{
    connected_runner_t *r=context;
    pthread_mutex_lock(&r->lock);
    bool accepted=r->configured && !atomic_load(&r->closing);
    if(accepted) {
        ++r->directory_generation;
        r->directory_query=*query;
        r->directory_pending=true;
        r->directory_ready=false;
        pthread_cond_signal(&r->changed);
    }
    pthread_mutex_unlock(&r->lock);
    return accepted;
}

bool connected_directory_take(connected_runner_t *r,web_directory_page_t *page)
{
    pthread_mutex_lock(&r->lock);
    bool available=r->directory_ready;
    if(available) {
        *page=r->directory_page;
        r->directory_ready=false;
    }
    pthread_mutex_unlock(&r->lock);
    return available;
}
