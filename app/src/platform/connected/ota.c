#include "src/platform/connected/internal.h"

void connected_read_previous_version(char version[80])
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

void connected_report_ota_events(const connected_config_t *cfg,const atomic_bool *cancel)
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
