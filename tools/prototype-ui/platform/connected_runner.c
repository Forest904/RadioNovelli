#define _GNU_SOURCE
#include "platform/connected_runner.h"
#include "platform/persist_file.h"
#include "platform/persistent_state.h"
#include "platform/thread_reap.h"
#include <fcntl.h>
#include <cJSON.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/random.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <spawn.h>
#include <time.h>
#include <unistd.h>

#define DIRECTORY "/persist/radio4g-data"
#define STAGED "/tmp/radio4g-connected-update.elf"
extern char **environ;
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
static void *work(void *context)
{
    connected_runner_t *r=context;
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
    char etag[80]="";
    unsigned failures=0;
    time_t next=0,retry_floor=0,diagnostic_due=0;
    unsigned observed_generation=0;
    time_t clip_deadline=0;
    pthread_mutex_lock(&r->lock);
    while(!atomic_load(&r->closing)) {
        struct timespec now; clock_gettime(CLOCK_MONOTONIC,&now);
        time_t due=r->pending?retry_floor:next;
        bool diagnostics=cfg.diagnostics && (r->errors || r->catalog_failures);
        if(r->youtube_pending) {
            r->youtube_pending=false;
            unsigned generation=r->music_generation;
            cJSON *request=cJSON_CreateObject();
            cJSON_AddStringToObject(request,"query",r->music_query);
            char *body=cJSON_PrintUnformatted(request); cJSON_Delete(request);
            pthread_mutex_unlock(&r->lock);
            connected_reply_t reply={0}; char url[128]="";
            if(body && connected_post(&cfg,"/api/v1/youtube/search","application/json",body,strlen(body),
                                      &r->cancel_music,&reply) && reply.status==200) {
                cJSON *result=cJSON_Parse((const char *)reply.data);
                const char *u=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(result,"url"));
                const char prefix[]="https://www.youtube.com/embed/";
                if(u && !strncmp(u,prefix,sizeof(prefix)-1) &&
                   strspn(u+sizeof(prefix)-1,"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-")==11 &&
                   !strcmp(u+sizeof(prefix)-1+11,"?autoplay=1")) strcpy(url,u);
                cJSON_Delete(result);
            }
            free(body); pthread_mutex_lock(&r->lock);
            if(generation==r->music_generation) {
                strcpy(r->player_url,url);
                if(!url[0]) strcpy(r->music_result,reply.status==204?"Nessun video disponibile":"Ricerca temporaneamente indisponibile");
            }
            connected_reply_close(&reply); continue;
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
        if(r->update_request) {
            unsigned action=r->update_request; r->update_request=0;
            connected_release_t offered=r->release;
            pthread_mutex_unlock(&r->lock);
            bool ok=false;
            if(action==1) ok=download_release(&cfg,&offered,&r->closing);
            else {
                pid_t pid;
                char *args[]={"radio4g-ui","--install-release",offered.sha256,NULL};
                ok=posix_spawn(&pid,"/proc/self/exe",NULL,NULL,args,environ)==0;
            }
            pthread_mutex_lock(&r->lock);
            if(action==1 && ok) strcpy(r->staged_hash,offered.sha256);
            strcpy(r->update_notice,ok?(action==1?"Scaricata e verificata":"Installazione richiesta"):"Aggiornamento non riuscito");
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
        r->pending=false;
        pthread_mutex_unlock(&r->lock);
        connected_offer_t offer;
        connected_reply_t response={0};
        bool ok=connected_sync(&cfg,etag,&r->closing,&offer,&response);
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
    }
    pthread_mutex_unlock(&r->lock);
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
bool connected_update_request(void *context,unsigned action,const char *version)
{
    connected_runner_t *r=context;
    if(!r->started) return false;
    pthread_mutex_lock(&r->lock);
    bool ok=r->release.version[0] && !strcmp(r->release.version,version) && !r->update_request &&
        ((action==1 && r->online) || (action==2 && !strcmp(r->staged_hash,r->release.sha256)));
    if(ok) {
        r->update_request=action; strcpy(r->update_notice,"Operazione in corso");
        pthread_cond_signal(&r->changed);
    }
    pthread_mutex_unlock(&r->lock); return ok;
}
void connected_update_snapshot(connected_runner_t *r,char version[80],char notice[96],bool *staged)
{
    if(!r->started) return;
    pthread_mutex_lock(&r->lock);
    strcpy(version,r->release.version); strcpy(notice,r->update_notice);
    *staged=r->release.sha256[0] && !strcmp(r->release.sha256,r->staged_hash);
    pthread_mutex_unlock(&r->lock);
}
bool connected_runner_start(connected_runner_t *r)
{
    memset(r,0,sizeof(*r)); atomic_init(&r->closing,false);
    atomic_init(&r->cancel_music,false);
    if(pthread_mutex_init(&r->lock,NULL)) return false;
    pthread_condattr_t attr;
    if(pthread_condattr_init(&attr)) goto fail_mutex;
    int rc=pthread_condattr_setclock(&attr,CLOCK_MONOTONIC);
    if(!rc) rc=pthread_cond_init(&r->changed,&attr);
    pthread_condattr_destroy(&attr);
    if(rc) goto fail_mutex;
    if(pthread_create(&r->thread,NULL,work,r)) { pthread_cond_destroy(&r->changed); goto fail_mutex; }
    r->started=true; return true;
fail_mutex:
    pthread_mutex_destroy(&r->lock); return false;
}
void connected_runner_network(connected_runner_t *r,bool online)
{
    if(!r->started) return;
    pthread_mutex_lock(&r->lock);
    if(r->online!=online) {
        r->online=online; if(online) r->pending=true;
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
    pthread_cond_signal(&r->changed); pthread_mutex_unlock(&r->lock);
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
    r->youtube_pending=false; r->player_url[0]=r->music_result[0]=r->music_query[0]=0;
    pthread_cond_signal(&r->changed); pthread_mutex_unlock(&r->lock);
}
bool connected_music_snapshot(connected_runner_t *r,char result[512],char query[256])
{
    if(!r->started) return false;
    pthread_mutex_lock(&r->lock); bool available=r->configured;
    strcpy(result,r->music_result); strcpy(query,r->music_query);
    pthread_mutex_unlock(&r->lock); return available;
}
bool connected_youtube_request(void *context)
{
    connected_runner_t *r=context;
    pthread_mutex_lock(&r->lock);
    bool ok=r->online && r->music_query[0];
    if(ok) { r->youtube_pending=true; pthread_cond_signal(&r->changed); }
    pthread_mutex_unlock(&r->lock); return ok;
}
bool connected_youtube_take(connected_runner_t *r,char url[128])
{
    if(!r->started) return false;
    pthread_mutex_lock(&r->lock);
    strcpy(url,r->player_url); r->player_url[0]=0;
    pthread_mutex_unlock(&r->lock); return url[0]!=0;
}
