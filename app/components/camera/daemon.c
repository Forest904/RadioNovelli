#define _GNU_SOURCE
#include "components/camera/camera.h"
#include "device_identity.h"
#include "src/platform/storage/persistent_state.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <sys/prctl.h>
#include <unistd.h>
static volatile sig_atomic_t stopping;
static void stop(int sig) { (void)sig; stopping=1; }
static bool transfer(int fd,void *p,size_t n,bool send_data)
{
    char *b=p;
    while(n) { ssize_t k=send_data?send(fd,b,n,MSG_NOSIGNAL):recv(fd,b,n,0); if(k<=0) return false; b+=k; n-=(size_t)k; }
    return true;
}
static pid_t hardware(const char *action,bool pattern)
{
    pid_t pid=fork(); if(pid) { if(pid>0) setpgid(pid,pid); return pid; }
    setpgid(0,0);
    prctl(PR_SET_PDEATHSIG,SIGTERM);
    char logpath[512]; snprintf(logpath,sizeof(logpath),"%s/hardware.log",cam_state_path());
    int log=open(logpath,O_WRONLY|O_CREAT|O_APPEND,0600);
    if(log>=0) { dup2(log,1); dup2(log,2); close(log); }
    const char *helper="/usr/bin/radio4g-camera-hardware";
#ifdef CAMERA_TESTING
    if(getenv("CAM_TEST_HELPER")) helper=getenv("CAM_TEST_HELPER");
#endif
    execl(helper,"radio4g-camera-hardware",action,pattern?"1":"0",NULL);
    _exit(127);
}
static void message(cam_snapshot_t *s,uint32_t state,const char *text)
{
    fprintf(stderr,"CAM_TRANSITION ms=%llu from=%u to=%u safe=%u error=%u reason=%s\n",
        (unsigned long long)cam_now(),s->state,state,s->safe,s->error,text);
    s->state=state; snprintf(s->message,sizeof(s->message),"%s",text); s->revision++;
}
static bool preview_prepare(void)
{
    const char *names[]={"preview.stop","preview.rgb","preview.tmp","preview.stream","preview.shot","preview.captured"};
    for(unsigned i=0;i<sizeof(names)/sizeof(names[0]);i++) {
        char path[512]; snprintf(path,sizeof(path),"%s/%s",cam_state_path(),names[i]);
        if(unlink(path) && errno!=ENOENT) return false;
    }
    return true;
}
static void preview_stop(void)
{
    char path[512]; snprintf(path,sizeof(path),"%s/preview.stop",cam_state_path());
    int fd=open(path,O_WRONLY|O_CREAT|O_CLOEXEC,0600); if(fd>=0) close(fd);
}
static bool request_stream_shot(const char *path,uint64_t accepted_ms)
{
    char temp[512];
    snprintf(temp,sizeof(temp),"%s/shot.tmp",cam_state_path());
    int fd=open(temp,O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC,0600);
    if(fd<0) return false;
    bool ok=write(fd,&accepted_ms,sizeof(accepted_ms))==(ssize_t)sizeof(accepted_ms);
    if(close(fd)) ok=false;
    return ok && !rename(temp,path);
}
static pid_t save_photo(const char *root,uint32_t id,bool pattern,bool persistent,bool preview)
{
    pid_t pid=fork();
    if(pid) return pid;
    if(preview) {
        pid_t audit=hardware("verify-preview",false);
        int status;
        pid_t done;
        if(audit<0) _exit(1);
        do { done=waitpid(audit,&status,0); } while(done<0 && errno==EINTR);
        if(done!=audit || !WIFEXITED(status) || WEXITSTATUS(status)) _exit(1);
    }
    if(cam_gallery_save(root,cam_state_path(),id,pattern,persistent)) _exit(0);
    _exit(errno==ENOSPC?2:errno==ENODEV?3:1);
}

static void saved_photo(cam_snapshot_t *s,const char *root,uint32_t *next,int status,
                        bool preview,bool *failed,bool *final_pending)
{
    if(WIFEXITED(status) && WEXITSTATUS(status)==0 &&
       cam_gallery_index_saved(root,*next,s)) {
        s->completed=s->request;
        s->selected=(*next)++;
        s->error=0;
        s->safe=!preview && !*final_pending;
        message(s,preview?CAM_PREVIEW:CAM_READY,"Foto salvata e verificata");
        return;
    }
    *failed=true;
    *final_pending=true;
    s->error=1;
    s->safe=0;
    message(s,CAM_ERROR,WIFEXITED(status) && WEXITSTATUS(status)==2?
        "Spazio insufficiente o quota Camera raggiunta su p4":
        WIFEXITED(status) && WEXITSTATUS(status)==3?
        "Archivio p4 assente, errato o non scrivibile":
        "Salvataggio fallito; archivio da verificare");
}

static void refresh_orientations(const char *root,const cam_snapshot_t *s,uint8_t *turns)
{
    memset(turns,0,CAM_MAX);
    for(unsigned i=0;i<s->count;i++) turns[i]=cam_gallery_orientation(root,&s->records[i]);
}

static bool index_gallery(const char *root,cam_snapshot_t *s,bool persistent)
{
    int lease=persistent?radio_media_read_begin():-1;
    if(persistent && lease<0) return false;
    cam_snapshot_t metadata={0};
    bool indexed=cam_gallery_index(root,&metadata);
    if(indexed) {
        s->count=metadata.count;
        s->used=metadata.used;
        s->corrupt=metadata.corrupt;
        memcpy(s->records,metadata.records,s->count*sizeof(s->records[0]));
    }
    if(lease>=0) close(lease);
    return indexed;
}

int main(int argc,char **argv)
{
    if(argc==2 && !strcmp(argv[1],"--device-identity")) { puts(RADIO_DEVICE_IDENTITY); return 0; }
    setvbuf(stderr,NULL,_IONBF,0);
    if(argc==2 && (!strcmp(argv[1],"--status") || !strcmp(argv[1],"--finish") || !strcmp(argv[1],"--idle"))) {
        bool final=!strcmp(argv[1],"--finish"),check=strcmp(argv[1],"--status")!=0;
        uint64_t end=cam_now()+45000; bool sent=false;
        do {
            int fd=socket(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC,0); if(fd<0) return 1;
            struct timeval t={.tv_sec=2}; setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&t,sizeof(t)); setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&t,sizeof(t));
            struct sockaddr_un addr={.sun_family=AF_UNIX}; snprintf(addr.sun_path,sizeof(addr.sun_path),"%s",cam_socket_path());
            cam_request_t r={CAM_PROTOCOL,final && !sent?CAM_FINISH:CAM_STATUS,0,0}; cam_snapshot_t s={0};
            bool ok=!connect(fd,(void *)&addr,sizeof(addr)) && transfer(fd,&r,sizeof(r),true) && transfer(fd,&s,sizeof(s),false);
            close(fd); if(!ok || s.protocol!=CAM_PROTOCOL) return 1; sent=true;
            if(!check || (s.safe && s.state!=CAM_CAPTURE && s.state!=CAM_SAVE && (!final || s.state==CAM_FINISHED || s.state==CAM_BLOCKED))) {
                printf("CAMERA state=%u safe=%u count=%u used=%u corrupt=%u request=%u completed=%u message=%s\n",
                    s.state,s.safe,s.count,s.used,s.corrupt,s.request,s.completed,s.message); return 0;
            }
            usleep(100000);
        } while(cam_now()<end);
        return 1;
    }
    bool persistent=argc==2 && !strcmp(argv[1],"--persistent");
    if(argc!=2 || (!persistent && strcmp(argv[1],"--ram"))) return 2;
    const char *root=persistent?"/data/radio4g/v1/camera":"/run/radio4g-camera";
    #ifdef CAMERA_TESTING
    if(getenv("CAM_TEST_ROOT")) root=getenv("CAM_TEST_ROOT");
#endif
    umask(077); mkdir(cam_state_path(),0700);
    char owner[512],bind_marker[512];
    snprintf(owner,sizeof(owner),"%s/owner",cam_state_path());
    snprintf(bind_marker,sizeof(bind_marker),"%s/bind",cam_state_path());
    int lock=open(owner,O_CREAT|O_RDWR|O_CLOEXEC,0600);
    if(lock<0 || flock(lock,LOCK_EX|LOCK_NB)) return 1;
    struct sigaction sa={.sa_handler=stop}; sigaction(SIGTERM,&sa,NULL); sigaction(SIGINT,&sa,NULL); signal(SIGPIPE,SIG_IGN);
    int server=socket(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC,0); if(server<0) return 1;
    struct sockaddr_un addr={.sun_family=AF_UNIX}; snprintf(addr.sun_path,sizeof(addr.sun_path),"%s",cam_socket_path());
    unlink(cam_socket_path());
    if(bind(server,(void *)&addr,sizeof(addr)) || listen(server,4)) return 1;
    cam_snapshot_t s={.protocol=CAM_PROTOCOL,.persistent=persistent,.safe=1};
    char final_marker[512]; snprintf(final_marker,sizeof(final_marker),"%s/final",cam_state_path());
    if(access(bind_marker,F_OK)==0 || access(final_marker,F_OK)==0) {
        s.safe=0; message(&s,CAM_BLOCKED,"Servizio riavviato: camera bloccata fino al POR");
    } else message(&s,CAM_OFF,"Camera spenta. Pronta al primo scatto");
    uint64_t scan_started=cam_now();
    bool indexed=index_gallery(root,&s,persistent);
    unsigned audit_index=0;
    if(!indexed && s.state==CAM_OFF)
        message(&s,CAM_OFF,"Caricamento archivio Camera");
    fprintf(stderr,"CAM_SCAN ms=%llu elapsed_ms=%llu count=%u corrupt=%u used=%u\n",
        (unsigned long long)cam_now(),(unsigned long long)(cam_now()-scan_started),s.count,s.corrupt,s.used);
    uint32_t next=1; for(unsigned i=0;i<s.count;i++) if(s.records[i].id>=next) next=s.records[i].id+1;
    for(;;next++) {
        char existing[512],partial[512];
        snprintf(existing,sizeof(existing),"%s/%08u",root,next);
        snprintf(partial,sizeof(partial),"%s/.%08u.tmp",root,next);
        if(access(existing,F_OK) && access(partial,F_OK)) break;
    }
    uint8_t turns[CAM_MAX];
    refresh_orientations(root,&s,turns);
    pid_t child=0,writer=0; uint64_t started=0,preview_stop_at=0,last_preview_client=0,last_preview_frame=0,preview_stream_at=0;
    bool pattern=false,final_pending=false,failed=false,pending_capture=false;
    char shot[512],captured[512];
    snprintf(shot,sizeof(shot),"%s/preview.shot",cam_state_path());
    snprintf(captured,sizeof(captured),"%s/preview.captured",cam_state_path());
    bool stream_shot=false;
    uint32_t rotation_index=0;
    uint64_t shot_started=0;
    uint32_t job=0,after_delete=CAM_OFF;
    uint64_t audit_retry_at=0; uint64_t cancel_at=0;
    while(!stopping || child || writer || final_pending) {
        if(stopping && !child && s.state!=CAM_FINISHED) final_pending=true;
        if(stopping || final_pending) stream_shot=false;
        if(stopping && child && job==CAM_CAPTURE) { kill(-child,SIGTERM); final_pending=true; failed=true; }
        if(writer) {
            int status;
            if(waitpid(writer,&status,WNOHANG)==writer) {
                writer=0;
                saved_photo(&s,root,&next,status,child!=0,&failed,&final_pending);
            }
        }
        if(stream_shot && !preview_stop_at && !final_pending && !access(captured,F_OK)) {
            stream_shot=false;
            writer=save_photo(root,next,false,persistent,true);
            if(writer<0) {
                writer=0; failed=true; final_pending=true; s.error=1;
            } else message(&s,CAM_SAVE,"Salvataggio e verifica foto");
        }
        if(stream_shot && cam_now()-shot_started>3000) {
            stream_shot=false;
            failed=true; final_pending=true; s.error=1;
            message(&s,CAM_ERROR,"Nessun fotogramma valido dopo lo scatto");
        }
        if((stopping || final_pending) && child && job==CAM_PREVIEW) { preview_stop(); if(!preview_stop_at) preview_stop_at=cam_now(); final_pending=true; }
        if(child && job==CAM_PREVIEW && !preview_stop_at && !preview_stream_at) {
            char marker[512]; snprintf(marker,sizeof(marker),"%s/preview.stream",cam_state_path());
            if(!access(marker,F_OK)) {
                preview_stream_at=cam_now();
                fprintf(stderr,"CAM_STREAM_READY ms=%llu setup_ms=%llu\n",
                    (unsigned long long)preview_stream_at,(unsigned long long)(preview_stream_at-started));
            }
        }
        bool lease_expired=last_preview_client && cam_now()-last_preview_client>3000;
        bool setup_expired=!preview_stream_at && cam_now()-started>12000;
        bool frame_expired=preview_stream_at && !last_preview_frame && cam_now()-preview_stream_at>10000;
        if(child && job==CAM_PREVIEW && !preview_stop_at &&
           (lease_expired || setup_expired || frame_expired)) {
            const char *reason=lease_expired?"client-lease":setup_expired?"setup":"first-frame";
            fprintf(stderr,"CAM_WATCHDOG ms=%llu reason=%s age_ms=%llu stream_age_ms=%llu client_age_ms=%llu frame_seen=%u\n",
                (unsigned long long)cam_now(),reason,
                (unsigned long long)(cam_now()-started),
                preview_stream_at?(unsigned long long)(cam_now()-preview_stream_at):0,
                (unsigned long long)(cam_now()-last_preview_client),last_preview_frame!=0);
            preview_stop(); preview_stop_at=cam_now();
            failed=true; final_pending=true; s.error=1;
            message(&s,CAM_BLOCKED,lease_expired?"Client anteprima scaduto: richiesto POR":
                setup_expired?"Preparazione camera scaduta: richiesto POR":"Anteprima senza fotogrammi: richiesto POR");
        }
        if(child && job==CAM_PREVIEW && preview_stop_at && cam_now()-preview_stop_at>8000) {
            kill(-child,SIGKILL); failed=true; final_pending=true;
        }
        if(child && job==CAM_CAPTURE && cam_now()-started>30000) {
            kill(-child,SIGKILL); final_pending=true; failed=true; s.error=1;
            snprintf(s.message,sizeof(s.message),"Timeout: camera bloccata fino al POR");
        }
        if(child && job==CAM_CAPTURE && cancel_at && cam_now()-cancel_at>1000u) kill(-child,SIGKILL);
        if(child && job==CAM_FINISH && cam_now()-started>10000 && s.state!=CAM_BLOCKED) {
            s.safe=0; s.error=1;
            message(&s,CAM_BLOCKED,"Cleanup oltre deadline: stato non sicuro, richiesto POR");
        }
        if(child) {
            int status; pid_t done=waitpid(child,&status,WNOHANG);
            if(done==child) {
                fprintf(stderr,"CAM_CHILD ms=%llu job=%u pid=%ld status=%d elapsed_ms=%llu final=%u failed=%u\n",
                    (unsigned long long)cam_now(),job,(long)child,status,
                    (unsigned long long)(cam_now()-started),final_pending,failed);
                child=0; bool ok=WIFEXITED(status) && WEXITSTATUS(status)==0;
                if(job==CAM_PREVIEW) {
                    ok=ok && preview_stop_at!=0;
                    preview_stop_at=0;
                    stream_shot=false;
                    if(!ok) { failed=true; final_pending=true; s.error=1;
                        message(&s,CAM_BLOCKED,"Anteprima interrotta: richiesto POR"); }
                    else if(pending_capture && !final_pending) {
                        pending_capture=false; s.safe=0;
                        message(&s,CAM_CAPTURE,"Preparazione, assestamento e scatto (10 frame)");
                        job=CAM_CAPTURE; child=hardware("capture",pattern); started=cam_now();
                        if(child<0) { child=0; failed=true; final_pending=true; }
                    } else if(!final_pending && !writer) { s.safe=1; message(&s,CAM_READY,"Anteprima fermata"); }
                } else if(job==CAM_CAPTURE && ok && !final_pending) {
                    s.safe=1; message(&s,CAM_SAVE,"Salvataggio e verifica foto"); job=CAM_SAVE;
                    child=save_photo(root,next,pattern,persistent,false);
                    if(child<0) { child=0; ok=false; failed=true; final_pending=true; s.error=1; }
                } else if(job==CAM_SAVE) {
                    saved_photo(&s,root,&next,status,false,&failed,&final_pending);
                } else if(job==CAM_DELETE) {
                    if(ok) message(&s,after_delete,"Foto eliminata");
                    else { failed=true; final_pending=true; s.error=1; message(&s,CAM_ERROR,"Eliminazione fallita; archivio da verificare"); }
                    if(ok) {
                        indexed=index_gallery(root,&s,persistent);
                        audit_index=0;
                        if(indexed) refresh_orientations(root,&s,turns);
                    }
                } else if(job==CAM_ROTATE) {
                    if(ok) {
                        turns[rotation_index]=(turns[rotation_index]+1)%4;
                        s.safe=1;
                        message(&s,after_delete,"Orientamento salvato");
                    } else {
                        failed=true; final_pending=true; s.error=1;
                        message(&s,CAM_ERROR,"Impossibile salvare l'orientamento");
                    }
                } else if(job==CAM_FINISH) {
                    s.safe=ok; final_pending=false;
                    message(&s,failed || !ok?CAM_BLOCKED:CAM_FINISHED,ok?"Camera disattivata. Nuovi scatti dopo POR":"Cleanup non confermato. Richiesto POR");
                    if(stopping) break;
                } else if(!ok || final_pending) { failed=true; final_pending=true; s.error=1; }
                if(!ok && job==CAM_CAPTURE) message(&s,CAM_BLOCKED,"Acquisizione interrotta. Richiesto POR");
            }
        }
        if(final_pending && !child && !writer) {
            s.safe=0;
            job=CAM_FINISH; child=hardware("finish",false); started=cam_now();
            if(child<0) { child=0; final_pending=false; s.safe=0; message(&s,CAM_BLOCKED,"Cleanup non avviato"); if(stopping) break; }
        }
        struct pollfd p={.fd=server,.events=POLLIN};
        if(poll(&p,1,stream_shot?15:50)<=0 || !(p.revents&POLLIN)) {
            /* The daemon is the archive worker. Let requests preempt between
             * records, and avoid competing with preview or a storage writer. */
            if(!stopping && !writer && !final_pending && cam_now()>=audit_retry_at) {
                if(!indexed && (!child || job==CAM_PREVIEW)) {
                    indexed=index_gallery(root,&s,persistent);
                    if(indexed) {
                        refresh_orientations(root,&s,turns);
                        for(unsigned i=0;i<s.count;i++) if(s.records[i].id>=next) next=s.records[i].id+1;
                        if(s.state==CAM_OFF)
                            message(&s,CAM_OFF,"Camera spenta. Pronta al primo scatto");
                        else s.revision++;
                    } else audit_retry_at=cam_now()+1000;
                } else if(!child && indexed && audit_index<s.count) {
                    int lease=persistent?radio_media_read_begin():-1;
                    if(!persistent || lease>=0) {
                        bool valid=cam_gallery_verify(root,&s.records[audit_index]);
                        if(lease>=0) close(lease);
                        if(valid) audit_index++;
                        else {
                            unsigned remaining=--s.count-audit_index;
                            memmove(&s.records[audit_index],&s.records[audit_index+1],
                                remaining*sizeof(s.records[0]));
                            memmove(&turns[audit_index],&turns[audit_index+1],remaining);
                            s.corrupt++;
                            s.revision++;
                        }
                    } else audit_retry_at=cam_now()+1000;
                }
            }
            continue;
        }
        int fd=accept4(server,NULL,NULL,SOCK_CLOEXEC); if(fd<0) continue;
        struct timeval timeout={.tv_sec=2}; setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout)); setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof(timeout));
        cam_request_t r={0};
        if(!transfer(fd,&r,sizeof(r),false) || (r.protocol!=CAM_PROTOCOL && r.protocol!=CAM_PROTOCOL_V2)) { close(fd); continue; }
        uint64_t request_started=cam_now();
        if(r.op!=CAM_STATUS && r.op!=CAM_PREVIEW_FRAME)
            fprintf(stderr,"CAM_REQUEST ms=%llu op=%u id=%u request=%u state=%u child=%ld\n",
                (unsigned long long)request_started,r.op,r.id,r.request,s.state,(long)child);
        uint16_t *rgb=NULL; uint32_t frame_size=0;
        if(r.op==CAM_SCENE || r.op==CAM_PATTERN) {
            if(indexed && !writer && (!child || job==CAM_PREVIEW) && !preview_stop_at && !final_pending &&
               (s.state==CAM_OFF || s.state==CAM_READY || s.state==CAM_PREVIEW) && s.count<CAM_MAX &&
               s.used<CAM_QUOTA-(CAM_BYTES*2+CAM_THUMB_BYTES+sizeof(cam_record_t))) {
                pattern=r.op==CAM_PATTERN; s.request++; s.safe=0; s.error=0; cancel_at=0;
                if(child && job==CAM_PREVIEW && !pattern) {
                    if((unlink(captured) && errno!=ENOENT) || !request_stream_shot(shot,request_started)) { failed=true; final_pending=true; preview_stop(); preview_stop_at=cam_now(); }
                    else {
                        stream_shot=true; shot_started=cam_now();
                        message(&s,CAM_CAPTURE,"Scatto dalla diretta");
                    }
                } else if(child && job==CAM_PREVIEW) { pending_capture=true; preview_stop(); preview_stop_at=cam_now();
                    message(&s,CAM_CAPTURE,"Arresto anteprima prima dello scatto"); }
                else { message(&s,CAM_CAPTURE,"Preparazione, assestamento e scatto (10 frame)");
                    job=CAM_CAPTURE; child=hardware("capture",pattern); started=cam_now();
                    if(child<0) { child=0; failed=true; final_pending=true; } }
            } else { s.error=1; s.revision++; snprintf(s.message,sizeof(s.message),"Scatto rifiutato: camera occupata, bloccata o galleria piena"); }
        } else if(r.op==CAM_PREVIEW_START) {
            if(!child && !writer && !final_pending && (s.state==CAM_OFF || s.state==CAM_READY)) {
                s.safe=0; s.error=0; message(&s,CAM_PREVIEW,"Anteprima in diretta");
                job=CAM_PREVIEW; child=preview_prepare()?hardware("preview",false):-1; started=last_preview_client=cam_now();
                last_preview_frame=preview_stream_at=0;
                if(child<0) { child=0; failed=true; final_pending=true; }
            }
        } else if(r.op==CAM_PREVIEW_STOP) {
            if(child && job==CAM_PREVIEW && !preview_stop_at) {
                stream_shot=false;
                preview_stop(); preview_stop_at=cam_now();
            } else if(child && job==CAM_CAPTURE && !cancel_at) {
                kill(-child,SIGTERM);
                cancel_at=cam_now();
                final_pending=true;
                failed=true;
            }
        } else if(r.op==CAM_CANCEL || r.op==CAM_FINISH) {
            if(s.state!=CAM_FINISHED && !(s.state==CAM_BLOCKED && s.safe)) {
                final_pending=true;
                s.safe=0;
                if(child && job==CAM_CAPTURE) {
                    kill(-child,SIGTERM);
                    cancel_at=cam_now(); failed=r.op==CAM_CANCEL;
                }
                if(child && job==CAM_PREVIEW && !preview_stop_at) { preview_stop(); preview_stop_at=cam_now(); }
                /* A storage transaction is never killed; finish follows return to ro. */
            }
        } else if(r.op==CAM_LOAD || r.op==CAM_THUMB) {
            int lease=persistent?radio_media_read_begin():-1;
            if(!persistent || lease>=0) {
                cam_record_t record;
                bool thumb=r.op==CAM_THUMB;
                rgb=malloc(thumb?CAM_THUMB_BYTES:CAM_BYTES);
                bool loaded=rgb && (thumb?cam_gallery_thumbnail(root,r.id,rgb):
                    cam_gallery_load(root,r.id,&record,rgb));
                if(!loaded) { free(rgb); rgb=NULL; }
                if(lease>=0) close(lease);
            }
        } else if(r.op==CAM_DELETE && !child && !writer && !final_pending) {
            after_delete=s.state;
            message(&s,CAM_SAVE,"Eliminazione e verifica archivio");
            job=CAM_DELETE; child=fork();
            if(child==0) _exit(cam_gallery_delete(root,r.id,persistent)?0:1);
            if(child<0) { child=0; failed=true; final_pending=true; s.error=1; }
        } else if(r.op==CAM_ROTATE && r.protocol==CAM_PROTOCOL_V2) {
            unsigned index=0;
            while(index<s.count && s.records[index].id!=r.id) index++;
            if(index==s.count || child || writer || final_pending) {
                s.error=1;
                message(&s,s.state,"Rotazione non disponibile");
            } else {
                rotation_index=index;
                after_delete=s.state;
                s.error=0; s.safe=0;
                message(&s,CAM_SAVE,"Salvataggio orientamento");
                job=CAM_ROTATE;
                child=fork();
                if(child==0) _exit(cam_gallery_rotate(root,&s.records[index],persistent)?0:1);
                if(child<0) {
                    child=0; s.safe=1; s.error=1;
                    message(&s,after_delete,"Impossibile avviare il salvataggio");
                }
            }
        } else if(r.op==CAM_PREVIEW_FRAME && child && job==CAM_PREVIEW && !preview_stop_at) {
            last_preview_client=cam_now();
            char path[512]; snprintf(path,sizeof(path),"%s/preview.rgb",cam_state_path());
            int image=open(path,O_RDONLY|O_CLOEXEC); rgb=malloc(CAM_PREVIEW_BYTES+sizeof(uint32_t));
            if(image>=0 && rgb) {
                size_t left=CAM_PREVIEW_BYTES+sizeof(uint32_t); char *p=(char *)rgb;
                while(left) { ssize_t n=read(image,p,left); if(n<0 && errno==EINTR) continue;
                    if(n<=0) break;
                    p+=n; left-=(size_t)n;
                }
                if(!left) {
                    if(!last_preview_frame) fprintf(stderr,"CAM_FIRST_FRAME ms=%llu elapsed_ms=%llu\n",
                        (unsigned long long)cam_now(),(unsigned long long)(cam_now()-started));
                    frame_size=CAM_PREVIEW_BYTES+sizeof(uint32_t); last_preview_frame=cam_now();
                }
            }
            if(image>=0) close(image);
        }
        bool extended=r.protocol==CAM_PROTOCOL_V2 || r.op==CAM_FEATURES;
        if(extended) s.protocol=(r.op==CAM_FEATURES && r.id==CAM_THUMB)?
            CAM_FEATURE_THUMB:CAM_PROTOCOL_V2;
        (void)transfer(fd,&s,sizeof(s),true);
        s.protocol=CAM_PROTOCOL;
        if(r.op==CAM_LOAD || r.op==CAM_THUMB) {
            uint32_t size=rgb?(r.op==CAM_THUMB?CAM_THUMB_BYTES:CAM_BYTES):0;
            if(transfer(fd,&size,sizeof(size),true) && size) (void)transfer(fd,rgb,size,true);
        }
        if(r.op==CAM_PREVIEW_FRAME) { (void)transfer(fd,&frame_size,sizeof(frame_size),true);
            if(frame_size) (void)transfer(fd,rgb,frame_size,true); }
        if(r.protocol==CAM_PROTOCOL_V2) (void)transfer(fd,turns,sizeof(turns),true);
        free(rgb); close(fd);
        if(r.op==CAM_LOAD) fprintf(stderr,"CAM_LOAD id=%u elapsed_ms=%llu\n",r.id,
            (unsigned long long)(cam_now()-request_started));
    }
    close(server); unlink(cam_socket_path()); close(lock); return s.safe?0:1;
}
