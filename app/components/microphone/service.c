#define _GNU_SOURCE
#include "components/microphone/microphone.h"
#include "src/platform/workers/thread_reap.h"
#include "src/platform/storage/persistent_state.h"
#include "src/platform/storage/persist_file.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <time.h>
#include <unistd.h>
struct mic_service {
    pthread_mutex_t mutex; pthread_t thread; bool joinable;
    atomic_bool cancel; atomic_uint volume;
    atomic_uint phase,generation;
    mic_snapshot_t status; mic_command_t command;
    unsigned source,boost,filter,id; char root[256];
};
enum { MIC_JOB_IDLE, MIC_JOB_ACCEPTED, MIC_JOB_ACTIVE, MIC_JOB_CAPTURE,
       MIC_JOB_WRITER, MIC_JOB_SYNC, MIC_JOB_DONE };
static void event(mic_service_t *m,const char *name)
{
    struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t);
    fprintf(stderr,"MIC_JOB mono_ms=%llu generation=%u event=%s phase=%u cancel=%u\n",
        (unsigned long long)t.tv_sec*1000+t.tv_nsec/1000000,
        atomic_load(&m->generation),name,atomic_load(&m->phase),atomic_load(&m->cancel));
}
const char *mic_source_name(unsigned source)
{ static const char *names[]={"J18 / EXTMIC","J19 / MIC2","J18 sinistra + J19 destra","Jack / MIC1"}; return source<4?names[source]:"?"; }
static void message(mic_service_t *m,const char *text)
{ pthread_mutex_lock(&m->mutex); snprintf(m->status.message,sizeof(m->status.message),"%s",text); ++m->status.revision; pthread_mutex_unlock(&m->mutex); }
static void progress(void *context,unsigned elapsed,const mic_level_t *levels)
{
    mic_service_t *m=context; pthread_mutex_lock(&m->mutex);
    m->status.elapsed=elapsed; memcpy(m->status.levels,levels,sizeof(m->status.levels)); ++m->status.revision;
    snprintf(m->status.message,sizeof(m->status.message),"%s",m->command==MIC_RECORD?"Registrazione in corso: parla ora":"Riproduzione sugli speaker interni");
    pthread_mutex_unlock(&m->mutex);
}
static int order(const void *a,const void *b)
{ const mic_record_t *x=a,*y=b; return x->id<y->id?-1:x->id!=y->id; }
static bool scan(mic_service_t *m,mic_snapshot_t *s)
{
    s->count=s->rejected=0; DIR *d=opendir(m->root); if(!d) return errno==ENOENT;
    struct dirent *e;
    while((e=readdir(d))) {
        size_t length=strlen(e->d_name);
        if(e->d_name[0]=='.' || length<4 || strcmp(e->d_name+length-4,".wav")) continue;
        mic_record_t r={0}; int consumed=0;
        bool valid=sscanf(e->d_name,"m%u-s%u-g%u-f%u.wav%n",&r.id,&r.source,&r.boost,&r.filter,&consumed)==4 &&
            consumed==(int)strlen(e->d_name) && r.id && r.source<4 && r.boost<=1 && r.filter<=1;
        char canonical[64]; snprintf(canonical,sizeof(canonical),"m%06u-s%u-g%u-f%u.wav",r.id,r.source,r.boost,r.filter);
        valid=valid && !strcmp(canonical,e->d_name);
        char path[384],hashpath[400],expected[66]={0}; snprintf(path,sizeof(path),"%s/%s",m->root,canonical);
        snprintf(hashpath,sizeof(hashpath),"%s.sha256",path);
        int fd=valid?open(hashpath,O_RDONLY|O_CLOEXEC|O_NOFOLLOW):-1;
        if(fd>=0) { valid=read(fd,expected,65)==65 && expected[64]=='\n'; close(fd); expected[64]=0; } else valid=false;
        if(valid) valid=mic_wav_read(path,&r,NULL) && !strcmp(expected,r.hash);
        if(!valid || s->count==MIC_MAX) { ++s->rejected; continue; }
        snprintf(r.name,sizeof(r.name),"%s",canonical); s->records[s->count++]=r;
    }
    closedir(d); qsort(s->records,s->count,sizeof(s->records[0]),order); return true;
}
static bool write_text(const char *path,const char *text)
{
    int fd=open(path,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC|O_NOFOLLOW,0600); if(fd<0) return false;
    size_t n=strlen(text); bool ok=persist_write_all(fd,text,n);
    if(fsync(fd)) ok=false;
    if(close(fd)) ok=false;
    return ok;
}
static bool save(mic_service_t *m,const int16_t *data,mic_snapshot_t *s)
{
    atomic_store(&m->phase,MIC_JOB_WRITER); event(m,"writer-begin");
    bool mounted=false,ok=false,published=false;
    const char *stage="media-begin"; unsigned id=0,partial=0;
    if(s->persistent) { if(!radio_media_begin()) { errno=ENODEV; goto done; } mounted=true; }
    stage="directories";
    if(s->persistent) {
        if((mkdir("/data/radio4g",0700) && errno!=EEXIST) ||
           (mkdir("/data/radio4g/v1",0700) && errno!=EEXIST)) goto done;
    }
    if(mkdir(m->root,0700) && errno!=EEXIST) goto done;
    struct stat st; if(lstat(m->root,&st) || !S_ISDIR(st.st_mode)) goto done;
    stage="space";
    if(!persist_has_space(m->root,s->persistent?512u*1024u*1024u+8u*1024u*1024u:8u*1024u*1024u)) {
        errno=ENOSPC; goto done;
    }
    uint64_t used=0; DIR *listing=opendir(m->root); if(!listing) goto done;
    struct dirent *entry;
    while((entry=readdir(listing))) {
        /* Reserve IDs from final files AND sidecars/temporary transactions.
         * Preserve interrupted evidence; never retry an O_EXCL name forever. */
        unsigned reserved=0; int consumed=0;
        if(sscanf(entry->d_name,"m%6u-%n",&reserved,&consumed)==1 && consumed==8 && reserved>id)
            id=reserved;
        size_t length=strlen(entry->d_name);
        if(length>=4 && !strcmp(entry->d_name+length-4,".tmp")) ++partial;
        char item[400]; struct stat item_stat;
        if(snprintf(item,sizeof(item),"%s/%s",m->root,entry->d_name)>=(int)sizeof(item) ||
           lstat(item,&item_stat)) { used=UINT64_MAX; break; }
        if(S_ISREG(item_stat.st_mode)) used+=(uint64_t)item_stat.st_size;
    }
    closedir(listing);
    if(s->persistent && used>256u*1024u*1024u-(44u+MIC_RATE*MIC_SECONDS*4u+2048u)) {
        errno=ENOSPC; goto done;
    }
    stage="archive-scan";
    if(!scan(m,s)) goto done;
    if(s->count>=MIC_MAX) { errno=ENOSPC; goto done; }
    if(s->rejected) { errno=EILSEQ; goto done; }
    if(++id>999999) { errno=ENOSPC; goto done; }
    char path[384],hashpath[400],reportpath[400],temporary[420],report[1600];
    snprintf(path,sizeof(path),"%s/m%06u-s%u-g%u-f%u.wav",m->root,id,m->source,m->boost,m->filter);
    snprintf(hashpath,sizeof(hashpath),"%s.sha256",path); snprintf(reportpath,sizeof(reportpath),"%s.txt",path);
    /* WAV without the final hash sidecar is never admitted to the archive. */
    snprintf(temporary,sizeof(temporary),"%s.tmp",path);
    stage="wav-write";
    if(!mic_wav_write(temporary,data,MIC_SECONDS*MIC_RATE)) goto done;
    /* Explicit live diagnostic only: keep a real, synced temporary WAV owned
     * before commit so the operator can request shutdown in that interval.
     * Bounded below the join budget; never enabled by normal UI operation. */
    const char *hold=getenv("RADIO_MIC_WRITER_OBSERVE_MS");
    if(hold && *hold) {
        char *end; unsigned long ms=strtoul(hold,&end,10);
        if(!*end && ms>0 && ms<=3000) {
            event(m,"writer-observation-window");
            struct timespec delay={(time_t)(ms/1000),(long)(ms%1000)*1000000};
            while(nanosleep(&delay,&delay) && errno==EINTR) {}
        }
    }
#ifdef MIC_WRITER_TEST
    extern void mic_test_writer_barrier(atomic_bool *cancel);
    mic_test_writer_barrier(&m->cancel);
#endif
    stage="wav-verify";
    mic_record_t r={0}; if(!mic_wav_read(temporary,&r,NULL)) goto done;
    snprintf(report,sizeof(report),"source=%s\nsource_index=%u\nboost_raw=%u\npga_raw=20\nfilter=%s\n"
        "format=S16_LE stereo 48000\nframes=%u\nrecognizable_voice=UNVERIFIED\n"
        "left_dc=%.4f left_rms=%.4f left_ac=%.4f left_peak=%.0f left_clipped=%u\n"
        "right_dc=%.4f right_rms=%.4f right_ac=%.4f right_peak=%.0f right_clipped=%u\nsha256=%s\n",
        mic_source_name(m->source),m->source,m->boost,m->filter?"Music DC-block AVFLT=5":"Music AVFLT=0",r.frames,
        r.levels[0].dc,r.levels[0].rms,r.levels[0].ac,r.levels[0].peak,r.levels[0].clipped,
        r.levels[1].dc,r.levels[1].rms,r.levels[1].ac,r.levels[1].peak,r.levels[1].clipped,r.hash);
    char report_tmp[420],hash_tmp[420];
    snprintf(report_tmp,sizeof(report_tmp),"%s.tmp",reportpath);
    snprintf(hash_tmp,sizeof(hash_tmp),"%s.tmp",hashpath);
    stage="report-write";
    if(!write_text(report_tmp,report)) goto done;
    char hash[66]; snprintf(hash,sizeof(hash),"%s\n",r.hash);
    stage="hash-write";
    if(!write_text(hash_tmp,hash)) goto done;
    stage="publish";
#ifdef MIC_TESTING
    if(getenv("MIC_TEST_FAIL") && !strcmp(getenv("MIC_TEST_FAIL"),"rename")) { errno=EIO; goto done; }
#endif
    if(rename(report_tmp,reportpath)) goto done;
    published=true;
    if(rename(hash_tmp,hashpath) || rename(temporary,path)) goto done;
    stage="directory-sync";
    atomic_store(&m->phase,MIC_JOB_SYNC); event(m,"commit-sync-begin");
#ifdef MIC_TESTING
    if(getenv("MIC_TEST_FAIL") && !strcmp(getenv("MIC_TEST_FAIL"),"sync")) { errno=EIO; goto done; }
#endif
    ok=persist_sync_directory(m->root);
    event(m,ok?"commit-sync-complete":"commit-sync-failed");
    if(ok) fprintf(stderr,"MIC_SAVED path=%s sha256=%s voice=unverified\n",path,r.hash);
done:;
    int failure_errno=ok?0:errno;
    if(mounted && published) radio_media_published(ok);
    if(mounted && !radio_media_end()) { ok=false; s->safe=false; failure_errno=EIO; stage="media-end"; }
    event(m,ok?"writer-committed-released":"writer-failed");
    struct timespec timestamp; clock_gettime(CLOCK_MONOTONIC,&timestamp);
    fprintf(stderr,"MIC_SAVE_RESULT mono_s=%lld stage=%s ok=%u errno=%d id=%u partial_preserved=%u safe=%u\n",
        (long long)timestamp.tv_sec,stage,ok,failure_errno,id,partial,s->safe);
    if(!ok) errno=failure_errno;
    return ok;
}
static void *run(void *context)
{
    mic_service_t *m=context;
    atomic_store(&m->phase,MIC_JOB_ACTIVE); event(m,"active");
    pthread_mutex_lock(&m->mutex); mic_snapshot_t result=m->status; pthread_mutex_unlock(&m->mutex);
    bool ok=true,safe=result.safe,committed=false; int16_t *data=NULL; unsigned frames=MIC_SECONDS*MIC_RATE;
    int lock=-1,read_lease=-1;
    if(m->command!=MIC_REFRESH) {
        lock=open("/tmp/radio4g-microphone.lock",O_CREAT|O_RDWR|O_CLOEXEC|O_NOFOLLOW,0600);
        if(lock<0 || flock(lock,LOCK_EX|LOCK_NB)) { ok=false; message(m,"Microfono gia occupato"); goto done; }
    }
#ifndef MIC_TESTING
    if(result.persistent && (read_lease=radio_media_read_begin())<0) {
        ok=false; message(m,"Archivio p4 assente, occupato o identita errata"); goto done;
    }
#endif
    if(!scan(m,&result)) { ok=false; message(m,"Archivio non leggibile"); goto done; }
    if(m->command==MIC_RECORD) {
        if(result.count>=MIC_MAX || result.rejected) { ok=false; message(m,"Archivio pieno o incompleto: esportare i campioni"); goto done; }
        data=calloc(frames,4); if(!data) { ok=false; goto done; }
    } else if(m->command==MIC_PLAY) {
        unsigned i=0; while(i<result.count && result.records[i].id!=m->id) ++i;
        if(i==result.count) { ok=false; message(m,"Registrazione assente o hash non valido"); goto done; }
        char path[384]; snprintf(path,sizeof(path),"%s/%s",m->root,result.records[i].name);
        mic_record_t actual={0};
        ok=mic_wav_read(path,&actual,&data) && !strcmp(actual.hash,result.records[i].hash);
        if(!ok) goto done;
        m->source=result.records[i].source;
        m->boost=result.records[i].boost;
        m->filter=result.records[i].filter;
        frames=actual.frames;
    }
    if(read_lease>=0) { close(read_lease); read_lease=-1; }
    if(data) {
        atomic_store(&m->phase,MIC_JOB_CAPTURE); event(m,"hardware-begin");
        ok=mic_hardware(m->command==MIC_PLAY,m->source,m->boost,m->filter,data,frames,
            &m->cancel,&m->volume,progress,m,&safe); result.safe=safe;
        if(ok && m->command==MIC_RECORD && !atomic_load(&m->cancel)) {
            mic_levels(data,frames,result.levels);
            ok=save(m,data,&result);
            committed=ok;
            if(ok) message(m,"Registrazione salvata. Verificare la voce con l'ascolto.");
            else message(m,errno==ENOSPC?"Spazio insufficiente o quota Microfono raggiunta su p4":
                errno==ENODEV?"Archivio p4 assente, errato o non scrivibile":
                "Salvataggio fallito; nessuna registrazione promossa");
        } else if(!ok) message(m,safe?"Operazione fallita: consultare il log del test":"Cleanup non confermato: audio bloccato");
        else message(m,"Riproduzione terminata");
    } else message(m,"Archivio riletto; ingressi ancora da collaudare");
done:
    event(m,atomic_load(&m->cancel)?"cancel-observed":"job-finished");
    free(data); if(lock>=0) close(lock);
    if(read_lease>=0) { close(read_lease); read_lease=-1; }
#ifndef MIC_TESTING
    if(result.persistent) read_lease=radio_media_read_begin();
    if(result.persistent && read_lease<0) ok=false;
    else
#endif
    if(!scan(m,&result)) ok=false;
    if(read_lease>=0) close(read_lease);
    if(atomic_load(&m->cancel) && result.safe) message(m,committed?
        "Registrazione salvata prima dell'arresto":"Operazione fermata; campione interrotto scartato");
    pthread_mutex_lock(&m->mutex);
    result.revision=m->status.revision+1; result.busy=false;
    result.state=ok && result.safe?MIC_IDLE:MIC_ERROR;
    snprintf(result.message,sizeof(result.message),"%s",m->status.message);
    m->status=result; pthread_mutex_unlock(&m->mutex);
    atomic_store(&m->phase,MIC_JOB_DONE); event(m,"done-awaiting-reap"); return NULL;
}
mic_service_t *mic_start(bool persistent)
{
    mic_service_t *m=calloc(1,sizeof(*m)); if(!m) return NULL;
    if(pthread_mutex_init(&m->mutex,NULL)) { free(m); return NULL; }
    atomic_init(&m->cancel,false); atomic_init(&m->volume,25);
    atomic_init(&m->phase,MIC_JOB_IDLE); atomic_init(&m->generation,0);
    m->status=(mic_snapshot_t){.safe=true,.persistent=persistent};
    snprintf(m->root,sizeof(m->root),"%s",persistent?"/data/radio4g/v1/microphone":"/tmp/radio4g-microphone");
#ifdef MIC_TESTING
    const char *root=getenv("RADIO_MIC_TEST_ROOT"); if(root) snprintf(m->root,sizeof(m->root),"%s",root);
#endif
    mic_command(m,MIC_REFRESH,0,0,0,0); return m;
}
bool mic_command(mic_service_t *m,mic_command_t command,unsigned source,unsigned boost,unsigned filter,unsigned id)
{
    if(!m || command>MIC_PLAY || source>3 || boost>1 || filter>1) return false;
    pthread_mutex_lock(&m->mutex); bool busy=m->status.busy,safe=m->status.safe; pthread_mutex_unlock(&m->mutex);
    if(busy || !safe) return false;
    if(m->joinable) {
        if(pthread_tryjoin_np(m->thread,NULL)) return false;
        m->joinable=false;
    }
    m->command=command; m->source=source; m->boost=boost; m->filter=filter; m->id=id;
    atomic_store(&m->cancel,false);
    atomic_fetch_add(&m->generation,1);
    atomic_store(&m->phase,MIC_JOB_ACCEPTED); event(m,"request");
    pthread_mutex_lock(&m->mutex);
    m->status.busy=true; m->status.elapsed=0;
    m->status.state=command==MIC_RECORD?MIC_RECORDING:command==MIC_PLAY?MIC_PLAYING:MIC_LOADING;
    snprintf(m->status.message,sizeof(m->status.message),"%s",command==MIC_RECORD?"Assestamento, poi 10 secondi di registrazione":command==MIC_PLAY?"Avvio riproduzione sugli speaker":"Lettura archivio");
    ++m->status.revision; pthread_mutex_unlock(&m->mutex);
    if(pthread_create(&m->thread,NULL,run,m)) {
        pthread_mutex_lock(&m->mutex); m->status.busy=false; m->status.state=MIC_ERROR;
        snprintf(m->status.message,sizeof(m->status.message),"Avvio worker fallito"); ++m->status.revision;
        pthread_mutex_unlock(&m->mutex); return false;
    }
    m->joinable=true; event(m,"accepted"); return true;
}
void mic_cancel(mic_service_t *m) { if(m) { atomic_store(&m->cancel,true); event(m,"cancel-request"); } }
void mic_observe_shutdown(mic_service_t *m,bool accepted)
{ if(m) event(m,accepted?"shutdown-accepted":"shutdown-request"); }
void mic_volume(mic_service_t *m,unsigned volume,bool muted)
{ if(m) atomic_store(&m->volume,muted?0:volume>100?100:volume); }
mic_snapshot_t mic_snapshot(mic_service_t *m)
{
    if(!m) return (mic_snapshot_t){.state=MIC_ERROR,.safe=true,.message="Servizio microfono non disponibile"};
    pthread_mutex_lock(&m->mutex); mic_snapshot_t s=m->status; pthread_mutex_unlock(&m->mutex); return s;
}
bool mic_close_observed(mic_service_t *m,bool *reaped)
{
    if(reaped) *reaped=false;
    if(!m) return true;
    mic_cancel(m);
    if(m->joinable && !radio_thread_reap(m->thread,5000)) { event(m,"release-unconfirmed"); return false; }
    event(m,"reaped");
    bool safe=m->status.safe; pthread_mutex_destroy(&m->mutex); free(m);
    if(reaped) *reaped=true;
    return safe;
}
bool mic_close(mic_service_t *m)
{ return mic_close_observed(m,NULL); }
