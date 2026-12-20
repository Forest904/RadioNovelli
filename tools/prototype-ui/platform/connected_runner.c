#define _GNU_SOURCE
#include "platform/connected_runner.h"
#include "platform/connected_jobs.h"
#include "services/web_directory_client.h"
#include "services/support_report.h"
#include "platform/persist_file.h"
#include "platform/persistent_state.h"
#include "platform/thread_reap.h"
#include "platform/child_reap.h"
#include <fcntl.h>
#include <dirent.h>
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
static bool ota_version_valid(const char *version)
{
    size_t n=strlen(version);
    return n && n<80 && strspn(version,"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.-")==n;
}

static bool ota_attempt_valid(const char *attempt)
{
    return strlen(attempt)==32 && strspn(attempt,"0123456789abcdef")==32;
}

static bool ota_record(const char *attempt,const char *target,const char *phase)
{
    if(!ota_attempt_valid(attempt) || !ota_version_valid(target)) return false;
    char path[180],temporary[180],record[240];
    snprintf(path,sizeof(path),DIRECTORY "/ota-%s-%s",attempt,phase);
    snprintf(temporary,sizeof(temporary),DIRECTORY "/.ota-%s-XXXXXX",attempt);
    int length=snprintf(record,sizeof(record),"%s %s %lld\n",RADIO_CONNECTED_VERSION,target,
                        (long long)time(NULL));
    if(length<=0 || (size_t)length>=sizeof(record) || !radio_persist_begin()) return false;
    int fd=mkstemp(temporary);
    bool ok=fd>=0 && persist_write_all(fd,record,(size_t)length) && fsync(fd)==0;
    if(fd>=0 && close(fd)) ok=false;
    bool published=ok && rename(temporary,path)==0;
    if(published) {
        ok=persist_sync_directory(DIRECTORY);
        radio_persist_published(ok);
    } else {
        if(fd>=0) unlink(temporary);
        radio_persist_aborted();
    }
    return radio_persist_end() && published && ok;
}

bool connected_ota_record(const char *attempt,const char *target)
{
    return ota_record(attempt,target,"download");
}

static bool send_ota_phase(const connected_config_t *cfg,const atomic_bool *cancel,
                           const char *attempt,const char *source,const char *target,
                           const char *phase,long long at)
{
    char event[380];
    snprintf(event,sizeof(event),
             "{\"attempt\":\"%s\",\"from\":\"%s\",\"to\":\"%s\",\"phase\":\"%s\",\"at\":%lld}",
             attempt,source,target,phase,at);
    return connected_update_event(cfg,event,cancel);
}

static void report_ota_events(const connected_config_t *cfg,const atomic_bool *cancel)
{
    DIR *dir=opendir(DIRECTORY);
    if(!dir) return;
    struct dirent *entry;
    unsigned n=0;
    while(!atomic_load(cancel) && (entry=readdir(dir))) {
        char attempt[33]={0};
        if(strncmp(entry->d_name,"ota-",4) || strlen(entry->d_name)<37) continue;
        memcpy(attempt,entry->d_name+4,32);
        if(!ota_attempt_valid(attempt)) continue;
        const char *suffix=entry->d_name+36;
        bool installing=!strcmp(suffix,"-install");
        bool running=!strcmp(suffix,"-reopen");
        if(!installing && !running && strcmp(suffix,"-download")) continue;
        char path[180];
        snprintf(path,sizeof(path),DIRECTORY "/ota-%s%s",attempt,
                 installing?"-install":running?"-reopen":"-download");
        int fd=open(path,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
        if(fd<0) continue;
        struct stat st;
        char record[240]={0};
        ssize_t size=fstat(fd,&st)==0 && S_ISREG(st.st_mode)?read(fd,record,sizeof(record)-1):-1;
        close(fd);
        char source[80],target[80];
        long long at;
        char extra;
        if(size<=0 || sscanf(record,"%79s %79s %lld %c",source,target,&at,&extra)!=3 ||
           !ota_version_valid(source) || !ota_version_valid(target) || at<0) continue;
        if(running && strcmp(target,RADIO_CONNECTED_VERSION)) continue;
        bool acknowledged=send_ota_phase(cfg,cancel,attempt,source,target,
            installing?"install_started":running?"running":"downloaded",running?(long long)time(NULL):at);
        if(acknowledged && radio_persist_begin()) {
            bool removed=unlink(path)==0;
            if(removed) radio_persist_published(persist_sync_directory(DIRECTORY));
            else radio_persist_aborted();
            (void)radio_persist_end();
        }
        ++n;
        if(n>=8) break;
    }
    closedir(dir);
}

int connected_install_staged(const char *hash,const char *attempt,const char *target)
{
    if(strlen(hash)!=64 || strspn(hash,"0123456789abcdef")!=64) return 2;
    if(attempt) {
        char *verify[]={"sha256sum","-c","-",NULL};
        int input[2];
        if(pipe2(input,O_CLOEXEC)) return 1;
        char line[160];
        int length=snprintf(line,sizeof(line),"%s  %s\n",hash,STAGED);
        posix_spawn_file_actions_t actions;
        if(posix_spawn_file_actions_init(&actions)) { close(input[0]); close(input[1]); return 1; }
        pid_t checker;
        int error=posix_spawn_file_actions_adddup2(&actions,input[0],STDIN_FILENO);
        /* Fill the small pipe before spawning so a failed spawn cannot raise SIGPIPE. */
        bool written=length>0 && (size_t)length<sizeof(line) && persist_write_all(input[1],line,(size_t)length);
        close(input[1]);
        if(!error && written) error=posix_spawnp(&checker,verify[0],&actions,NULL,verify,environ);
        posix_spawn_file_actions_destroy(&actions);
        close(input[0]);
        if(error || !written) return 1;
        int checked;
        pid_t result;
        do { result=waitpid(checker,&checked,0); } while(result<0 && errno==EINTR);
        if(result!=checker || !WIFEXITED(checked) || WEXITSTATUS(checked)) return 1;
        if(!ota_record(attempt,target,"install"))
            fprintf(stderr,"OTA_EVENT install_started journal=failed\n");
    }
    pid_t manager;
    char *args[]={"radio4g-app","update",STAGED,(char *)hash,NULL};
    if(posix_spawn(&manager,"/usr/bin/radio4g-app",NULL,NULL,args,environ)) return 1;
    int status; pid_t waited;
    do { waited=waitpid(manager,&status,0); } while(waited<0 && errno==EINTR);
    if(waited!=manager || !WIFEXITED(status) || WEXITSTATUS(status)) return 1;
    if(attempt && !ota_record(attempt,target,"reopen"))
        fprintf(stderr,"OTA_EVENT running journal=failed\n");
    execl("/usr/bin/radio4g-app","radio4g-app","start",(char *)NULL); return 1;
}
static unsigned jitter(void)
{
    unsigned n=0;
    if(getrandom(&n,sizeof(n),GRND_NONBLOCK)!=(ssize_t)sizeof(n)) n=(unsigned)time(NULL);
    return n%16;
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
    char etag[80]="", pending_download[sizeof(r->release.version)]="";
    unsigned failures=0;
    time_t next=0,retry_floor=0,diagnostic_due=0,download_report_due=0;
    uint64_t reported_generation=0;
    pthread_mutex_lock(&r->lock);
    while(!atomic_load(&r->closing)) {
        struct timespec now; clock_gettime(CLOCK_MONOTONIC,&now);
        time_t due=r->pending?retry_floor:next;
        bool diagnostics=cfg.diagnostics && (r->errors || r->catalog_failures);
        if(diagnostics && diagnostic_due<due) due=diagnostic_due;
        if(pending_download[0] && download_report_due<due) due=download_report_due;
        if(r->downloaded_generation!=reported_generation) {
            reported_generation=r->downloaded_generation;
            strcpy(pending_download,r->downloaded_version);
            download_report_due=0;
            due=0;
        }
        if(!r->online || now.tv_sec<due) {
            if(!r->online) pthread_cond_wait(&r->changed,&r->lock);
            else pthread_cond_timedwait(&r->changed,&r->lock,&(struct timespec){.tv_sec=due});
            continue;
        }
        atomic_store(&r->sync_cancel,false);
        if(diagnostics && now.tv_sec>=diagnostic_due) {
            unsigned errors=r->errors,failed=r->catalog_failures;
            pthread_mutex_unlock(&r->lock);
            char body[80];
            if(errors && failed) snprintf(body,sizeof(body),"{\"error\":%u,\"catalog_failed\":%u}",errors,failed);
            else snprintf(body,sizeof(body),"{\"%s\":%u}",errors?"error":"catalog_failed",errors?errors:failed);
            connected_reply_t receipt={0};
            bool sent=connected_post(&cfg,"/api/v1/diagnostics","application/json",body,strlen(body),
                                     &r->sync_cancel,&receipt) && receipt.status==204;
            diagnostic_due=now.tv_sec+(receipt.retry_after>900?receipt.retry_after:900);
            connected_reply_close(&receipt);
            pthread_mutex_lock(&r->lock);
            if(sent) { r->errors-=errors; r->catalog_failures-=failed; }
            continue;
        }
        if(pending_download[0] && now.tv_sec>=download_report_due) {
            pthread_mutex_unlock(&r->lock);
            if(connected_device_status(&cfg,pending_download,&r->sync_cancel)) pending_download[0]=0;
            clock_gettime(CLOCK_MONOTONIC,&now);
            download_report_due=now.tv_sec+60;
            pthread_mutex_lock(&r->lock);
            continue;
        }
        r->pending=false;
        r->update.checking=true;
        atomic_store(&r->sync_cancel,false);
        pthread_mutex_unlock(&r->lock);
        connected_offer_t offer;
        connected_reply_t response={0};
        bool ok=connected_sync(&cfg,etag,&r->sync_cancel,&offer,&response);
        if(ok && !atomic_load(&r->closing) &&
           connected_device_status(&cfg,pending_download,&r->sync_cancel)) pending_download[0]=0;
        if(ok && !atomic_load(&r->closing)) report_ota_events(&cfg,&r->sync_cancel);
        if(ok && response.status==200 && !atomic_load(&r->sync_cancel)) {
            connected_release_t release={0};
            if(offer.release.size) ok=connected_release_offer(&cfg,&offer,&r->sync_cancel,&release);
            pthread_mutex_lock(&r->lock);
            if(r->online && !atomic_load(&r->closing))
                connected_catalog_schedule_locked(r,&offer);
            pthread_mutex_unlock(&r->lock);
            pthread_mutex_lock(&r->lock);
            if(ok && r->online && !atomic_load(&r->sync_cancel)) {
                strcpy(etag,response.etag);
                if(strcmp(r->release.sha256,release.sha256) && !r->update.busy)
                    r->update.notice[0]=0;
                r->release=release;
            } else ok=false;
            pthread_mutex_unlock(&r->lock);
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
        ok=ok && r->update_started && !r->pending && !r->update.check_failed && r->release.version[0] &&
            !strcmp(r->release.version,version) &&
            ((action==UPDATE_DOWNLOAD && r->online && !staged) || (action==UPDATE_INSTALL && staged));
        if(ok) {
            r->update_action=action;
            r->update_offer=r->release;
            r->update_queued=true;
            r->update.busy=true;
            r->update.installing=action==UPDATE_INSTALL;
            r->install_screen_ready=false;
            r->update.download_percent=0;
            strcpy(r->update.notice,action==UPDATE_DOWNLOAD?"Download in corso":"Installazione in corso");
        }
    }
    if(ok) {
        if(action==UPDATE_CHECK) pthread_cond_signal(&r->changed);
        else if(r->update_started) pthread_cond_signal(&r->update_changed);
    }
    pthread_mutex_unlock(&r->lock);
    return ok;
}
void connected_update_screen_ready(connected_runner_t *r)
{
    if(!r->started) return;
    pthread_mutex_lock(&r->lock);
    if(r->update_queued && r->update.installing && !r->install_screen_ready) {
        r->install_screen_ready=true;
        pthread_cond_signal(&r->update_changed);
    }
    pthread_mutex_unlock(&r->lock);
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
    atomic_init(&r->sync_cancel,true);
    atomic_init(&r->cancel_youtube,false);
    atomic_init(&r->support_cancel,true);
    if(pthread_mutex_init(&r->lock,NULL)) return false;
    pthread_condattr_t attr;
    if(pthread_condattr_init(&attr)) goto fail_mutex;
    int rc=pthread_condattr_setclock(&attr,CLOCK_MONOTONIC);
    if(!rc) rc=pthread_cond_init(&r->changed,&attr);
    pthread_condattr_destroy(&attr);
    if(rc) goto fail_mutex;
    connected_jobs_start(r);
    if(pthread_create(&r->thread,NULL,work,r)) {
        pthread_mutex_lock(&r->lock);
        atomic_store(&r->closing,true);
        connected_jobs_network_locked(r,false);
        pthread_mutex_unlock(&r->lock);
        (void)connected_jobs_close(r);
        pthread_cond_destroy(&r->changed);
        goto fail_mutex;
    }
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
        r->online=online;
        if(!online) atomic_store(&r->sync_cancel,true);
        if(online) r->pending=true;
        connected_jobs_network_locked(r,online);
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
    atomic_store(&r->sync_cancel,true);
    connected_jobs_network_locked(r,false);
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
    if(!r->discovery_reaped) {
        if(!radio_thread_reap(r->thread,35000)) return false;
        r->discovery_reaped=true;
    }
    if(!connected_jobs_close(r)) return false;
    connected_catalog_free(r->ready); pthread_cond_destroy(&r->changed);
    pthread_mutex_destroy(&r->lock); r->started=false; return true;
}
bool connected_music_request(void *context,radio_source_t source)
{
    connected_runner_t *r=context;
    pthread_mutex_lock(&r->lock);
    bool accepted=r->music_started && r->configured && r->online && !r->recognizing && music_clip_begin(source);
    if(accepted) {
        ++r->music_generation; atomic_store(&r->cancel_music,false); r->recognizing=true;
        strcpy(r->music_result,"Riconoscimento in corso"); r->music_query[0]=0;
        pthread_cond_signal(&r->music_changed);
    } else if(!r->online) strcpy(r->music_result,"Rete assente");
    pthread_mutex_unlock(&r->lock); return accepted;
}
void connected_music_cancel(connected_runner_t *r)
{
    if(!r->started) return;
    pthread_mutex_lock(&r->lock); ++r->music_generation;
    atomic_store(&r->cancel_music,true); music_clip_cancel(); r->recognizing=false;
    r->music_result[0]=r->music_query[0]=0;
    if(r->music_started) pthread_cond_signal(&r->music_changed);
    pthread_mutex_unlock(&r->lock);
}
bool connected_music_snapshot(connected_runner_t *r,char result[512],char query[256])
{
    if(!r->started) return false;
    pthread_mutex_lock(&r->lock); bool available=r->configured && r->music_started;
    strcpy(result,r->music_result); strcpy(query,r->music_query);
    pthread_mutex_unlock(&r->lock); return available;
}
bool connected_directory_request(void *context,const web_directory_query_t *query)
{
    connected_runner_t *r=context;
    pthread_mutex_lock(&r->lock);
    bool accepted=r->directory_started && r->configured && !atomic_load(&r->closing);
    if(accepted) {
        atomic_store(&r->directory_cancel,true);
        ++r->directory_generation;
        r->directory_query=*query;
        r->directory_pending=true;
        r->directory_ready=false;
        pthread_cond_signal(&r->directory_changed);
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
